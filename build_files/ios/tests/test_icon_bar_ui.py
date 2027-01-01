#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
The iPad's icon bar: which icons, in what order, when they are dimmed and what they show.

That nothing is missing is checked by `test_topbar_inventory.py`.
"""
import ast
from pathlib import Path
import re
import subprocess
import sys
from types import SimpleNamespace
import unittest

import topbar_inventory as inventory

REPOSITORY = Path(__file__).resolve().parents[3]

# As approved, `|` is a line between groups.
ORDER = '''BLENDER FILE EDIT UNDO REDO | MODE VIEW SELECT ADD OBJECT |
ORIENTATION SNAPPING PROPORTIONAL OVERLAYS SHADING_SOLID | RENDER WINDOW WORKSPACE'''.split()

OBJECT = ('MESH', 'OBJECT', 'OBJECT')
EDIT_MESH = ('MESH', 'EDIT', 'EDIT_MESH')
SCULPT = ('MESH', 'SCULPT', 'SCULPT')
TEXTURE = ('MESH', 'TEXTURE_PAINT', 'PAINT_TEXTURE')


def bar(types, case, condition=(), **options):
    """The icons that are directly in the bar, without what is in their menus."""
    module = sys.modules['bl_ui.space_topbar_ios']
    context = inventory.make_context(case, dict(condition), in_topbar=True, **options)
    if options.get('areas') == 0:
        # `ED_icon_bar_region_layout_ios` doesn't set it then.
        context._known['ios_target_area'] = None
    lines = []
    separator = inventory.Layout.separator if 'separator' in inventory.Layout.__dict__ else None
    entries = []

    def record(self, *_args, type='AUTO', **_kwargs):
        if type == 'LINE' and not self.path:
            self.entries.append(inventory.Entry(name='|', options={}, path=(), layout=self, drawn={},
                                                operator_context=None))
    inventory.Layout.separator = record
    try:
        entries = inventory.draw_header(types, context, 'TOPBAR_HT_upper_bar')
    finally:
        if separator is None:
            del inventory.Layout.separator
    for entry in entries:
        if entry.path or 'icon_value' not in entry.drawn and entry.name != '|' and not entry.options.get('icon_value'):
            continue
        value = entry.drawn.get('icon_value', entry.options.get('icon_value'))
        icon = '|' if entry.name == '|' else module._ICONS[value - 1000]
        lines.append(SimpleNamespace(icon=icon, name=entry.name, usable=entry.layout.usable(), entry=entry))
    return lines


def names(icons):
    return [icon.icon for icon in icons]


def find(icons, name):
    result, = [icon for icon in icons if icon.icon.startswith(name)]
    return result


def child_order():
    types = inventory.load('ios')
    for case in inventory.MODES:
        icons = bar(types, case)
        assert names(icons) == ORDER, (case, names(icons))
        # Also without a viewport: the icons stay in place.
        icons = bar(types, case, areas=0)
        assert names(icons) == ORDER, (case, names(icons))
        for icon in icons[6:17]:
            assert icon.icon == '|' or not icon.usable, icon.icon
        assert all(icon.usable for icon in icons[:5] + icons[18:]), case


def child_dimmed():
    types = inventory.load('ios')
    dimmed = {case: {icon.icon for icon in bar(types, case) if not icon.usable}
              for case in (OBJECT, EDIT_MESH, SCULPT, TEXTURE, ('ARMATURE', 'EDIT', 'EDIT_ARMATURE'))}
    assert dimmed[OBJECT] == dimmed[EDIT_MESH] == set(), dimmed
    assert dimmed[SCULPT] == {'SELECT', 'ADD', 'ORIENTATION', 'PROPORTIONAL'}, dimmed[SCULPT]
    assert dimmed[('ARMATURE', 'EDIT', 'EDIT_ARMATURE')] == {'PROPORTIONAL'}
    assert {'SELECT', 'ADD', 'ORIENTATION', 'SNAPPING', 'PROPORTIONAL'} <= dimmed[TEXTURE]


def child_states():
    types = inventory.load('ios')

    def icons(case=OBJECT, **condition):
        return names(bar(types, case, condition))
    assert 'SNAPPING_ON' in icons(use_snap=True)
    # Its snapping is another setting, that is never off.
    assert 'SNAPPING' in icons(SCULPT, use_snap=True)
    assert 'PROPORTIONAL_ON' in icons(use_proportional_edit_objects=True)
    assert 'PROPORTIONAL' in icons(EDIT_MESH, use_proportional_edit_objects=True)
    assert 'PROPORTIONAL_ON' in icons(EDIT_MESH, use_proportional_edit=True)
    assert 'OVERLAYS_OFF' in icons(show_overlays=False)
    for shading in ('WIREFRAME', 'SOLID', 'MATERIAL', 'RENDERED'):
        assert f'SHADING_{shading}' in icons(type=shading)
    assert 'SHADING_SOLID_XRAY' in icons(show_xray=True)
    assert 'SHADING_SOLID' in icons(show_xray_wireframe=True)
    assert 'SHADING_WIREFRAME_XRAY' in icons(type='WIREFRAME', show_xray_wireframe=True)
    assert 'SHADING_SOLID_XRAY' in icons(('ARMATURE', 'POSE', 'POSE'), show_xray_bone=True)


def child_target():
    """Every icon of the viewport gets the viewport, and nothing else does."""
    types = inventory.load('ios')
    for case in inventory.MODES:
        for target in (0, 1):
            icons = bar(types, case, areas=2, target=target)
            for index, icon in enumerate(icons):
                area = icon.entry.layout.pointers.get('ios_target_area')
                if icon.icon == '|':
                    continue
                assert (area is not None) == (6 <= index <= 16), (icon.icon, area)
                assert area is None or area.x == target
    # Undo is what Blender dims by itself, with the poll of the operator.
    icons = bar(types, OBJECT)
    assert [find(icons, name).name for name in ('UNDO', 'REDO')] == ['operator ed.undo', 'operator ed.redo']


def child_added():
    """What add-ons put in the menus and headers that the bar replaces."""
    types = inventory.load('ios')
    module = sys.modules['bl_ui.space_topbar_ios']

    def draw_added(self, _context):
        self.layout.menu('VIEW3D_MT_from_an_addon')

    # The way `_GenericUI` of `_bpy_types.py` does it.
    for name in ('TOPBAR_MT_editor_menus', 'VIEW3D_MT_editor_menus', 'VIEW3D_HT_header'):
        cls = getattr(types, name)

        def draw(self, context, funcs=(cls.draw, draw_added)):
            for func in funcs:
                func(self, context)
        draw._draw_funcs = [cls.draw, draw_added]
        cls.draw = draw
        assert module._split_draw_functions(cls)[1] == [draw_added]

    for case in inventory.MODES:
        paths = set()
        context = inventory.make_context(case, {}, in_topbar=True)
        for entry in inventory.draw_header(types, context, 'TOPBAR_HT_upper_bar'):
            if entry.name == 'menu VIEW3D_MT_from_an_addon':
                paths.add(entry.path)
        assert paths == {('TOPBAR_MT_blender',), ('VIEW3D_MT_ios_object',)}, (case, paths)
        context = inventory.make_context(case, {'show_region_tool_header': False})
        entries = inventory.draw_header(types, context, 'VIEW3D_HT_tool_header')
        assert 'menu VIEW3D_MT_from_an_addon' in {entry.name for entry in entries if entry.path == ()}


def child_unregister():
    types = inventory.load('ios')
    module = sys.modules['bl_ui.space_topbar_ios']
    names = [name for name, _func in module._BEFORE + module._AFTER]
    assert all(len(getattr(types, name).draw_funcs) == 2 for name in names)
    sys.modules['bl_ui'].unregister()
    assert all(len(getattr(types, name).draw_funcs) == 1 for name in names)


class IconBarTests(unittest.TestCase):
    def run_child(self, name):
        result = subprocess.run([sys.executable, '-B', __file__, name], capture_output=True, text=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stderr[-3000:])

    def test_order(self):
        self.run_child('child_order')

    def test_dimmed_when_a_mode_does_not_have_it(self):
        self.run_child('child_dimmed')

    def test_icons_show_what_is_on(self):
        self.run_child('child_states')

    def test_works_on_one_viewport(self):
        self.run_child('child_target')

    def test_addons(self):
        self.run_child('child_added')

    def test_unregister(self):
        self.run_child('child_unregister')

    def test_blender_has_every_option(self):
        """The stand-in for Blender's layouts takes any option, the real ones don't."""
        api = (REPOSITORY / 'source/blender/makesrna/intern/rna_ui_api.cc').read_text(encoding='utf-8')
        helpers = dict(re.findall(r'^(?:static )?void (api_ui_\w+)\([^)]*\)\s*\{\n(.*?)^\}', api, re.M | re.S))

        def options(text):
            result = set(re.findall(r'\bRNA_def_\w+\(\s*func,\s*"(\w+)"', text))
            for name in re.findall(r'\b(api_ui_\w+)\(', text):
                result |= options(helpers[name])
            return result
        functions = {part.partition('"')[0]: options(part)
                     for part in re.split(r'RNA_def_function\(\s*srna,\s*"', api)[1:]}
        self.assertIn('icon_value', functions['menu'])
        self.assertNotIn('icon_value', functions['operator_menu_enum'])

        checked = 0
        for name in ('space_topbar_ios.py', 'space_layers_ios.py'):
            script = (REPOSITORY / 'scripts/startup/bl_ui' / name).read_text(encoding='utf-8')
            for node in ast.walk(ast.parse(script)):
                if not (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)):
                    continue
                if node.func.attr not in functions:
                    continue
                used = {keyword.arg for keyword in node.keywords if keyword.arg}
                self.assertLessEqual(used, functions[node.func.attr], f'{name}:{node.lineno} {node.func.attr}')
                checked += 1
        self.assertGreater(checked, 50)

    def test_icon_numbers(self):
        header = (REPOSITORY / 'source/blender/editors/include/UI_icons_ios.hh').read_text(encoding='utf-8')
        icons = re.findall(r'^DEF_ICON\w*\(IOS_BAR_(\w+)\)', header, re.M)
        script = (REPOSITORY / 'scripts/startup/bl_ui/space_topbar_ios.py').read_text(encoding='utf-8')
        self.assertEqual(re.findall(r"'(\w+)'", script.partition('_ICONS = (')[2].partition(')')[0]), icons)
        self.assertTrue(re.findall(r'^DEF_ICON\w*\((\w+)\)', header, re.M)[0] == 'IOS_BAR_BLENDER')


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1].startswith('child_'):
        globals()[sys.argv[1]]()
    else:
        unittest.main()
