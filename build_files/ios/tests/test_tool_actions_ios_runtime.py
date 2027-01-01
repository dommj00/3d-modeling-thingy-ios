#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the iPad's Duplicate button with real queues of touches: what moves the copy, and what is passed on."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

from test_menu_events_ios_runtime import BLENDER, GUARDED, REPOSITORY, cut, write_missing

VIEW3D = BLENDER / 'editors/space_view3d'


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class ToolActionsTests(unittest.TestCase):
    flags = ()

    def test_duplicate_waits_for_a_drag(self):
        with tempfile.TemporaryDirectory(prefix='blender-tool-actions-') as directory:
            root = Path(directory)
            (root / 'as_ios.hh').write_text(
                '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')
            events = (BLENDER / 'windowmanager/intern/wm_event_system.cc').read_text(encoding='utf-8')
            query = (BLENDER / 'windowmanager/intern/wm_event_query.cc').read_text(encoding='utf-8')
            (root / 'wm_parts.inc').write_text(''.join((
                cut(events, 'static wmEvent *wm_event_add_intern('), cut(events, 'wmEvent *WM_event_add('),
                cut(events, 'wmEventHandler_UI *WM_event_add_ui_handler('),
                cut(events, 'void WM_event_remove_ui_handler('),
                cut(events, 'void wm_event_free_handler('),
                cut(query, 'bool WM_event_drag_test_with_delta('), cut(query, 'bool WM_event_drag_test('))),
                encoding='utf-8')
            includes = [root, VIEW3D, BLENDER / 'editors/include', BLENDER / 'windowmanager/gizmo',
                        *(BLENDER / name for name in (
                            'animrig', 'asset_system', 'blenfont', 'blenkernel', 'blenlib', 'blenloader',
                            'blentranslation', 'bmesh', 'depsgraph', 'draw', 'functions', 'geometry', 'gpu', 'imbuf',
                            'makesdna', 'makesrna', 'nodes', 'python', 'render', 'sequencer', 'windowmanager')),
                        GUARDED, *(REPOSITORY / 'intern' / name for name in ('atomic', 'profile', 'clog', 'ghost')),
                        REPOSITORY / 'extern/fmtlib/include']
            compiler = ['xcrun', '--sdk', 'macosx', 'clang++', '-O0', '-w', '-funsigned-char', *self.flags]

            def compile_file(source):
                output = root / (source.stem + '.o')
                result = subprocess.run(
                    [*compiler, '-std=c++20', '-include', str(root / 'as_ios.hh'), *(f'-I{path}' for path in includes),
                     '-c', str(source), '-o', str(output)], capture_output=True, text=True, timeout=600)
                self.assertEqual(result.returncode, 0, result.stderr[:4000])
                return output
            sources = [Path(__file__).with_name('tool_actions_ios_runtime.cc'), VIEW3D / 'view3d_tool_actions_ios.cc',
                       *(BLENDER / 'blenlib/intern' / name for name in ('rct.cc', 'listbase.cc')),
                       *sorted((GUARDED / 'intern').glob('*.cc'))]
            with ThreadPoolExecutor() as pool:
                objects = list(pool.map(compile_file, sources))
            write_missing(root / 'missing.s', objects)
            program = root / 'tool-actions'
            result = subprocess.run([*compiler, '-Wl,-dead_strip', *map(str, objects), str(root / 'missing.s'),
                                     '-o', str(program)], capture_output=True, text=True, timeout=300)
            self.assertEqual(result.returncode, 0, result.stderr[:4000])
            result = subprocess.run([str(program)], capture_output=True, text=True, timeout=60)
            self.assertEqual((result.returncode, result.stdout), (0, 'PASS\n'), result.stderr)


class ToolActionsSanitizerTests(ToolActionsTests):
    """The same case, stopping at any use of something that was freed."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
             '-fno-sanitize=alignment')  # The thread data of guardedalloc needs 128 bytes, ASan gives 64.


if __name__ == '__main__':
    unittest.main()
