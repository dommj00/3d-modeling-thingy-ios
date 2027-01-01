#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
Every row of the main menus of the iPad's top bar, and of what they open, has an icon.

The menus are opened for every mode and type of object, see `topbar_inventory.py`. What C++ adds to
them is read from the source.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import ast
import re
import subprocess
import sys
from types import SimpleNamespace
import unittest

import test_dropdown_icons_ios as dropdown_icons

SOURCE = dropdown_icons.SOURCE

# File, Edit, View, Select, Add, Object, Mesh, Vertex, Edge, Face, Sculpt, Mask and Face Sets.
MENUS = re.compile(
    r'TOPBAR_MT_(file|edit|edit_armature_add)|'
    r'VIEW3D_MT_(view|add|select_\w+|(mesh|curve|surface|metaball|edit_curves)_add|'
    r'edit_mesh(_vertices|_edges|_faces)?|sculpt|mask|face_sets)')

# Rows that a menu type or a template makes in C++: their names, or what they are for.
MADE_IN_CXX = {
    'menu TOPBAR_MT_undo_history': ['Undo History'],
    'menu TOPBAR_MT_file_open_recent': ['Open Recent'],
    'menu OBJECT_MT_link_to_collection': ['Link to Collection'],
    'menu OBJECT_MT_move_to_collection': ['Move to Collection'],
    'template_recent_projects': ['PROJECT_OT_open'],
    'template_node_operator_asset_root_items': ['GEO_MT_node_operator_catalog_assets'],
}
# Rows of assets have the names of what the user has, and no icon.
ASSETS = 'template_node_operator_asset_menu_items'

# Where the choices of an operator are, if not in an array that only it uses.
CHOICES = {
    'mesh.sort_elements': ('editmesh_tools.cc', 'type_items', 'View Z Axis'),
    'object.make_local': ('object_relations.cc', 'type_items', 'Selected Objects and Data'),
    'mesh.select_similar': ('editmesh_select_similar.cc', 'prop_similar_types', None),
    'armature.select_similar': ('armature_select.cc', 'prop_similar_types', None),
    'mball.select_similar': ('mball_edit.cc', 'prop_similar_types', None),
    'curve.select_similar': ('editcurve_select.cc', 'curve_prop_similar_types', None),
    'grease_pencil.select_similar': ('grease_pencil_select.cc', 'select_similar_mode_items', None),
    'grease_pencil.select_by_stroke_type': ('grease_pencil_select.cc', 'select_by_stroke_type_items', None),
    'object.select_grouped': ('object_select.cc', 'prop_select_grouped_types', None),
    'pose.select_grouped': ('pose_select.cc', 'prop_select_grouped_types', None),
    'object.select_linked': ('object_select.cc', 'prop_select_linked_types', None),
    'object.select_by_type': ('rna_object.cc', 'rna_enum_object_type_items', None),
    'mesh.separate': ('editmesh_tools.cc', 'prop_separate_types', None),
    'mesh.delete': ('editmesh_tools.cc', 'prop_mesh_delete_types', None),
    'mesh.merge': ('editmesh_tools.cc', 'merge_type_items', None),
    'mesh.edge_split': ('editmesh_tools.cc', 'split_type_items', None),
    'object.origin_set': ('object_transform.cc', 'prop_set_center_types', None),
    'object.convert': ('object_add.cc', 'convert_target_items', None),
    'object.parent_set': ('object_relations.cc', 'prop_make_parent_types', None),
    'object.parent_clear': ('object_relations.cc', 'prop_clear_parent_types', None),
    'object.track_set': ('object_relations.cc', 'prop_make_track_types', None),
    'object.track_clear': ('object_relations.cc', 'prop_clear_track_types', None),
    'object.make_links_data': ('object_relations.cc', 'make_links_items', None),
    'object.effector_add': ('object_add.cc', 'field_type_items', None),
    'object.light_add': ('object_add.cc', 'rna_enum_light_type_items', None),
    'object.lightprobe_add': ('object_add.cc', 'lightprobe_type_items', None),
    'object.metaball_add': ('rna_object.cc', 'rna_enum_metaelem_type_items', None),
    'view3d.select_lasso': ('wm_operator_props.cc', 'select_mode_items', None),
    'view3d.view_orbit': ('view3d_navigate_view_orbit.cc', 'prop_view_orbit_items', None),
    'view3d.view_pan': ('view3d_navigate_view_pan.cc', 'prop_view_pan_items', None),
}
# Rows of add-ons that come with Blender.
ADDON_ROWS = {
    'TOPBAR_MT_file_import': ['import_anim.bvh', 'import_curve.svg', 'import_scene.fbx', 'import_scene.gltf'],
    'TOPBAR_MT_file_export': ['export_anim.bvh', 'export_scene.fbx', 'export_scene.gltf'],
}
# These are data of the user.
NAMED_BY_USER = {'object.collection_instance_add', 'object.vertex_group_set_active', 'object.make_links_scene'}
# These open one level deeper.
DEEPER = {'object.light_linking_blockers_link', 'object.light_linking_receivers_link'}


class BuildOptions:
    def __getattr__(self, _name):
        return True


def idname(operator):
    module, name = operator.split('.')
    return f'{module.upper()}_OT_{name}'


def choices(operator):
    """Pairs of a name and an icon."""
    file, array, one = CHOICES[operator]
    text = next(SOURCE.rglob(file)).read_text(encoding='utf-8')
    for body in re.findall(rf'EnumPropertyItem {array}\[\] = \{{(.*?)\n\s*\}};', text, re.S):
        items = re.findall(r'\{\s*[^{},]+,\s*"\w+",\s*(\w+),\s*(?:N_\(|CTX_N_\([^,]*,)?\s*"([^"]*)"', body)
        if one is None or one in {name for _icon, name in items}:
            return [(name.strip(), icon) for icon, name in items]
    raise AssertionError(f'No choices of {operator}')


