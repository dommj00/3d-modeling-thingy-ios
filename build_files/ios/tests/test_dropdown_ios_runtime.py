#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the real rules of the iPad's menus."""
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

from test_theme_ios_runtime import without_ios_blocks

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
INTERFACE = BLENDER / 'editors' / 'interface'


class DropdownSourceTests(unittest.TestCase):
    def test_other_platforms_only_have_the_empty_hooks(self):
        for name in ('interface_layout.cc', 'interface.cc', 'interface_handlers.cc', 'interface_widgets.cc',
                     'regions/interface_region_popup.cc', 'regions/interface_region_menu_popup.cc',
                     'regions/interface_region_popover.cc', 'regions/interface_region_search.cc'):
            text = (INTERFACE / name).read_text(encoding='utf-8')
            self.assertIn('interface_dropdown_button_ios.hh', text)
            hooks = r'dropdown_(?!icon_|is_touch_|row_height_|text_scale_|scrolls_by_drag_)\w+_ios\(|checkbox_rect_ios|is_menu_back_ios'
            self.assertRegex(text, r'dropdown_\w+_ios\(')
            self.assertNotRegex(without_ios_blocks(text.replace('#else\n  UNUSED_VARS(zoom);\n#endif', '#endif')), hooks)

    def test_pie_menus_are_not_menus(self):
        layout = (INTERFACE / 'interface_layout.cc').read_text(encoding='utf-8')
        self.assertIn('block->is_dropdown_ios = type == LayoutType::Menu;', layout)

    def test_keyboard_is_asked_from_the_system(self):
        self.assertIn('extern "C" bool GHOST_IOS_HasHardwareKeyboard()\n{\n  return GCKeyboard.coalescedKeyboard != nil;',
                      (REPOSITORY / 'intern/ghost/intern/GHOST_IOSModifierBelt.mm').read_text(encoding='utf-8'))


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class DropdownRuntimeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-dropdown-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        cls.executable = Path(cls.directory.name) / 'dropdown-runtime'
        result = subprocess.run(
            ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', *cls.flags, f'-I{INTERFACE}',
             f'-I{BLENDER / "makesdna"}', f'-I{BLENDER / "blenlib"}',
             str(Path(__file__).with_name('dropdown_ios_runtime.cc')), '-o', str(cls.executable)],
            capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)
        self.assertEqual(result.stderr, '')

    def test_rows_are_high_enough_and_stay_in_order(self):
        self.run_case('rows')

    def test_drag_scrolls_and_never_picks(self):
        self.run_case('touch')

    def test_submenus_cover_their_menu_three_levels_deep(self):
        self.run_case('place')


class DropdownSanitizerTests(DropdownRuntimeTests):
    """The same cases, stopping at any memory error or undefined behavior."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all')


if __name__ == '__main__':
    unittest.main()
