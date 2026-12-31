#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the real rules for the 3D viewport that the iPad's icon bar works on."""
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
INTERFACE = BLENDER / 'editors' / 'interface'
GUARDED = REPOSITORY / 'intern' / 'guardedalloc'


def cut(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin) + len(end)]


class ViewTargetSourceTests(unittest.TestCase):
    def test_every_step_looks_the_target_up_first(self):
        handlers = (INTERFACE / 'interface_handlers.cc').read_text(encoding='utf-8')
        body = cut(handlers, 'static void apply_but_funcs_after(bContext *C)\n{', '\n}\n')
        steps = re.findall(r'if \(after\.(popup_op|optype|rnapoin|rename_full_func|func|apply_func|funcN|'
                           r'handle_func|rename_func)( && target\.enter\(\))?\) \{', body)
        self.assertEqual(len(steps), 9)
        self.assertEqual([name for name, guard in steps if not guard], [])

    def test_menus_close_before_they_use_a_viewport_that_is_gone(self):
        handlers = (INTERFACE / 'interface_handlers.cc').read_text(encoding='utf-8')
        body = cut(handlers, 'static int handle_menus_recursive(bContext *C,', '\n}\n')
        self.assertLess(body.index('view_target_is_gone_ios(C, menu)'), body.index('region_find_active_but'))
        popup = (INTERFACE / 'regions/interface_region_popup.cc').read_text(encoding='utf-8')
        refresh = cut(popup, 'static void block_region_refresh(', '\n}\n')
        self.assertLess(refresh.index('view_target_is_gone_ios(C, handle)'), refresh.index('handle->ctx_area;'))


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class ViewTargetRuntimeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-view-target-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        handlers = (INTERFACE / 'interface_handlers.cc').read_text(encoding='utf-8')
        (root / 'afterfunc_struct.inc').write_text(cut(handlers, 'struct AfterFunc {', '\n};\n'), encoding='utf-8')
        (root / 'afterfunc_apply.inc').write_text(
            cut(handlers, 'static void apply_but_funcs_after(bContext *C)\n{', '\n}\n'), encoding='utf-8')
        # The computer that runs the test isn't an iPad.
        (root / 'as_ios.hh').write_text(
            '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')

        cls.executable = root / 'view-target-runtime'
        includes = [root, INTERFACE, BLENDER / 'editors/include', BLENDER / 'blenkernel', BLENDER / 'blenlib',
                    BLENDER / 'blentranslation', BLENDER / 'makesdna', BLENDER / 'makesrna', BLENDER / 'gpu',
                    BLENDER / 'windowmanager', BLENDER / 'blenfont', BLENDER / 'imbuf', GUARDED,
                    *(REPOSITORY / 'intern' / name for name in ('atomic', 'profile', 'clog', 'ghost')),
                    REPOSITORY / 'extern' / 'fmtlib' / 'include']
        result = subprocess.run(
            ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', '-funsigned-char', '-Wl,-dead_strip',
             '-Wl,-undefined,dynamic_lookup', *cls.flags, '-include', str(root / 'as_ios.hh'),
             *(f'-I{path}' for path in includes),
             str(Path(__file__).with_name('view_target_runtime.cc')), str(BLENDER / 'blenlib/intern/listbase.cc'),
             *map(str, sorted((GUARDED / 'intern').glob('*.cc'))), '-o', str(cls.executable)],
            capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)

    def test_two_viewports(self):
        self.run_case('two_views')

    def test_closed_while_the_menu_is_open(self):
        self.run_case('closed_while_open')

    def test_closed_by_the_action(self):
        self.run_case('closed_by_action')

    def test_screen_changed_by_the_action(self):
        self.run_case('screen_changed')

    def test_file_loaded_by_the_action(self):
        self.run_case('file_loaded')

    def test_quad_view(self):
        self.run_case('quad_view')

    def test_two_windows(self):
        self.run_case('two_windows')

    def test_dialogs_get_the_same_viewport(self):
        self.run_case('nested')

    def test_other_menus_are_as_before(self):
        self.run_case('without_target')

    def test_tools_start_inside_the_viewport(self):
        self.run_case('start')


class ViewTargetSanitizerTests(ViewTargetRuntimeTests):
    """The same cases, stopping at any use of something that was freed."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
             '-fno-sanitize=alignment')  # The thread data of guardedalloc needs 128 bytes, ASan gives 64.


if __name__ == '__main__':
    unittest.main()
