#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The iPad's toolbar: its size, names, and Duplicate, Mirror and Delete in every mode."""
import json
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile
import unittest

import topbar_inventory as inventory
from test_layers_panel_ui import load_bl_ui
from test_menu_events_ios_runtime import BLENDER, GUARDED, REPOSITORY, cut

VIEW3D = BLENDER / 'editors/space_view3d'
INTERFACE = BLENDER / 'editors/interface'
CASES = [case for case in inventory.MODES if case[1] != 'OBJECT' or case[0] == 'MESH']
MODES = {
    'OBJECT': ('duplicate', 'mirror', 'delete'),
    **{f'EDIT_{name}': ('duplicate', 'mirror', 'delete') for name in (
        'MESH', 'CURVE', 'SURFACE', 'ARMATURE', 'GREASE_PENCIL', 'METABALL', 'CURVES')},
    'EDIT_POINTCLOUD': ('duplicate', 'delete'),
    'EDIT_LATTICE': ('mirror',),
    'EDIT_TEXT': ('delete',),
    'PARTICLE': ('delete',),
}
LISTS = {'EDIT_MESH', 'EDIT_CURVE', 'EDIT_SURFACE', 'EDIT_ARMATURE', 'EDIT_GREASE_PENCIL', 'EDIT_TEXT'}


class Bar:
    """Keeps the buttons of a toolbar."""

    def __init__(self, found=None):
        self.__dict__.update(found=[] if found is None else found)

    def __setattr__(self, name, value):
        self.__dict__[name] = value

    def column(self, **_kwargs):
        self.found.append(None)
        return Bar(self.found)

    def _button(self, idname, **kwargs):
        properties = inventory.SimpleNamespace(name='')
        self.found.append((idname, kwargs, properties))
        return properties

    operator = operator_menu_hold = _button


