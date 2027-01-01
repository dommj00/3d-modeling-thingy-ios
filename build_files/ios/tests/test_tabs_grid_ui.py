#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check how the iPad tab grid is connected. Supporting checks, the rules are run by
`test_tabs_grid_runtime.py`."""
from pathlib import Path
import re
import unittest

BLENDER = Path(__file__).resolve().parents[3] / 'source' / 'blender'
EDITORS = BLENDER / 'editors'


def read(path):
    return (EDITORS / path).read_text(encoding='utf-8')


def function_source(text, start):
    begin = text.index(start)
    return text[begin:text.index('\n}\n', begin)]


class TabsGridHookTests(unittest.TestCase):
    def test_saved_region_is_not_changed(self):
        source = function_source(read('screen/area.cc'), 'static void region_rect_recursive(')
        self.assertIn('alignment = RGN_ALIGN_TOP;\n    prefsizey = tabs_grid_height;', source)
        self.assertNotIn('region->alignment =', source)
        # Restored after the function stored the placed size.
        self.assertLess(source.index('region->sizey = (region->winy'),
                        source.index('region->sizey = saved_size[1]'))
        self.assertIn('is_hidden ? 0 :', source)

    def test_every_hook_in_shared_files_is_ipad_only(self):
        names = ('tabs_grid', 'buttons_tabs_region', 'tab_tile_swipe', 'tab_tile_text_scale_ios = 0')
        for path in ('screen/area.cc', 'space_buttons/space_buttons.cc',
                     'space_buttons/buttons_intern.hh', 'interface/interface_handlers.cc',
                     'interface/interface_intern.hh'):
            depth = []
            found = 0
            for line in read(path).splitlines():
                if re.match(r'\s*#\s*if', line):
                    depth.append(line.strip())
                elif re.match(r'\s*#\s*endif', line):
                    depth.pop()
                elif any(name in line for name in names):
                    found += 1
                    self.assertIn('#if OS_IOS', depth, f'{path}: {line}')
            self.assertGreater(found, 0, path)

    def test_height_is_updated_before_drawing(self):
        source = read('space_buttons/buttons_tabs_ios.cc')
        layout = function_source(source, 'void buttons_tabs_region_layout_ios(')
        self.assertLess(layout.index('buttons_context_compute('), layout.index('tabs_grid_calc_for_area('))
        self.assertLess(layout.index('return;'), layout.index('ED_area_tag_region_size_update('))
        # The settings are only laid out in the same redraw when they come after the tabs.
        create = function_source(read('space_buttons/space_buttons.cc'), 'static SpaceLink *buttons_create(')
        self.assertLess(create.index('RGN_TYPE_NAV_BAR'), create.index('RGN_TYPE_WINDOW'))

    def test_tabs_come_from_the_live_list(self):
        source = function_source(read('space_buttons/buttons_tabs_ios.cc'), 'bool buttons_tabs_grid_draw_ios(')
        self.assertIn('RNA_property_enum_items_gettexted(', source)
        self.assertIn('ED_buttons_tab_has_search_result(sbuts, cells[i].list_index)', source)
        self.assertEqual(set(re.findall(r'BCONTEXT_\w+', source)), {'BCONTEXT_SEPARATOR'})

    def test_visible_tabs_menu_has_the_last_tile(self):
        source = read('space_buttons/buttons_tabs_ios.cc')
        self.assertIn('"PROPERTIES_PT_visibility"', source)
        self.assertIn('visibility_tile.rect = tile_rect(cells.size());', source)

    def test_tiles_act_on_release_and_do_not_use_the_selected_flag(self):
        source = function_source(read('interface/interface_handlers.cc'), 'static int do_but_TOG(bContext *C, Button *but, HandleButtonData *data, const wmEvent *event)\n{')
        hook = source[source.index('#if OS_IOS'):source.index('#endif')]
        self.assertIn('BUTTON_STATE_WAIT_RELEASE', hook)
        self.assertNotIn('UI_SELECT', hook)
        self.assertLess(source.index('#if OS_IOS'), source.index('do_but_ANY_drag_toggle'))

    def test_new_files_are_built(self):
        for folder, names in (('interface', ('interface_tabs_ios.cc', 'interface_tabs_ios.hh')),
                              ('space_buttons', ('buttons_tabs_ios.cc', 'buttons_tabs_grid_ios.hh'))):
            cmake = read(f'{folder}/CMakeLists.txt')
            for name in names:
                self.assertIn(f'\n  {name}\n', cmake)
                self.assertTrue((EDITORS / folder / name).is_file())


if __name__ == '__main__':
    unittest.main()
