#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the real rules of the iPad tab grid in the Properties editor."""
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
GUARDED = REPOSITORY / 'intern' / 'guardedalloc'


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class TabsGridRuntimeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-tabs-grid-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        cls.executable = Path(cls.directory.name) / 'tabs-grid-runtime'
        # Blender's own allocator is known to under-align one thread-local on macOS. Only that check,
        # in only that file, is left out of the sanitizer run.
        ignore = Path(cls.directory.name) / 'ignore.txt'
        ignore.write_text('[alignment]\nsrc:*/guardedalloc/intern/memory_usage.cc\n', encoding='utf-8')
        flags = [*cls.flags, f'-fsanitize-ignorelist={ignore}'] if cls.flags else []
        includes = [BLENDER / 'editors/space_buttons', BLENDER / 'blenlib', BLENDER / 'makesdna',
                    GUARDED, REPOSITORY / 'intern' / 'atomic', REPOSITORY / 'intern' / 'profile',
                    REPOSITORY / 'extern' / 'fmtlib' / 'include']
        command = ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', '-funsigned-char',
                   *flags, *(f'-I{path}' for path in includes),
                   str(Path(__file__).with_name('tabs_grid_runtime.cc')),
                   *map(str, sorted((GUARDED / 'intern').glob('*.cc'))),
                   '-o', str(cls.executable)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)
        self.assertEqual(result.stderr, '')

    def test_tile_sizes_and_rows_for_every_tab_count(self):
        self.run_case('sizes')

    def test_narrow_panel_uses_the_column_without_flicker(self):
        self.run_case('width')

    def test_short_panel_scrolls_then_uses_the_column(self):
        self.run_case('height')

    def test_selected_tab_is_scrolled_into_view(self):
        self.run_case('scroll')

    def test_separators_get_no_tile_but_keep_search_numbers(self):
        self.run_case('mapping')


class TabsGridSanitizerTests(TabsGridRuntimeTests):
    """The same cases, stopping at any memory error or undefined behavior."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all')


if __name__ == '__main__':
    unittest.main()
