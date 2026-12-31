/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* What happens when the GPU stops with an error, with a real GPU and the real functions of
 * `gpu/metal`. A command buffer that waits for something that never comes is stopped by macOS
 * after about five seconds. That is harmless: the GPU has nothing to do meanwhile.
 *
 * Compiled and run by `test_gpu_failure_ios_runtime.py`, which also makes the `.inc` files. */

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <Metal/Metal.h>

#define CHECK(expression) \
  do { \
    if (!(expression)) { \
      printf("FAIL: line %d: %s\n", __LINE__, #expression); \
      fflush(stdout); \
      _exit(1); \
    } \
  } while (0)

#include "stand_in.hh"

#include "mtl_failure_ios.hh"

namespace blender::gpu {
#include "command_buffer.inc"
#include "fence.inc"
}  // namespace blender::gpu

#include "mtl_work_in_flight.mm"

/* The loop of a normal render, and what is checked after it. */
struct RenderEngine {
  std::string error;
};
void RE_engine_set_error_message(RenderEngine *engine, const char *message)
{
  engine->error = message;
}
#define RPT_(text) text
struct {
  bool is_break = false;
} G_render;
#define G G_render
#include "render_check.inc"
#undef G

using namespace blender;
using namespace blender::gpu;

@interface TestEncoderInfo : NSObject <MTLCommandBufferEncoderInfo>
@property(copy) NSString *label;
@property(copy) NSArray<NSString *> *debugSignposts;
@property MTLCommandEncoderErrorState errorState;
@end
@implementation TestEncoderInfo
@end

static double now()
{
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

static id<MTLSharedEvent> never, later;

/** Work that is stopped with an error. */
static void encode_failing_work(MTLContext &ctx)
{
  id<MTLCommandBuffer> cmd_buf = ctx.main_command_buffer.ensure_begin();
  [cmd_buf encodeWaitForEvent:never value:1];
}
/** Something real, so a frame is more than an empty command buffer. */
static void encode_work(MTLContext &ctx)
{
  id<MTLCommandBuffer> cmd_buf = ctx.main_command_buffer.ensure_begin();
  id<MTLBlitCommandEncoder> encoder = [cmd_buf blitCommandEncoder];
  encoder.label = @"test encoder";
  [encoder fillBuffer:ctx.buffer range:NSMakeRange(0, 64) value:7];
  [encoder endEncoding];
  ctx.main_command_buffer.register_encoder_counters();
}
static bool next_frame_draws(MTLContext &ctx)
{
  memset(ctx.buffer.contents, 0, 64);
  const int before = GPU_failure_count_ios(true);
  encode_work(ctx);
  return GPU_failure_count_ios(true) == before &&
         static_cast<uint8_t *>(ctx.buffer.contents)[63] == 7;
}

static std::string log_file()
{
  NSString *home = NSProcessInfo.processInfo.environment[@"CFFIXED_USER_HOME"];
  NSString *text = [NSString
      stringWithContentsOfFile:[home stringByAppendingString:@"/Documents/Blender GPU errors.txt"]
                      encoding:NSUTF8StringEncoding
                         error:nil];
  return text ? text.UTF8String : "";
}
static int count(const std::string &text, const std::string &what)
{
  int num = 0;
  for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
    num++;
  }
  return num;
}

/**
 * The freeze. The fourth sample waits for the first, and a signal of the second or third would do
 * as well. So it only happens if all of them fail: the GPU starts again, or iPadOS refuses all work.
 */
static void case_begin_work(MTLContext &ctx)
{
  MTLWorkInFlight samples(3);
  for (int i = 0; i < 8; i++) {
    samples.begin_work();
    if (i < 3) {
      encode_failing_work(ctx);
    }
    encode_work(ctx);
    samples.end_work();
    if (i == 3) {
      printf("The fourth sample began.\n");
    }
  }
  CHECK(GPU_failure_count_ios(true) >= 3);
  CHECK(ctx.main_command_buffer.get_active_command_buffer_count() == 0);
  CHECK(next_frame_draws(ctx));
}

/** Not a moment too early: the GPU may still use the memory of that sample. */
static void case_not_too_early(MTLContext &ctx)
{
  MTLWorkInFlight samples(3);
  std::atomic<bool> is_over = false;
  std::thread thread([&] {
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    is_over = true;
    later.signaledValue = 1;
  });
  for (int i = 0; i < 4; i++) {
    samples.begin_work();
    CHECK(i < 3 || is_over);
    if (i == 0) {
      [ctx.main_command_buffer.ensure_begin() encodeWaitForEvent:later value:1];
    }
    encode_work(ctx);
    samples.end_work();
  }
  thread.join();
  CHECK(GPU_failure_count_ios(true) == 0);
  CHECK(log_file().empty());
}

/** Many in a row: the value never goes back to that of an older command buffer. */
static void case_order(MTLContext &ctx)
{
  MTLWorkInFlight samples(3);
  for (int i = 0; i < 3000; i++) {
    samples.begin_work();
    encode_work(ctx);
    samples.end_work();
  }
  CHECK(GPU_failure_count_ios(true) == 0);
}

/** The GPU itself waits for a signal of a command buffer that failed. */
static void case_fence(MTLContext &ctx)
{
  MTLFence fence;
  encode_failing_work(ctx);
  encode_work(ctx);
  fence.signal();
  ctx.flush();
  fence.wait();
  encode_work(ctx);
  const double start = now();
  ctx.finish();
  /* Without the signal, it would be stopped after another five seconds. */
  CHECK(now() - start < 8.0);
  CHECK(GPU_failure_count_ios(true) >= 1);
  CHECK(next_frame_draws(ctx));
}

/** Each kind of error is written once, with what Metal knows about it. */
static void case_log(MTLContext &ctx)
{
  /* Like a thumbnail: not on the main thread, so the names are known at the first error. */
  std::thread([&] {
    for (int i = 0; i < 2; i++) {
      encode_failing_work(ctx);
      encode_work(ctx);
      ctx.finish();
    }
  }).join();
  CHECK(GPU_failure_count_ios(true) == 2);
  const std::string text = log_file();
  printf("%s", text.c_str());
  CHECK(count(text, "GPU error MTLCommandBufferErrorDomain 2") == 1);
  CHECK(count(text, "Timeout") >= 1);
}

/** Metal only names the encoders for some errors, so this one is made by hand. */
static void case_names(MTLContext & /*ctx*/)
{
  TestEncoderInfo *first = [[TestEncoderInfo alloc] init];
  first.label = @"shadow";
  first.errorState = MTLCommandEncoderErrorStateCompleted;
  TestEncoderInfo *second = [[TestEncoderInfo alloc] init];
  second.label = @"eevee_deferred";
  second.errorState = MTLCommandEncoderErrorStateFaulted;
  const std::string text = mtl_failure_text_ios([NSError
      errorWithDomain:MTLCommandBufferErrorDomain
                 code:MTLCommandBufferErrorOutOfMemory
             userInfo:@{MTLCommandBufferEncoderInfoErrorKey : @[ first, second ]}]);
  CHECK(count(text, "completed: shadow") == 1);
  CHECK(count(text, "FAILED: eevee_deferred") == 1);
}

/** A thumbnail or a normal render holds the draw lock while the main thread wants to draw. */
static void check_render(MTLContext &ctx, const bool fails, const bool is_preview)
{
  std::timed_mutex draw_lock;
  std::atomic<bool> has_lock = false;
  RenderEngine engine;
  int samples_done = 0;
  bool failed = false;
  G_render.is_break = false;
  std::thread job([&] {
    std::scoped_lock lock(draw_lock);
    has_lock = true;
    GPU_render_failed_set_ios(false);
    const int before = GPU_failure_count_ios(true);
    Sampling sampling;
    std::unique_ptr<MTLWorkInFlight> samples_in_flight = std::make_unique<MTLWorkInFlight>(3);
    auto render_sample = [&] {
      if (fails && sampling.index >= 2) {
        encode_failing_work(ctx);
      }
      encode_work(ctx);
      sampling.index++;
    };
    render_loop(&engine, sampling, samples_in_flight, render_sample);
    draw::render_check_ios(&engine, before, is_preview);
    samples_done = sampling.index;
    failed = GPU_render_failed_ios();
  });
  while (!has_lock) {
    std::this_thread::yield();
  }
  CHECK(draw_lock.try_lock_for(std::chrono::seconds(30)));
  draw_lock.unlock();
  job.join();
  CHECK(failed == fails);
  /* Doesn't go on with samples that can't be used. */
  CHECK(fails ? samples_done < 10 : samples_done == 64);
  CHECK(engine.error.empty() == !(fails && !is_preview));
  CHECK(G_render.is_break == (fails && !is_preview));
  CHECK(next_frame_draws(ctx));
}
static void case_thumbnail(MTLContext &ctx)
{
  check_render(ctx, false, true);
  check_render(ctx, true, true);
  /* The next one is not taken for a failure because of the one before. */
  check_render(ctx, false, true);
}
static void case_render(MTLContext &ctx)
{
  check_render(ctx, false, false);
  check_render(ctx, true, false);
  check_render(ctx, false, false);
}

int main(int /*argc*/, char **argv)
{
  setvbuf(stdout, nullptr, _IONBF, 0);
  @autoreleasepool {
    /* Never write to the documents of whoever runs the test. */
    NSString *home = NSProcessInfo.processInfo.environment[@"CFFIXED_USER_HOME"];
    NSString *documents = [[NSFileManager defaultManager] URLsForDirectory:NSDocumentDirectory
                                                                 inDomains:NSUserDomainMask]
                              .firstObject.path;
    CHECK(home.length != 0 && [documents.stringByResolvingSymlinksInPath
                                  hasPrefix:home.stringByResolvingSymlinksInPath]);
    MTLContext ctx;
    if (ctx.device == nil) {
      printf("SKIP: no GPU\n");
      return 0;
    }
    never = [ctx.device newSharedEvent];
    later = [ctx.device newSharedEvent];
    std::thread([] {
      std::this_thread::sleep_for(std::chrono::seconds(40));
      printf("FAIL: waits forever\n");
      _exit(1);
    }).detach();
    const std::pair<const char *, void (*)(MTLContext &)> cases[] = {
        {"begin_work", case_begin_work},
        {"not_too_early", case_not_too_early},
        {"order", case_order},
        {"fence", case_fence},
        {"log", case_log},
        {"names", case_names},
        {"thumbnail", case_thumbnail},
        {"render", case_render},
    };
    for (const auto &[name, function] : cases) {
      if (std::string(argv[1]) == name) {
        function(ctx);
        printf("PASS: %s\n", name);
        _exit(0);
      }
    }
  }
  return 1;
}
