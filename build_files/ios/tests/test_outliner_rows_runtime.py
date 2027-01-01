#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the real rules of the iPad Outliner's rows, columns and header."""
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
OUTLINER = BLENDER / 'editors' / 'space_outliner'

# The only places in the Outliner where the height of a usual button is right, not that of a row.
UNIT_HEIGHT_ALLOWED = {
    'outliner_intern.hh': {
        '#  define OL_ROW_HEIGHT UI_UNIT_Y': 'the desktop row height itself',
        '#define OL_ROW_PAD ((OL_ROW_HEIGHT - UI_UNIT_Y) / 2)': 'centers a usual icon in a taller row',
    },
    'outliner_draw.cc': {
        'float aspect = (0.8f * UI_UNIT_Y) / ICON_DEFAULT_HEIGHT;': 'icons keep their size',
        'UI_UNIT_Y,': 'the box of the item icon, already moved up by OL_ROW_PAD',
        'const float radius = UI_UNIT_Y / 4.0f;': 'corners of the circle behind an icon',
        'float(ys + OL_ROW_PAD) + UI_UNIT_Y,': 'the circle behind an icon is as high as the icon',
        'float(center_y) + UI_UNIT_Y,': 'the circle behind an icon is as high as the icon',
        'const float radius = OS_IOS ? OL_ROW_HEIGHT / 5.0f : UI_UNIT_Y / 8.0f;': 'desktop corners as before',
    },
    'outliner_tools.cc': {
        'block, search, ICON_VIEWZOOM, sizeof(search), 0, 0, menu_width, UI_UNIT_Y, "");':
            'the search field of a pop-up, which is not a row',
    },
}


class OutlinerRowSourceTests(unittest.TestCase):
    def test_every_other_use_of_the_button_height_has_a_reason(self):
        found = {}
        for path in sorted(OUTLINER.rglob('*')):
            if path.suffix not in {'.cc', '.hh'}:
                continue
            for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
                if 'UI_UNIT_Y' not in line or path.name == 'outliner_header_ios.cc':
                    # The buttons in the header are not rows either.
                    continue
                self.assertIn(line.strip(), UNIT_HEIGHT_ALLOWED.get(path.name, {}), f'{path.name}:{number}')
                found.setdefault(path.name, set()).add(line.strip())
        self.assertEqual(found, {name: set(lines) for name, lines in UNIT_HEIGHT_ALLOWED.items()})


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class OutlinerRowsRuntimeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-outliner-rows-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        directory = Path(cls.directory.name)
        source = (OUTLINER / 'outliner_utils.cc').read_text(encoding='utf-8')
        function, = re.findall(r'^TreeElement \*outliner_find_item_at_y\(.*?^}\n', source, re.M | re.S)
        (directory / 'find_item_at_y.inc').write_text(function, encoding='utf-8')
        cls.executable = directory / 'outliner-rows-runtime'
        includes = [directory, OUTLINER, BLENDER / 'editors/interface', BLENDER / 'blenlib', BLENDER / 'makesdna',
                    REPOSITORY / 'intern/guardedalloc', REPOSITORY / 'intern/atomic']
        command = ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', '-funsigned-char', *cls.flags,
                   *(f'-I{path}' for path in includes),
                   str(Path(__file__).with_name('outliner_rows_runtime.cc')), '-o', str(cls.executable)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)
        self.assertEqual(result.stderr, '')

    def test_rows_are_never_lower_than_36_points(self):
        self.run_case('rows')

    def test_tap_finds_the_row_at_the_top_middle_and_end_of_the_list(self):
        self.run_case('hit')

    def test_columns_are_36_points_with_three_and_leave_room_for_the_name(self):
        self.run_case('columns')

    def test_header_uses_one_row_when_short_without_flicker(self):
        self.run_case('header')

    def test_menu_of_a_tile_stays_on_screen(self):
        self.run_case('popup')


class OutlinerRowsSanitizerTests(OutlinerRowsRuntimeTests):
    """The same cases, stopping at any memory error or undefined behavior."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all')


if __name__ == '__main__':
    unittest.main()
