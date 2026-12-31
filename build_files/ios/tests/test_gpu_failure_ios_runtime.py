#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Let a real GPU stop with an error, and check that nothing waits forever for it."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import platform
import shutil
import subprocess
import tempfile
import unittest

from test_menu_events_ios_runtime import cut

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
METAL = BLENDER / 'gpu' / 'metal'

# What the real functions need of a context. Names are those of `mtl_context.hh`.
STAND_IN = r'''
#pragma once
#define OS_IOS 1
#define BLI_assert(x) ((void)0)
#define BLI_assert_msg(x, message) ((void)0)
#define UNUSED_VARS(...)
#define MTL_LOG_WARNING(...)
#define G_DEBUG_GPU 1
#define MEM_CXX_CLASS_ALLOC_FUNCS(name)
#define CLG_LogRef struct { const char *name; }
#define CLOG_ERROR(...)
using uint = unsigned int;
inline struct Global { int debug = 0; } G;
inline void BLI_time_sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline std::string GPU_debug_get_groups_names(std::vector<int>) { return ""; }
struct GHOST_ContextMetal { static constexpr int max_command_buffer_count = 64; };
namespace blender {
int GPU_failure_count_ios(bool finish);
void GPU_render_failed_set_ios(bool failed);
bool GPU_render_failed_ios();
namespace gpu {
template<typename T> struct Vector : std::vector<T> {
  void fill(T value) { std::fill(this->begin(), this->end(), value); }
};
struct MTLSafeFreeList { std::atomic<int> users = 0; void decrement_reference() { users--; } };
struct MemoryManager {
  MTLSafeFreeList list;
  MTLSafeFreeList *acquire_current_safe_list() { list.users++; return &list; }
  void ensure_increment_scratch_buffer() {}
  void flush_active_scratch_buffer() {}
};
using MTLScratchBufferManager = MemoryManager;
struct MTLBackend {
  static MTLBackend *get() { static MTLBackend backend; return &backend; }
  bool is_inside_render_boundary() { return true; }
};
enum { MTL_NO_COMMAND_ENCODER };
struct MTLContext;
struct MTLCommandBufferManager {
  static volatile std::atomic<int> num_active_cmd_bufs_in_system;
  std::atomic<int> failure_count_ios = 0;
  MTLContext &context_;
  id<MTLCommandBuffer> active_command_buffer_ = nil, last_submitted_command_buffer_ = nil;
  volatile std::atomic<int> num_active_cmd_bufs = 0;
  MTLSafeFreeList *active_safe_free_list_ = nullptr;
  int active_command_encoder_type_ = MTL_NO_COMMAND_ENCODER;
  int encoder_count_ = 0;
  bool empty_ = true;
  MTLCommandBufferManager(MTLContext &ctx) : context_(ctx) {}
  void end_active_command_encoder() {}
  void reset_counters() { empty_ = true; encoder_count_ = 0; }
  void register_encoder_counters();
  id<MTLCommandBuffer> ensure_begin();
  bool submit(bool wait);
  void encode_signal_event(id<MTLEvent> event, uint64_t value);
  void encode_wait_for_event(id<MTLEvent> event, uint64_t value);
@COUNTERS@
};
struct MTLContext {
  static inline MTLContext *active = nullptr;
  id<MTLDevice> device = MTLCreateSystemDefaultDevice();
  id<MTLCommandQueue> queue = [device newCommandQueueWithMaxCommandBufferCount:64];
  id<MTLBuffer> buffer = [device newBufferWithLength:64 options:MTLResourceStorageModeShared];
  MemoryManager memory_manager;
  MTLCommandBufferManager main_command_buffer{*this};
  MTLContext() { active = this; }
  static MTLContext *get() { return active; }
  static MemoryManager *get_global_memory_manager() { return &active->memory_manager; }
  void flush() { main_command_buffer.submit(false); }
  void finish() { main_command_buffer.submit(true); }
};
struct WorkInFlight {
  virtual ~WorkInFlight() = default;
  virtual void reset() = 0;
  virtual void begin_work() = 0;
  virtual void end_work() = 0;
};
struct Fence {
  bool signalled_ = false;
  virtual ~Fence() = default;
  virtual void signal() = 0;
  virtual void wait() = 0;
};
}}
struct Sampling {
  int index = 0;
  bool finished() const { return index >= 64; }
  int sample_index() const { return index; }
  int sample_count() const { return 64; }
  void update_time() {}
};
'''