def child(target):
    load_bl_ui(target)
    from bl_ui import space_toolsystem_ios as ios, space_toolsystem_toolbar as toolbar
    result = {}
    for case in CASES:
        mode = case[2]
        context = inventory.make_context(case, {})
        cls = toolbar.VIEW3D_PT_tools_active
        items = [item for item in cls.tools_from_context(context, mode)]
        bar = Bar()
        generator = cls._layout_generator_single_column(bar, 2.0)
        generator.send(None)
        view = inventory.SimpleNamespace(space_data=inventory.SimpleNamespace(type='VIEW_3D'), mode=mode)
        ios.draw_actions(generator, view, True)
        actions = [button and (button[0], button[1]) for button in bar.found[1:]]
        other = Bar()
        generator = cls._layout_generator_single_column(other, 2.0)
        generator.send(None)
        view.space_data.type = 'IMAGE_EDITOR'
        ios.draw_actions(generator, view, True)
        names = [ios.tool_label(sub) for item in items if item is not None
                 for sub in (item if type(item) is tuple else (item,)) if sub is not None]
        result[mode] = {'tools': sum(item is not None for item in items), 'names': names, 'actions': actions,
                        'other_editor': len(other.found) - 1}
    if target == 'ios':
        rows = Bar()
        ios.classes[0].draw(inventory.SimpleNamespace(layout=rows), None)
        result['axes'] = [[idname, kwargs, properties.axis] for idname, kwargs, properties in rows.found]
    print(json.dumps(result))


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class ToolbarTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-toolbar-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        header = (INTERFACE / 'interface_tool_ios.hh').read_text(encoding='utf-8')
        (root / 'tool_rules.inc').write_text(
            'namespace blender::ui {\n' + cut(header, 'namespace tool_ios {', '}  // namespace tool_ios\n') + '}\n',
            encoding='utf-8')
        cls.executable = root / 'toolbar'
        compiler = subprocess.Popen(
            ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', '-w', '-funsigned-char', f'-I{root}', f'-I{GUARDED}',
             *(f'-I{BLENDER / folder}' for folder in ('editors/include', 'editors/space_view3d', 'makesdna', 'blenlib')),
             str(Path(__file__).with_name('toolbar_ios_runtime.cc')), '-framework', 'CoreText',
             '-framework', 'CoreFoundation', '-Wl,-undefined,dynamic_lookup', '-o', str(cls.executable)], stderr=subprocess.PIPE, text=True)
        children = {name: subprocess.Popen([sys.executable, '-B', __file__, name], stdout=subprocess.PIPE,
                                           stderr=subprocess.PIPE, text=True) for name in ('ios', 'darwin')}
        cls.bars = {}
        for name, process in children.items():
            out, error = process.communicate(timeout=120)
            if process.returncode:
                raise RuntimeError(error)
            cls.bars[name] = json.loads(out)
        cls.axes = cls.bars['ios'].pop('axes')
        error = compiler.communicate(timeout=300)[1]
        if compiler.returncode:
            raise RuntimeError(error)

    def run_program(self, *args, text=''):
        result = subprocess.run([str(self.executable), *map(str, args)], input=text, capture_output=True, text=True,
                                timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout[-1000:] + result.stderr)
        return result.stdout.splitlines()

    def test_rules(self):
        self.run_program('rules')

    def test_length_in_every_mode(self):
        # The 3D view of an 11 inch iPad: without the bar above and the header, and with a timeline below.
        sizes = [(820, 1180), (1180, 820)]
        args, expected = [], []
        for mode, bar in self.bars['ios'].items():
            count = bar['tools'] + sum(button is not None for button in bar['actions'])
            for width, height in sizes:
                for less in (110, 260):
                    args += [count, width, height - less]
                    fits = count * 63 - 3 + 8 <= height - less - 16
                    expected.append('fits' if fits else 'scrolls')
        self.assertEqual(self.run_program('bar', *args), expected)
        self.assertIn('fits', expected)
        self.assertIn('scrolls', expected)

    def test_names_are_never_cut_off(self):
        names = sorted({name for bar in self.bars['ios'].values() for name in bar['names']} |
                       {'Duplicate', 'Mirror', 'Delete'})
        self.assertGreater(len(names), 50)
        lines = self.run_program('names', REPOSITORY / 'release/datafiles/fonts/Inter.woff2', text='\n'.join(names) + '\n')
        found = dict(zip(names, (line.split(' ', 1) for line in lines)))
        self.assertEqual(len(found), len(lines))
        for name, (scale, text) in found.items():
            self.assertEqual(re.sub(r'[-| \u00ad]', '', text), re.sub(r'[- \u00ad]', '', name))
            # Still possible to read.
            self.assertGreaterEqual(float(scale), 0.75, name)
        for name in ('Duplicate', 'Mirror', 'Delete', 'Select', 'Cursor', 'Move', 'Annotate', 'Measure'):
            self.assertEqual(found[name], ['1.00', name])
        self.assertEqual(found['Break\u00addowner'][1], 'Break-|downer')

    def test_waiting_for_the_drag(self):
        self.run_program('waiting')

    def test_buttons_of_every_mode(self):
        for mode, bar in self.bars['ios'].items():
            with self.subTest(mode=mode):
                expected = ['view3d.ios_tool_' + name for name in MODES.get(mode, ())]
                actions = bar['actions']
                self.assertEqual([button[0] for button in actions if button], expected)
                if expected:
                    self.assertIsNone(actions[0], 'their own group')
                for button in filter(None, actions):
                    self.assertNotIn('depress', button[1])
                self.assertEqual(bar['other_editor'], 0)
        self.assertEqual(set(MODES) - set(self.bars['ios']), set())

    def test_computers_have_the_same_toolbar_as_before(self):
        for mode, bar in self.bars['darwin'].items():
            self.assertEqual(bar['actions'], [], mode)

    def test_mirror_has_three_axes(self):
        self.assertEqual([(idname, axis, kwargs['icon']) for idname, kwargs, axis in self.axes],
                         [('view3d.ios_tool_mirror_axis', axis, 'IOS_AXIS_' + axis) for axis in 'XYZ'])

    def test_what_the_buttons_call(self):
        source = (VIEW3D / 'view3d_tool_actions_ios.cc').read_text(encoding='utf-8')
        table = cut(source, 'static const ModeActions MODE_ACTIONS[]', '\n};\n')
        rows = re.findall(r'\{CTX_MODE_(\w+),\s*(\S+),\s*(\S+),\s*(\S+)\}', table)
        self.assertEqual({row[0] for row in rows}, set(MODES))
        editors = '\n'.join(path.read_text(encoding='utf-8') for path in (BLENDER / 'editors').rglob('*.cc')
                            if not path.name.endswith('_ios.cc'))
        view = (REPOSITORY / 'scripts/startup/bl_ui/space_view3d.py').read_text(encoding='utf-8')
        for mode, duplicate, delete, menu in rows:
            with self.subTest(mode=mode):
                self.assertEqual(duplicate != 'nullptr', 'duplicate' in MODES[mode])
                self.assertEqual(delete != 'nullptr' or menu != 'nullptr', 'delete' in MODES[mode])
                self.assertEqual(menu != 'nullptr', mode in LISTS)
                for name in (duplicate, delete):
                    if name != 'nullptr':
                        name = name.strip('"')
                        definition = re.search(rf'void {name}\(wmOperatorType \*ot\)\n\{{(.*?)\n\}}', editors, re.S)
                        self.assertTrue(definition, name)
                        # One step for undo, from the operator itself. Only this one has none.
                        self.assertEqual('OPTYPE_UNDO' in definition[1], name != 'MESH_OT_duplicate', name)
                if menu != 'nullptr':
                    self.assertIn(f'class {menu.strip(chr(34))}(Menu)', view)
        # No second step for undo, except for the copy of a mesh. None of them sets a tool.
        self.assertNotRegex(source, r'ot->flag = [^;]*OPTYPE_UNDO')
        self.assertIn('->flag & OPTYPE_UNDO)) {', cut(source, 'static wmOperatorStatus duplicate_exec('))
        self.assertNotIn('tool_set', source)


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1] in ('ios', 'darwin'):
        child(sys.argv[1])
    else:
        unittest.main()
