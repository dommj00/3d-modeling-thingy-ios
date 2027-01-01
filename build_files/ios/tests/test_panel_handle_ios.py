#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the layers panel's resize handle: presses, drags, widths and borders."""
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

from test_swipe_ios_runtime import write_missing

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
GUARDED = REPOSITORY / 'intern' / 'guardedalloc'


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class PanelHandleTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-panel-handle-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        screen = (BLENDER / 'blenkernel/intern/screen.cc').read_text(encoding='utf-8')
        start = screen.index('bool BKE_screen_scredge_equals(')
        (root / 'screen_verts_extract.inc').write_text(
            screen[start:screen.index('/** \\} */', start)], encoding='utf-8')
        area = (BLENDER / 'editors/screen/area.cc').read_text(encoding='utf-8')
        start = area.index('static void area_calc_totrct(')
        (root / 'area_totrct_extract.inc').write_text(
            area[start:area.index('\n}\n', start) + 3], encoding='utf-8')
        (root / 'RNA_prototypes.hh').write_text('#pragma once\n', encoding='utf-8')
        (root / 'as_ios.hh').write_text(
            '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')

        flags = ['-std=c++20', '-O0', '-funsigned-char', '-ffunction-sections', '-w',
                 '-DFMT_HEADER_ONLY', '-include', str(root / 'as_ios.hh')]
        includes = [root, BLENDER / 'editors/screen', BLENDER / 'editors/include', BLENDER / 'blenkernel',
                    BLENDER / 'blenlib', BLENDER / 'makesdna', BLENDER / 'makesrna',
                    BLENDER / 'windowmanager', BLENDER / 'gpu', GUARDED, REPOSITORY / 'intern/ghost',
                    REPOSITORY / 'intern/atomic', REPOSITORY / 'intern/clog',
                    REPOSITORY / 'intern/profile', REPOSITORY / 'extern/fmtlib/include']
        cls.executable = root / 'panel-handle'
        sources = [Path(__file__).with_name('panel_handle_ios_runtime.cc'),
                   BLENDER / 'blenlib/intern/listbase.cc', BLENDER / 'blenlib/intern/rct.cc',
                   *sorted((GUARDED / 'intern').glob('*.cc'))]
        objects = []
        for source in sources:
            objects.append(root / (source.stem + '.o'))
            cls.compile(['xcrun', '--sdk', 'macosx', 'clang++', *flags, *(f'-I{path}' for path in includes),
                         '-c', str(source), '-o', str(objects[-1])])
        write_missing(root / 'missing.s', objects)
        (root / 'missing.c').write_text(
            '#include <stdio.h>\n#include <stdlib.h>\n'
            'void test_missing(const char *name) { printf("FAIL: needs %s\\n", name); exit(1); }\n',
            encoding='utf-8')
        cls.compile(['xcrun', '--sdk', 'macosx', 'clang++', '-Wl,-dead_strip', *map(str, objects),
                     str(root / 'missing.s'), '-x', 'c', str(root / 'missing.c'), '-o', str(cls.executable)])

    @staticmethod
    def compile(command):
        result = subprocess.run(command, capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)

    def test_drag_resizes_within_limits_and_a_tap_does_nothing(self):
        self.run_case('drag')

    def test_a_double_click_is_a_press(self):
        self.run_case('double')

    def test_touch_areas_and_what_keeps_its_presses(self):
        self.run_case('zones')

    def test_no_border_between_panel_and_view(self):
        self.run_case('borders')

    def test_a_saved_narrow_panel_is_widened(self):
        self.run_case('widen')


class HookTests(unittest.TestCase):
    """The rules are tested by running them. This only checks that Blender's code asks for them."""

    def test_hooks(self):
        for path, call in (('editors/screen/area.cc', 'screen_panel_handle_place_ios('),
                           ('editors/screen/screen_draw.cc', 'screen_panel_handle_draw_ios('),
                           ('editors/screen/screen_draw.cc', 'screen_panel_handle_clip_ios('),
                           ('editors/screen/screen_layers_panel_ios.cc', 'screen_panel_handle_widen_ios('),
                           ('editors/screen/screen_ops.cc', 'screen_panel_handle_operatortypes_ios()'),
                           ('windowmanager/intern/wm_event_system.cc', 'ED_screen_panel_press_ios(')):
            self.assertIn(call, (BLENDER / path).read_text(encoding='utf-8'), path)


if __name__ == '__main__':
    unittest.main()
