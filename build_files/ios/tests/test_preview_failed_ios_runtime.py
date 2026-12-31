#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""What the material list and the large preview show after an error of the GPU."""
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

from test_menu_events_ios_runtime import cut

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'

STAND_IN = '''#pragma once
#include <cstdint>
namespace blender {
enum { NUM_ICON_SIZES = 2, PRV_CHANGED = 1 };
struct PreviewImageRuntime { int16_t tag[2] = {}; };
struct PreviewImage { short flag[2] = {}; PreviewImageRuntime *runtime = nullptr; };
}
'''


def source(path):
    return (BLENDER / path).read_text(encoding='utf-8')


class PreviewFailedTests(unittest.TestCase):
    @unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
    def test_dot_and_message(self):
        with tempfile.TemporaryDirectory(prefix='blender-preview-failed-') as directory:
            root = Path(directory)
            (root / 'stand_in.hh').write_text(STAND_IN, encoding='utf-8')
            (root / 'save.inc').write_text(
                cut(source('blenkernel/BKE_preview_image_ios.hh'), 'namespace blender {',
                    '\n}  // namespace blender\n'), encoding='utf-8')
            executable = root / 'test'
            result = subprocess.run(
                ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-Wall', '-Wextra', '-Werror',
                 '-fsanitize=address,undefined', f'-I{root}', f'-I{BLENDER / "editors/render"}',
                 str(Path(__file__).with_name('preview_failed_ios_runtime.cc')), '-o', str(executable)],
                capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_a_known_failure_is_not_rendered_again(self):
        """Before anything is set up for the GPU, and the result of each render is looked at after it."""
        render = cut(source('editors/render/render_preview.cc'), 'static void other_id_types_preview_render(')
        steps = ('preview_dot_ios(', 'GPU_render_failed_set_ios(false)', 'common_preview_startjob(',
                 'GPU_render_failed_ios()', 'preview_thumbnail_failed_ios(')
        places = [render.index(step) for step in steps]
        self.assertEqual(places, sorted(places))

    def test_every_render_with_the_gpu_is_checked(self):
        text = source('draw/intern/draw_context.cc')
        for name in ('void DRW_render_gpencil(', 'void DRW_render_to_image('):
            function = cut(text, name)
            with self.subTest(name):
                self.assertLess(function.index('GPU_failure_count_ios(true)'),
                                function.index('render_view->next'))
                self.assertLess(function.index('render_view->next'), function.index('render_check_ios('))

    def test_only_on_the_ipad(self):
        """Every call in a shared file is between `#if OS_IOS` and its end."""
        for path in ('editors/render/render_preview.cc', 'editors/render/render_opengl.cc',
                     'editors/interface/interface_panel.cc', 'blenkernel/intern/preview_image.cc',
                     'draw/intern/draw_context.cc', 'draw/engines/eevee/eevee_instance.cc',
                     'gpu/metal/mtl_context.mm', 'gpu/metal/mtl_command_buffer.mm', 'gpu/metal/mtl_state.mm'):
            text = source(path)
            self.assertLess(text.index('BLI_build_config.hh'), text.index('#if OS_IOS'), path)
            stack = []
            for number, line in enumerate(text.splitlines(), 1):
                line = line.strip()
                if line.startswith('#if'):
                    stack.append(line == '#if OS_IOS')
                elif line.startswith('#el'):
                    stack[-1] = False
                elif line.startswith('#endif'):
                    stack.pop()
                elif any(name in line for name in (
                        'GPU_failure_count_ios', 'GPU_render_failed', 'render_check_ios', 'mtl_queue_ios',
                        'preview_dot_ios', 'preview_large_', 'ED_preview_panel_opened_ios',
                        'BKE_previewimg_write_ios', 'mtl_command_buffer_', 'mtl_signal_when_finished_ios')) \
                        and '_ios' in line:
                    self.assertTrue(any(stack), f'{path}:{number}: {line}')


if __name__ == '__main__':
    unittest.main()
