#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
Every option and command of the Outliner's header and menus is also on the iPad.

Both versions are loaded through `bl_ui/__init__.py` and drawn for every display mode with a layout
that writes down what is in it. `bpy` is a stand-in, since tests do not have a built Blender.
"""
import json
from pathlib import Path
import subprocess
import sys
from types import SimpleNamespace
import unittest

import test_layers_panel_ui as stand_in

MODES = ('VIEW_LAYER', 'SCENES', 'SEQUENCE', 'LIBRARIES', 'DATA_API', 'LIBRARY_OVERRIDES', 'ORPHAN_DATA')
SCALE = 2.475
SINGLE_ROW, MULTI_ROW = 64, 158


class _Data(SimpleNamespace):
    """Some of every kind of data, or none."""
    filled = True

    def __getattr__(self, name):
        return [1] if self.filled else []


class _Properties:
    """Remembers what is set on an operator, such as `layout.operator(...).hierarchy = True`."""

    def __init__(self, entry):
        object.__setattr__(self, 'entry', entry)

    def __setattr__(self, name, value):
        self.entry[1][name] = value


class Layout:
    def __init__(self, types, context, entries=None, path=()):
        self.types, self.context, self.path = types, context, path
        self.entries = [] if entries is None else entries

    def _add(self, name, **options):
        entry = [name, options, self.path]
        self.entries.append(entry)
        return _Properties(entry)

    def _sub(self, *_args, **_kwargs):
        return Layout(self.types, self.context, self.entries, self.path)

    row = column = split = box = grid_flow = _sub

    def separator(self, **_kwargs):
        pass

    separator_spacer = separator

    def label(self, text="", icon='NONE'):
        if text:
            self._add('label', text=text)

    def template_header(self):
        self._add('change_editor')

    def operator(self, idname, **_kwargs):
        return self._add('operator ' + idname)

    def operator_enum(self, idname, prop, **_kwargs):
        self._add(f'operator {idname} every {prop}')

    def operator_menu_enum(self, idname, prop, **_kwargs):
        return self._add(f'operator {idname} every {prop}')

    def prop(self, _data, name, **_kwargs):
        self._add('prop ' + name)

    def prop_enum(self, _data, name, value, **_kwargs):
        self._add('prop ' + name, value=value)

    def prop_search(self, _data, name, *_args, **_kwargs):
        self._add('prop ' + name)

    def prop_menu_enum(self, data, name, text=""):
        assert (data, name, text) == (self.context.area, 'ui_type', "Change Editor")
        self._add('change_editor')

    def _open(self, name, step):
        cls = getattr(self.types, name)
        if not visible(cls, self.context):
            return
        layout = Layout(self.types, self.context, self.entries, self.path + step)
        for method in ('draw_header', 'draw'):
            if method in cls.__dict__:
                cls.__dict__[method](SimpleNamespace(
                    layout=layout, draw_without_context_menu=getattr(cls, 'draw_without_context_menu', None),
                ), self.context)
        for child in vars(self.types).values():
            if isinstance(child, type) and child.__dict__.get('bl_parent_id') == name:
                layout._open(child.__name__, (child.__dict__['bl_label'],))

    def menu(self, name, text="", icon='NONE'):
        if name == 'INFO_MT_area':
            self._add('menu ' + name)
        else:
            self._open(name, (text or getattr(self.types, name).__dict__.get('bl_label') or name,))

    def menu_contents(self, name):
        self._open(name, ())

    def popover(self, panel, text="", icon='NONE'):
        self._open(panel, (text or getattr(self.types, panel).bl_label,))


def visible(cls, context):
    poll = cls.__dict__.get('poll')
    return poll is None or bool(poll.__get__(None, cls)(context))


class _Space(SimpleNamespace):
    def __getattr__(self, name):
        if name.startswith('__'):
            raise AttributeError(name)
        return True


def make_context(mode, *, view='PROPERTIES', height=MULTI_ROW, panel=True, selected=True, keying_set=True):
    items = {name: SimpleNamespace(identifier=name, name=name.title()) for name in MODES}

    class Items(dict):
        def __iter__(self):
            return iter(self.values())
    space = _Space(display_mode=mode, lib_override_view_mode=view, filter_state='ALL', bl_rna=SimpleNamespace(
        properties={'display_mode': SimpleNamespace(enum_items=Items(items))}))
    screen = stand_in._screen(1 if panel else 0)
    return SimpleNamespace(
        space_data=space, screen=screen, area=screen.areas[0], engine='CYCLES',
        region=SimpleNamespace(height=height, alignment='TOP'),
        preferences=SimpleNamespace(system=SimpleNamespace(ui_scale=SCALE)),
        scene=SimpleNamespace(keying_sets=SimpleNamespace(active=keying_set)),
        selected_ids=[1] if selected else [], id=SimpleNamespace(library=True) if selected else None)


def draw(types, context, *headers):
    layout = Layout(types, context)
    for name in headers:
        cls = getattr(types, name)
        # Also what was added by other files, such as the button that hides the panel.
        for func in cls.__dict__.get('draw_funcs', [cls]):
            (cls.__dict__['draw'] if func is cls else func)(SimpleNamespace(layout=layout), context)
    return layout.entries


def names(entries):
    """What can be done, wherever it is and whatever it is called."""
    found = set()
    for name, options, _path in entries:
        if name == 'label':
            continue
        if name == 'prop display_mode':
            options = {}
        found.add(json.dumps([name, options], sort_keys=True))
    return found


def cases():
    for mode in MODES:
        for view in (('PROPERTIES', 'HIERARCHIES') if mode == 'LIBRARY_OVERRIDES' else ('PROPERTIES',)):
            for selected in (True, False):
                for keying_set in ((True, False) if mode == 'DATA_API' else (True,)):
                    yield {'mode': mode, 'view': view, 'selected': selected, 'keying_set': keying_set}


ITEM_MENUS = ('OUTLINER_MT_object', 'OUTLINER_MT_collection', 'OUTLINER_MT_collection_new',
              'OUTLINER_MT_context_menu')


def load(platform):
    _bl_ui, types = stand_in.load_bl_ui(platform)
    sys.modules['bpy'].data = _Data()
    types.Menu.draw_collapsible = classmethod(
        lambda cls, context, layout: cls.__dict__['draw'](SimpleNamespace(layout=layout), context))
    for cls in [value for value in vars(types).values() if isinstance(value, type)]:
        if cls.__name__.startswith('OUTLINER_') and 'draw_collapsible' not in cls.__dict__:
            cls.draw_collapsible = classmethod(types.Menu.__dict__['draw_collapsible'].__func__)
    return types


def item_menu(types, name, context):
    layout = Layout(types, context)
    layout._open(name, ())
    return layout.entries


def child_desktop():
    types = load('darwin')
    assert 'OUTLINER_MT_ios_more' not in vars(types)
    result = []
    for case in cases():
        context = make_context(**case, panel=False)
        header = draw(types, context, 'OUTLINER_HT_header')
        # The menu of the empty space below the list.
        header += item_menu(types, 'OUTLINER_MT_context_menu', context)
        result.append({
            'header': sorted(names(header)),
            'items': {name: sorted(names(item_menu(types, name, context))) for name in ITEM_MENUS},
        })
    print(json.dumps(result))


def child_ios():
    desktop = json.loads(sys.stdin.read())
    types = load('ios')
    module = sys.modules['bl_ui.space_outliner_ios']
    hide = json.dumps(['operator screen.ios_layers_panel', {}])
    rename = json.dumps(['operator outliner.item_rename', {'use_active': True}])
    all_cases = list(cases())
    assert len(all_cases) == len(desktop) == 18

    for case, before in zip(all_cases, desktop):
        for panel in (True, False):
            extra = {hide} if panel else set()
            space = make_context(**case).space_data
            headers = ['OUTLINER_HT_header']
            if module._has_search(space):
                headers.append('OUTLINER_HT_ios_search')
            if module._has_mode_controls(space):
                headers.append('OUTLINER_HT_ios_mode_controls')
            multi = draw(types, make_context(**case, panel=panel), *headers)
            single = draw(types, make_context(**case, panel=panel, height=SINGLE_ROW), 'OUTLINER_HT_header')
            assert names(multi) == set(before['header']) | extra, (case, names(multi) ^ set(before['header']))
            # Everything is in the single row too, once.
            assert names(single) == names(multi), case
            assert sorted(map(str, single)) == sorted(map(str, multi)), case
            # The editor menu moves into "More", for the panel only.
            path, = (entry[2] for entry in multi if entry[0] == 'change_editor')
            assert path == (('More',) if panel else ())
            # The button that hides the panel stays last.
            assert not panel or single[-1][0] == 'operator screen.ios_layers_panel'

        for name in ITEM_MENUS:
            entries = item_menu(types, name, make_context(**case))
            renamed = {rename} if name in {'OUTLINER_MT_object', 'OUTLINER_MT_collection'} else set()
            assert names(entries) == set(before['items'][name]) | renamed, (case, name)
            assert not renamed or entries[0][0] == 'operator outliner.item_rename'

    title = {mode: next(entry[2][0] for entry in draw(types, make_context(mode), 'OUTLINER_HT_header')
                        if entry[0] == 'prop display_mode') for mode in MODES}
    assert title['VIEW_LAYER'] == "Layers" and title['SCENES'] == "Scenes"
    assert set(module._MODE_DESCRIPTIONS) == set(MODES)

    headings = [entry[1]['text'] for entry in draw(types, make_context('VIEW_LAYER'), 'OUTLINER_HT_header')
                if entry[0] == 'label' and entry[2] == ('Filter and Columns',)]
    assert headings == ["Buttons Beside Each Item", "Order", "Show in the List", "Only Objects That Are",
                        "Search", "Following Your Selection", "Extra Columns"], headings

    # Kinds of objects that the file doesn't have are left out, as on the desktop.
    sys.modules['bpy'].data.filled = False
    props = {entry[0] for entry in draw(types, make_context('VIEW_LAYER'), 'OUTLINER_HT_header')}
    assert 'prop use_filter_object_mesh' not in props and 'prop use_filter_object_others' not in props
    assert 'prop use_filter_object_empty' in props


def run_child(name, text=''):
    return subprocess.run([sys.executable, '-B', __file__, name], input=text,
                          capture_output=True, text=True, timeout=120)


class OutlinerUITests(unittest.TestCase):
    def test_every_option_and_command_is_on_the_ipad(self):
        desktop = run_child('child_desktop')
        self.assertEqual(desktop.returncode, 0, desktop.stdout + desktop.stderr)
        ios = run_child('child_ios', desktop.stdout)
        self.assertEqual(ios.returncode, 0, ios.stdout + ios.stderr)

    def test_mode_controls_match_the_header_rows(self):
        repository = Path(__file__).resolve().parents[3]
        text = (repository / 'source/blender/editors/space_outliner/outliner_header_ios.cc').read_text()
        body = text.split('static bool has_mode_controls(')[1].split('\n}')[0]
        names_cc = {'SO_SEQUENCE': 'SEQUENCE', 'SO_LIBRARIES': 'LIBRARIES', 'SO_DATA_API': 'DATA_API',
                    'SO_ID_ORPHANS': 'ORPHAN_DATA', 'SO_OVERRIDES_LIBRARY': 'LIBRARY_OVERRIDES'}
        for name in names_cc:
            self.assertIn(name, body)
        self.assertNotIn('SO_VIEW_LAYER', body)
        self.assertNotIn('SO_SCENES', body)
        script = (repository / 'scripts/startup/bl_ui/space_outliner_ios.py').read_text()
        body = script.split('def _has_mode_controls(')[1].split('\n\n')[0]
        for name in names_cc.values():
            self.assertIn(f"'{name}'", body)


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1].startswith('child_'):
        globals()[sys.argv[1]]()
    else:
        unittest.main()