def operator_labels():
    operators = dropdown_icons.operator_labels()
    for path in (dropdown_icons.REPOSITORY / 'scripts' / 'startup').rglob('*.py'):
        for node in ast.walk(ast.parse(path.read_text(encoding='utf-8'))):
            if isinstance(node, ast.ClassDef):
                values = {item.targets[0].id: dropdown_icons.string(item.value) for item in node.body
                          if isinstance(item, ast.Assign) and isinstance(item.targets[0], ast.Name)}
                if '.' in (values.get('bl_idname') or ''):
                    operators[values['bl_idname']] = values.get('bl_label') or ''
    for path in (SOURCE / 'editors').rglob('*.cc'):
        text = path.read_text(encoding='utf-8', errors='ignore')
        for module, name, label in re.findall(r'append_macro\(\s*"(\w+)_OT_(\w+)",\s*(?:N_\()?"([^"]+)"', text):
            operators[f'{module.lower()}.{name}'] = label
        for module, name, label in re.findall(
                r'\n(?:static )?void (\w+)_OT_(\w+)\(wmOperatorType \*ot\)\n\{\n\s*ot->name = "([^"]+)";\n\s*ot->idname = __func__;', text):
            operators[f'{module.lower()}.{name}'] = label
        for constant, module, name in re.findall(r'char (OP_\w+)\[\] = "(\w+)_OT_(\w+)"', text):
            label = re.search(rf'ot->name = "([^"]+)";(?:(?!ot->name).)*ot->idname = {constant};', text, re.S)
            if label:
                operators[f'{module.lower()}.{name}'] = label[1]
    return operators


# The modes are divided over a few processes, to not take a minute.
PARTS = 5


def child(part):
    import topbar_inventory as inventory
    types = inventory.load('ios')
    # The build for the iPad has these. What a file format is called comes from its add-on.
    sys.modules['bpy'].app.build_options = BuildOptions()
    types.FileHandler = SimpleNamespace(label_with_extensions=lambda name: name)
    for name, operators in ADDON_ROWS.items():
        def draw(self, _context, operators=operators):
            for operator in operators:
                self.layout.operator(operator, text='File format')
        getattr(types, name).append(draw)
    icons = dict(dropdown_icons.table())
    operators = operator_labels()

    def has_icon(name, operator=''):
        name = name.strip().removesuffix('...')
        return any(key in icons for key in (f'{operator}:{name}', operator, name))

    rows, problems = set(), set()
    for case in inventory.MODES[part::PARTS]:
        for condition in inventory.CONDITIONS:
            context = inventory.make_context(case, condition, in_topbar=True)
            for entry in inventory.draw_header(types, context, 'TOPBAR_HT_upper_bar'):
                path = entry.path
                if path[:1] == ('VIEW3D_MT_ios_object',) and case[1] == 'OBJECT':
                    if len(path) > 2:
                        continue
                elif not any(MENUS.fullmatch(name) for name in path[-2:]):
                    continue
                kind, _, rest = entry.name.partition(' ')
                drawn = {**entry.options, **entry.drawn}
                text = drawn.get('text')
                has_own = drawn.get('icon', 'NONE') not in {'NONE', 'BLANK1'} or 'icon_value' in drawn
                row = (path[-1], entry.name, str(text))
                rows.add(row)
                if entry.name == ASSETS:
                    continue
                if entry.name in MADE_IN_CXX:
                    found = has_own or all(name in icons for name in MADE_IN_CXX[entry.name])
                elif kind == 'operator' and ' every ' in rest:
                    operator = rest.split()[0]
                    # Its own row, unless the choices are directly in the menu.
                    found = has_own or text is None or has_icon(str(text))
                    if operator in NAMED_BY_USER:
                        found = found and idname(operator) in icons or operator == 'object.make_links_scene'
                    elif operator not in DEEPER:
                        for name, icon in choices(operator):
                            if icon in {'0', 'ICON_NONE'} and not has_icon(name, idname(operator)):
                                problems.add((*row, name))
                elif kind == 'operator':
                    found = has_own or has_icon(text or operators.get(rest, f'({rest})'), idname(rest))
                elif kind in {'menu', 'popover'}:
                    cls = getattr(types, rest)
                    label = text or next(c.bl_label for c in cls.__mro__ if 'bl_label' in c.__dict__)
                    found = has_own or has_icon(label, rest)
                elif kind == 'prop':
                    # A checkbox, or an entry with choices.
                    found = has_own or rest != 'ui_type' or has_icon(str(text))
                else:
                    found = False
                if not found:
                    problems.add(row)
    print(len(rows))
    for problem in sorted(problems):
        print(*problem, sep=' | ')


class MenuRowIconTests(unittest.TestCase):
    def run_part(self, part):
        result = subprocess.run([sys.executable, '-B', __file__, 'child', str(part)], cwd=Path(__file__).parent,
                                capture_output=True, text=True, timeout=600)
        self.assertEqual(result.returncode, 0, result.stderr[-4000:])
        count, *problems = result.stdout.splitlines()
        # Notice when the menus stop being opened.
        self.assertGreater(int(count), 150)
        return problems

    def test_every_row_of_the_main_menus_has_an_icon(self):
        with ThreadPoolExecutor(PARTS) as pool:
            self.assertEqual(sorted(set().union(*pool.map(self.run_part, range(PARTS)))), [])


if __name__ == '__main__':
    if sys.argv[1:2] == ['child']:
        child(int(sys.argv[2]))
    else:
        unittest.main()
