#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The icons of menu entries on the iPad: which exist, and which would say the wrong thing."""
from pathlib import Path
import ast
import re
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
SOURCE = REPOSITORY / 'source' / 'blender'
EDITORS = SOURCE / 'editors'
SVG = REPOSITORY / 'release' / 'ios' / 'icons_svg'

OPPOSITE = [
    ('Show', 'Hide'), ('Mark', 'Clear'), ('Add', 'Remove'), ('Lock', 'Unlock'), ('More', 'Less'),
    ('Next', 'Previous'), ('Pack', 'Unpack'), ('Up', 'Down'), ('Left', 'Right'), ('In', 'Out'),
    ('Increase', 'Decrease'), ('Select', 'Deselect'), ('Undo', 'Redo'), ('Set', 'Clear'),
    ('Assign', 'Remove'), ('Front', 'Back'), ('Import', 'Export'), ('Make', 'Clear'), ('Enable', 'Disable'),
    ('Expand', 'Collapse'), ('Mute', 'Unmute'), ('First', 'Last'), ('Before', 'After'), ('Insert', 'Delete'),
    ('Save', 'Load'), ('Open', 'Close'), ('Link', 'Unlink'), ('Copy', 'Paste'), ('Lock', 'Free'),
    ('Subdivide', 'Un-Subdivide'), ('Tris', 'Quads'), ('Join', 'Split'), ('Join', 'Separate'), ('Top', 'Bottom'),
    ('Start', 'End'), ('Parent', 'Child'), ('Shade Smooth', 'Shade Flat'), ('Group', 'Ungroup'),
    ('Group', 'Remove from Group'), ('Hide', 'Reveal'), ('Zoom In', 'Zoom Out'), ('Bake', 'Delete Bake'),
    ('Frame Selected', 'Frame All'), ('All', 'None'), ('New', 'Remove'), ('Merge', 'Split'), ('Connect', 'Disconnect'),
]
DELETES = re.compile(r'\b(Delete|Dissolve|Erase|Trash)\b')


def table():
    text = (EDITORS / 'interface' / 'interface_dropdown_icons_ios.hh').read_text(encoding='utf-8')
    return re.findall(r'^    \{"((?:[^"\\]|\\.)*)", ICON_(\w+)\},$', text, re.M)


def enum_names():
    text = (EDITORS / 'include' / 'UI_icons_ios.hh').read_text(encoding='utf-8')
    return re.findall(r'^DEF_ICON(?:_COLOR)?\((IOS_\w+)\)$', text, re.M)


def operator_labels():
    labels = {}
    for path in SOURCE.rglob('*.cc'):
        text = path.read_text(encoding='utf-8', errors='ignore')
        if 'ot->name' not in text:
            continue
        for body in re.split(r'\n(?=\w[^\n;]*\(wmOperatorType \*ot\))', text):
            name = re.search(r'ot->name\s*=\s*(?:CTX_N_\([^,]*,\s*)?(?:N_\()?"([^"]*)"', body)
            idname = re.search(r'ot->idname\s*=\s*"(\w+)_OT_(\w+)"', body)
            if name and idname:
                labels[f'{idname[1].lower()}.{idname[2]}'] = name[1]
    return labels


def string(node):
    return node.value if isinstance(node, ast.Constant) and isinstance(node.value, str) else None


def menus():
    """The names of the entries of every menu that is drawn by Python."""
    trees = [ast.parse(path.read_text(encoding='utf-8'))
             for path in sorted((REPOSITORY / 'scripts' / 'startup').rglob('*.py'))]
    operators, names, classes = operator_labels(), {}, []
    for tree in trees:
        for node in ast.walk(tree):
            if not isinstance(node, ast.ClassDef):
                continue
            values = {item.targets[0].id: string(item.value) for item in node.body
                      if isinstance(item, ast.Assign) and isinstance(item.targets[0], ast.Name)}
            idname = values.get('bl_idname') or node.name
            (operators if '.' in idname else names)[idname] = values.get('bl_label') or ''
            if '_MT_' in node.name and '_pie' not in node.name:
                classes.append(node)
    result = {}
    for node in classes:
        entries = result.setdefault(node.name, set())
        for call in ast.walk(node):
            if not (isinstance(call, ast.Call) and isinstance(call.func, ast.Attribute)):
                continue
            kind = call.func.attr
            keywords = {item.arg: item.value for item in call.keywords}
            if kind not in {'operator', 'menu', 'operator_menu_enum'} or {'icon', 'icon_value'} & keywords.keys():
                continue
            if 'text' in keywords:
                label = string(keywords['text'])
            else:
                label = (names if kind == 'menu' else operators).get(string(call.args[0]) if call.args else None)
            if label:
                entries.add(label.removesuffix('...'))
    return result


def opposite(first, second):
    for a, b in OPPOSITE:
        for a, b in ((a, b), (b, a)):
            if re.search(rf'\b{re.escape(a)}\b', first):
                changed = re.sub(rf'\b{re.escape(a)}\b', b, first)
                if changed == second and first != second:
                    return True
    return False


class DropdownIconTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.table = table()
        cls.icons = dict(cls.table)

    def test_every_icon_exists_once(self):
        names = enum_names()
        files = {path.stem.upper() for path in SVG.glob('ios_*.svg')}
        self.assertEqual(len(names), len(set(names)))
        self.assertEqual(set(names), files)
        self.assertGreater(len(self.table), 500)
        self.assertEqual([name for name, _icon in self.table], sorted(self.icons))
        self.assertEqual({icon for icon in self.icons.values() if icon.startswith('IOS_')} - set(names), set())
        upstream = (EDITORS / 'include' / 'UI_icons.hh').read_text(encoding='utf-8')
        for icon in self.icons.values():
            if not icon.startswith('IOS_'):
                self.assertIn(f'({icon})', upstream)

    def test_other_platforms_have_the_same_icons_as_before(self):
        header = (EDITORS / 'include' / 'UI_icons_ios.hh').read_text(encoding='utf-8')
        self.assertLess(header.index('#if OS_IOS'), header.index('DEF_ICON'))
        self.assertTrue(header.rstrip().endswith('#endif'))
        upstream = (EDITORS / 'include' / 'UI_icons.hh').read_text(encoding='utf-8')
        # After all others, so none of their numbers change.
        self.assertGreater(upstream.index('#include "UI_icons_ios.hh"'), upstream.rindex('\nDEF_ICON'))
        self.assertLess(upstream.index('#include "UI_icons_ios.hh"'), upstream.index('#undef'))

    def test_opposite_actions_have_different_icons(self):
        found = menus()
        self.assertGreater(len(found), 250)
        problems, pairs = [], 0
        for menu, entries in found.items():
            entries = sorted(entries)
            for index, first in enumerate(entries):
                for second in entries[index + 1:]:
                    if opposite(first, second):
                        pairs += 1
                        icon = self.icons.get(first)
                        if icon and icon == self.icons.get(second):
                            problems.append(f'{menu}: {first} / {second}: {icon}')
        self.assertGreater(pairs, 40)
        self.assertEqual(problems, [])

    def test_trash_only_deletes(self):
        for name, icon in self.table:
            if 'TRASH' in icon:
                self.assertRegex(name, DELETES)

    def test_license_of_the_icons_is_included(self):
        text = (REPOSITORY / 'release' / 'license' / 'others' / 'Lucide.txt').read_text(encoding='utf-8')
        self.assertIn('ISC License', text)
        self.assertIn('Lucide', text)


if __name__ == '__main__':
    unittest.main()
