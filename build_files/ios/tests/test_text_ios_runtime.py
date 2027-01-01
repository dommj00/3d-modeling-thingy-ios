#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the real rules for the sizes of text on the iPad."""
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

from test_theme_ios_runtime import without_ios_blocks

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
INTERFACE = BLENDER / 'editors' / 'interface'


class TextSourceTests(unittest.TestCase):
    def test_other_platforms_keep_one_size(self):
        for name in ('interface_style.cc', 'interface_widgets.cc', 'interface_handlers.cc'):
            text = (INTERFACE / name).read_text(encoding='utf-8')
            self.assertRegex(text, r'text_ios|_text_\w+_ios\(')
            # The version for other platforms has an `#else` for the hint of an empty field.
            text = text.replace('''#if OS_IOS
      placeholder_color_ios(col);
#else
      col[3] *= UI_INPUT_HINT_ALPHA;
#endif
''', '      col[3] *= UI_INPUT_HINT_ALPHA;\n')
            self.assertNotRegex(without_ios_blocks(text), r'text_ios::|button_text_\w+_ios\(|placeholder_color_ios')

    def test_marker_was_cleared_by_older_versions(self):
        dna = (BLENDER / 'makesdna/DNA_userdef_types.h').read_text(encoding='utf-8')
        self.assertIn('USER_FLAG_IOS_TEXT = USER_FLAG_UNUSED_7,', dna)
        self.assertIn('USER_FLAG_UNUSED_7 = (1 << 7), /* cleared */', dna)
        versioning = (BLENDER / 'blenloader/intern/versioning_userdef.cc').read_text(encoding='utf-8')
        self.assertRegex(versioning, r'userdef->flag &= ~eUserPref_Flag\([^;]*USER_FLAG_UNUSED_7')

    def test_code_keeps_its_fixed_width_font(self):
        for name in ('space_text/text_draw.cc', 'space_info/textview.cc'):
            text = (BLENDER / 'editors' / name).read_text(encoding='utf-8')
            self.assertIn('blf_mono_font', text)
            self.assertNotIn('text_ios', text)


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class TextRuntimeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-text-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        cls.executable = Path(cls.directory.name) / 'text-runtime'
        includes = [INTERFACE, BLENDER / 'makesdna', BLENDER / 'blenlib',
                    REPOSITORY / 'intern/guardedalloc', REPOSITORY / 'intern/atomic']
        result = subprocess.run(
            ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', '-funsigned-char', *cls.flags,
             *(f'-I{path}' for path in includes), str(Path(__file__).with_name('text_ios_runtime.cc')),
             '-o', str(cls.executable)], capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)
        self.assertEqual(result.stderr, '')

    def test_sizes_of_the_design(self):
        self.run_case('table')

    def test_nothing_is_cut_off_that_was_readable(self):
        self.run_case('fit')

    def test_saved_sizes_change_once_and_only_if_they_were_blenders(self):
        self.run_case('once')


class TextSanitizerTests(TextRuntimeTests):
    """The same cases, stopping at any memory error or undefined behavior."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all')


if __name__ == '__main__':
    unittest.main()
