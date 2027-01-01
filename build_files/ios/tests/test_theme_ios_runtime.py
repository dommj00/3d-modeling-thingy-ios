#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the real iPad colors on top of Blender's real default theme."""
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
DEFAULT_THEME = REPOSITORY / 'release/datafiles/userdef/userdef_default_theme.c'


def without_ios_blocks(text):
    """The file as other platforms see it. The blocks used here have no `#else`."""
    return re.sub(r'^#if OS_IOS\n(?:(?!#if|#else|#endif).*\n)*#endif\n', '', text, flags=re.M)


class ThemeSourceTests(unittest.TestCase):
    def test_only_the_ipad_applies_the_colors(self):
        for name in ('blenkernel/intern/blendfile.cc', 'editors/interface/resources.cc',
                     'editors/space_userpref/userpref_ops.cc'):
            text = (BLENDER / name).read_text(encoding='utf-8')
            self.assertRegex(text, r'theme_ios::|use_blender_colors')
            self.assertNotRegex(without_ios_blocks(text), r'theme_ios::|use_blender_colors')

    def test_marker_was_cleared_by_older_versions(self):
        dna = (BLENDER / 'makesdna/DNA_userdef_types.h').read_text(encoding='utf-8')
        self.assertIn('USER_FLAG_IOS_THEME = USER_FLAG_UNUSED_6,', dna)
        self.assertIn('USER_FLAG_UNUSED_6 = (1 << 6), /* cleared */', dna)
        versioning = (BLENDER / 'blenloader/intern/versioning_userdef.cc').read_text(encoding='utf-8')
        self.assertRegex(versioning, r'userdef->flag &= ~eUserPref_Flag\([^;]*USER_FLAG_UNUSED_6')

    def test_presets_start_from_blenders_colors(self):
        text = (REPOSITORY / 'scripts/startup/bl_ui/space_userpref.py').read_text(encoding='utf-8')
        self.assertIn('reset_default_theme(use_blender_colors=True)', text)


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class ThemeRuntimeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-theme-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        directory = Path(cls.directory.name)
        cls.executable = directory / 'theme-runtime'
        rows = (BLENDER / 'editors/space_outliner/outliner_rows_draw_ios.hh').read_text(encoding='utf-8')
        faded, = re.findall(r'ROW_HIGHLIGHT_FADED_ALPHA_IOS = ([\d.]+)f;', rows)
        includes = [BLENDER / path for path in ('blenkernel', 'blenlib', 'blenloader', 'makesdna')]
        includes += [REPOSITORY / 'intern/guardedalloc', REPOSITORY / 'intern/atomic']
        compiler = ['xcrun', '--sdk', 'macosx']
        options = ['-O0', '-funsigned-char', *cls.flags, *(f'-I{path}' for path in includes)]
        theme = directory / 'theme.o'
        for command in (
                [*compiler, 'clang', '-std=c11', *options, '-c', str(DEFAULT_THEME), '-o', str(theme)],
                [*compiler, 'clang++', '-std=c++20', *options, f'-DFADED_ACTIVE={faded}',
                 str(Path(__file__).with_name('theme_ios_runtime.cc')), str(theme), '-o', str(cls.executable)],
        ):
            result = subprocess.run(command, capture_output=True, text=True, timeout=300)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)
        self.assertEqual(result.stderr, '')

    def test_values_of_the_design(self):
        self.run_case('table')

    def test_colors_with_a_meaning_and_blenders_theme_are_kept(self):
        self.run_case('kept')

    def test_text_and_edges_are_readable(self):
        self.run_case('contrast')

    def test_corners(self):
        self.run_case('corners')

    def test_saved_theme_changes_once_and_only_if_it_was_blenders(self):
        self.run_case('once')


class ThemeSanitizerTests(ThemeRuntimeTests):
    """The same cases, stopping at any memory error or undefined behavior."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all')


if __name__ == '__main__':
    unittest.main()
