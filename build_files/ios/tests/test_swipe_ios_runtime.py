#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile the real finger scrolling of the iPad, and swipe with it."""
from concurrent.futures import ThreadPoolExecutor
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


def cut(text, start, end='\n}\n'):
    begin = text.index(start)
    return text[begin:text.index(end, begin) + len(end)]


def write_parts(root):
    """The lines of the window manager that a finger goes through."""
    events = (BLENDER / 'windowmanager/intern/wm_event_system.cc').read_text(encoding='utf-8')
    (root / 'swipe_wm.inc').write_text('\n'.join((
        cut(events, 'static wmEvent *wm_event_add_intern('),
        cut(events, 'static wmEvent *wm_event_add_mousemove('),
        cut(events, 'static eWM_EventFlag wm_event_flag_finger_ios('))), encoding='utf-8')
    (root / 'swipe_hook.inc').write_text(
        cut(events, '      if (ui::swipe_event_ios(C, &win, event)) {', '\n      }\n'), encoding='utf-8')
    (root / 'RNA_prototypes.hh').write_text('#pragma once\n', encoding='utf-8')
    # The computer that runs the test isn't an iPad.
    (root / 'as_ios.hh').write_text(
        '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')


def symbols(kind, objects):
    result = subprocess.run(['xcrun', 'nm', '-gj', kind, *map(str, objects)], capture_output=True, text=True)
    return set(result.stdout.split())


def write_missing(path, objects):
    """Most of Blender isn't in the program. A case that needs more of it fails with the name."""
    missing = sorted(
        name for name in symbols('--undefined-only', objects) - symbols('--defined-only', objects)
        if re.match(r'__Z.*(7blender|CLG_|GHOST_)|_BLI_|_GHOST', name) and not name.startswith('__ZNSt'))
    if platform.machine() == 'arm64':
        code = 'adrp x0, L{0}@PAGE\nadd x0, x0, L{0}@PAGEOFF\nb _test_missing\n'
    else:
        code = 'leaq L{0}(%rip), %rdi\njmp _test_missing\n'
    path.write_text(
        '.text\n' + ''.join(f'.globl {name}\n.p2align 2\n{name}:\n{code.format(i)}'
                            for i, name in enumerate(missing)) +
        '.cstring\n' + ''.join(f'L{i}: .asciz "{name}"\n' for i, name in enumerate(missing)), encoding='utf-8')


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class SwipeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-swipe-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        write_parts(root)
        cls.executable = root / 'swipe'
        includes = [root, INTERFACE, BLENDER / 'editors/include',
                    *(BLENDER / name for name in (
                        'animrig', 'asset_system', 'blenfont', 'blenkernel', 'blenlib', 'blenloader',
                        'blentranslation', 'bmesh', 'depsgraph', 'draw', 'functions', 'geometry', 'gpu', 'imbuf',
                        'makesdna', 'makesrna', 'nodes', 'python', 'render', 'sequencer', 'windowmanager')),
                    GUARDED, *(REPOSITORY / 'intern' / name for name in ('atomic', 'profile', 'clog', 'ghost')),
                    REPOSITORY / 'extern' / 'fmtlib' / 'include']
        compiler = ['xcrun', '--sdk', 'macosx', 'clang++', '-O0', '-w', '-funsigned-char', *cls.flags]

        def compile_file(source):
            output = root / (source.stem + '.o')
            result = subprocess.run(
                [*compiler, '-std=c++20', '-include', str(root / 'as_ios.hh'), *(f'-I{path}' for path in includes),
                 '-c', str(source), '-o', str(output)], capture_output=True, text=True, timeout=600)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)
            return output

        sources = [Path(__file__).with_name('swipe_ios_runtime.cc'),
                   *(BLENDER / 'blenlib/intern' / name for name in ('rct.cc', 'listbase.cc')),
                   *sorted((GUARDED / 'intern').glob('*.cc'))]
        with ThreadPoolExecutor() as pool:
            objects = list(pool.map(compile_file, sources))
        write_missing(root / 'missing.s', objects)
        result = subprocess.run(
            [*compiler, '-Wl,-dead_strip', *map(str, objects), str(root / 'missing.s'), '-o', str(cls.executable)],
            capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)

    def test_a_tap_presses_as_it_lifts(self):
        self.run_case('tap')

    def test_an_up_or_down_swipe_on_any_button_scrolls_and_uses_nothing(self):
        self.run_case('swipe')

    def test_a_sideways_swipe_changes_only_numbers(self):
        self.run_case('sideways')

    def test_a_resting_finger_drags(self):
        self.run_case('hold')

    def test_a_finger_taken_away_taps_nothing_and_drags_no_more(self):
        self.run_case('cancelled')

    def test_closing_turning_and_opening_a_file_under_the_finger(self):
        self.run_case('interrupted')

    def test_a_quick_swipe_goes_on_and_a_touch_stops_it(self):
        self.run_case('glide')

    def test_curves_colours_text_and_edges_keep_the_finger(self):
        self.run_case('keeps_finger')

    def test_the_pencil_scrolls_only_from_empty_space(self):
        self.run_case('pencil')

    def test_a_quick_second_flick_on_the_file_screen_scrolls_too(self):
        self.run_case('file_screen')

    def test_a_second_tap_does_nothing_after_a_folder_opened(self):
        self.run_case('file_folder_opened')

    def test_a_double_tap_does_not_write_over_a_file(self):
        self.run_case('file_saving')

    def test_a_long_press_on_a_file_opens_its_menu(self):
        self.run_case('file_long_press')

    def test_the_file_settings_scroll_by_finger(self):
        self.run_case('file_settings')

    def test_a_quick_second_flick_in_the_settings_presses_nothing(self):
        self.run_case('double')

    def test_a_mouse_is_as_before(self):
        self.run_case('mouse')

    def test_what_fits_does_not_scroll(self):
        self.run_case('fits')

    def test_the_sidebar_and_its_tabs_scroll_apart(self):
        self.run_case('sidebar')

    def test_the_toolbar(self):
        self.run_case('toolbar')

    def test_a_long_list_in_the_settings_scrolls_itself(self):
        self.run_case('long_list')

    def test_the_handle_of_a_section_reorders(self):
        self.run_case('panel_handle')

    def test_menus_and_running_tools_are_left_alone(self):
        self.run_case('something_else')


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class SwipeSanitizerTests(SwipeTests):
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
             '-fno-sanitize=alignment', '-fno-sanitize=vptr')  # The thread data of guardedalloc needs 128 bytes, ASan gives 64.


if __name__ == '__main__':
    unittest.main()