def write_parts(root):
    context = (METAL / 'mtl_context.hh').read_text(encoding='utf-8')
    counters = ''.join(cut(context, start, '\n  }\n') for start in (
        '  void inc_active_command_buffer_count()', '  void dec_active_command_buffer_count()',
        '  int get_active_command_buffer_count()', '  void wait_until_active_command_buffers_complete()'))
    (root / 'stand_in.hh').write_text(STAND_IN.replace('@COUNTERS@', counters), encoding='utf-8')
    for name in ('BLI_build_config.hh', 'BLI_time.hh', 'CLG_log.h', 'mtl_context.hh', 'gpu_context_private.hh',
                 'GPU_work_in_flight.hh', 'GPU_failure_ios.hh'):
        (root / name).write_text('#pragma once\n#include "stand_in.hh"\n', encoding='utf-8')
    for name in ('mtl_failure_ios.hh', 'mtl_failure_ios.mm', 'mtl_work_in_flight.hh', 'mtl_work_in_flight.mm'):
        shutil.copy(METAL / name, root / name)
    (root / 'prefix.hh').write_text(''.join(f'#include <{name}>\n' for name in (
        'algorithm', 'atomic', 'chrono', 'memory', 'mutex', 'string', 'thread', 'vector', 'Metal/Metal.h')) +
        '#include "stand_in.hh"\n', encoding='utf-8')
    buffers = (METAL / 'mtl_command_buffer.mm').read_text(encoding='utf-8')
    (root / 'command_buffer.inc').write_text('\n'.join(cut(buffers, start) for start in (
        'void MTLCommandBufferManager::register_encoder_counters()',
        'id<MTLCommandBuffer> MTLCommandBufferManager::ensure_begin()',
        'bool MTLCommandBufferManager::submit(', 'void MTLCommandBufferManager::encode_signal_event(',
        'void MTLCommandBufferManager::encode_wait_for_event(')) +
        '\nvolatile std::atomic<int> MTLCommandBufferManager::num_active_cmd_bufs_in_system = 0;\n',
        encoding='utf-8')
    state = (METAL / 'mtl_state.mm').read_text(encoding='utf-8')
    (root / 'fence.inc').write_text(
        cut((METAL / 'mtl_state.hh').read_text(encoding='utf-8'), 'class MTLFence : public Fence {', '\n};\n') +
        ''.join(cut(state, start) for start in ('MTLFence::~MTLFence()', 'void MTLFence::signal()',
                                                'void MTLFence::wait()')), encoding='utf-8')
    eevee = (BLENDER / 'draw/engines/eevee/eevee_instance.cc').read_text(encoding='utf-8')
    frame = cut(eevee, 'void Instance::render_frame(')
    loop = cut(frame, '  double start_time', '\n  }\n').replace('this->render_sample', 'render_sample')
    check = cut((BLENDER / 'draw/intern/draw_render_ios.hh').read_text(encoding='utf-8'),
                'namespace blender::draw {', '\n}  // namespace blender::draw\n')
    (root / 'render_check.inc').write_text(
        'inline double BLI_time_now_seconds() { return 0; }\ninline void GPU_render_step() {}\n'
        'inline void RE_engine_update_stats(RenderEngine *, const char *, const char *) {}\n'
        'using namespace blender;\ntemplate<typename Samples, typename Render>\n'
        'void render_loop(RenderEngine *engine, Sampling &sampling, Samples &samples_in_flight, '
        'Render render_sample)\n{\n' + loop + '}\n' + check, encoding='utf-8')


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler and Metal')
class GPUFailureTests(unittest.TestCase):
    CASES = ('begin_work', 'not_too_early', 'order', 'fence', 'log', 'names', 'thumbnail', 'render')

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-gpu-failure-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        write_parts(root)
        executable = root / 'gpu-failure'
        result = subprocess.run(
            ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O1', '-w', '-fno-objc-arc', f'-I{root}',
             str(Path(__file__).with_name('gpu_failure_ios_runtime.mm')),
             str(root / 'mtl_failure_ios.mm'), '-include', str(root / 'prefix.hh'),
             '-framework', 'Metal', '-framework', 'Foundation', '-o', str(executable)],
            capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

        def run(case):
            home = root / case
            (home / 'Documents').mkdir(parents=True)
            return subprocess.run([str(executable), case], capture_output=True, text=True, timeout=60,
                                  env={**os.environ, 'CFFIXED_USER_HOME': str(home)})
        # An error takes the GPU five seconds, in which it does nothing.
        with ThreadPoolExecutor() as pool:
            cls.results = dict(zip(cls.CASES, pool.map(run, cls.CASES)))

    def check(self, case):
        result = self.results[case]
        if 'SKIP:' in result.stdout:
            self.skipTest('no GPU')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)

    def test_a_sample_after_an_error_can_begin(self):
        self.check('begin_work')

    def test_the_wait_does_not_end_too_early(self):
        self.check('not_too_early')

    def test_signals_stay_in_order(self):
        self.check('order')

    def test_the_gpu_does_not_wait_for_a_failed_signal(self):
        self.check('fence')

    def test_each_kind_of_error_is_written_once(self):
        self.check('log')

    def test_the_log_names_the_encoder_that_failed(self):
        self.check('names')

    def test_a_failed_thumbnail_frees_the_draw_lock(self):
        self.check('thumbnail')

    def test_a_failed_render_has_a_message_and_is_not_saved(self):
        self.check('render')


if __name__ == '__main__':
    unittest.main()
