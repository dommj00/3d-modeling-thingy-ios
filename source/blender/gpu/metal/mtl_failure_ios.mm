/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup gpu
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <atomic>
#  include <set>

#  include <sys/utsname.h>

#  include "CLG_log.h"

#  include "GPU_failure_ios.hh"

#  include "mtl_context.hh"
#  include "mtl_failure_ios.hh"

namespace blender {

static CLG_LogRef LOG = {"gpu.metal"};

namespace gpu {

static std::atomic<bool> has_failed = false;

static std::mutex queue_mutex;
/** Null while the queue of the GHOST context works. */
static id<MTLCommandQueue> new_queue = nil;

id<MTLCommandQueue> mtl_queue_ios(id<MTLCommandQueue> queue)
{
  std::scoped_lock lock(queue_mutex);
  /* Another thread may replace it meanwhile. */
  return [[(new_queue ? new_queue : queue) retain] autorelease];
}

/** Every command buffer that was already on its way in the old queue is refused too. */
static void replace_refused_queue(id<MTLCommandBuffer> cmd_buf)
{
  if (![cmd_buf.error.domain isEqualToString:MTLCommandBufferErrorDomain] ||
      cmd_buf.error.code != MTLCommandBufferErrorAccessRevoked)
  {
    return;
  }
  std::scoped_lock lock(queue_mutex);
  id<MTLCommandQueue> queue = cmd_buf.commandQueue;
  if (new_queue != nil && queue != new_queue) {
    /* Already replaced. */
    return;
  }
  id<MTLCommandQueue> next = [queue.device
      newCommandQueueWithMaxCommandBufferCount:GHOST_ContextMetal::max_command_buffer_count];
  if (next == nil) {
    return;
  }
  /* Command buffers keep their own reference to the old one. */
  [new_queue release];
  new_queue = next;
}

/** Metal needs extra work to know which encoder failed. The screen only gets it after an error. */
static bool use_encoder_names()
{
  return has_failed || ![NSThread isMainThread];
}

id<MTLCommandBuffer> mtl_command_buffer_new_ios(id<MTLCommandQueue> queue)
{
  queue = mtl_queue_ios(queue);
  if (!use_encoder_names()) {
    return [queue commandBuffer];
  }
  MTLCommandBufferDescriptor *desc = [[[MTLCommandBufferDescriptor alloc] init] autorelease];
  desc.errorOptions = MTLCommandBufferErrorOptionEncoderExecutionStatus;
  return [queue commandBufferWithDescriptor:desc];
}

void mtl_encoder_name_ios(id<MTLCommandEncoder> encoder, const char *name)
{
  if (use_encoder_names() && name != nullptr) {
    encoder.label = @(name);
  }
}

/** In the app's own folder in Files, where the user can open and share it. */
static void write_to_file(const std::string &text)
{
  NSURL *folder = [[NSFileManager defaultManager] URLsForDirectory:NSDocumentDirectory
                                                         inDomains:NSUserDomainMask]
                      .firstObject;
  NSURL *url = [folder URLByAppendingPathComponent:@"Blender GPU errors.txt"];
  FILE *file = (url != nil) ? fopen(url.fileSystemRepresentation, "a") : nullptr;
  if (file == nullptr) {
    return;
  }
  /* A few lines for each kind of error and start of the app, so this takes years. */
  fseek(file, 0, SEEK_END);
  if (ftell(file) < 1024 * 1024) {
    utsname device = {};
    uname(&device);
    fprintf(file,
            "%s\n%s, %s\n%s\n",
            [NSDate date].description.UTF8String,
            device.machine,
            [NSProcessInfo processInfo].operatingSystemVersionString.UTF8String,
            text.c_str());
  }
  fclose(file);
}

bool mtl_command_buffer_failed_ios(id<MTLCommandBuffer> cmd_buf)
{
  if (cmd_buf.status != MTLCommandBufferStatusError) {
    return false;
  }
  has_failed = true;
  replace_refused_queue(cmd_buf);

  static std::mutex mutex;
  static std::set<std::string> known;
  std::scoped_lock lock(mutex);
  NSError *error = cmd_buf.error;
  if (error == nil) {
    if (known.insert("").second) {
      CLOG_ERROR(&LOG, "GPU error without a description");
      write_to_file("GPU error without a description\n");
    }
    return true;
  }
  /* Once more when the names of the encoders are known. */
  const bool has_names = error.userInfo[MTLCommandBufferEncoderInfoErrorKey] != nil;
  if (known.insert(mtl_failure_kind_ios(error) + (has_names ? " names" : "")).second) {
    const std::string text = mtl_failure_text_ios(error);
    CLOG_ERROR(&LOG, "%s", text.c_str());
    write_to_file(text);
  }
  return true;
}

}  // namespace gpu

int GPU_failure_count_ios(const bool finish)
{
  gpu::MTLContext *ctx = gpu::MTLContext::get();
  if (ctx == nullptr) {
    return 0;
  }
  if (finish) {
    ctx->finish();
    /* Also wait for the handlers, they count. */
    ctx->main_command_buffer.wait_until_active_command_buffers_complete();
    if (ctx->main_command_buffer.failure_count_ios != 0) {
      /* Find out now if the queue is still accepted, not with the next frame of the screen. */
      id<MTLCommandBuffer> cmd_buf = [gpu::mtl_queue_ios(ctx->queue) commandBuffer];
      [cmd_buf commit];
      [cmd_buf waitUntilCompleted];
      gpu::mtl_command_buffer_failed_ios(cmd_buf);
    }
  }
  return ctx->main_command_buffer.failure_count_ios;
}

static thread_local bool render_failed = false;

void GPU_render_failed_set_ios(const bool failed)
{
  render_failed = failed;
}

bool GPU_render_failed_ios()
{
  return render_failed;
}

}  // namespace blender

#endif
