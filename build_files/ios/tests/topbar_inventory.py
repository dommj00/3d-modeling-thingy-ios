# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
Writes down everything that can be reached from the top bar and the 3D view's header.

Used by `test_topbar_inventory.py`, in a process of its own for each platform. `bpy` is a stand-in,
since tests do not have a built Blender. Menus and pop-overs are opened, and what they open, and so on.
"""
import importlib
import json
from types import SimpleNamespace
import sys

import test_layers_panel_ui as stand_in

# Object type, `Object.mode`, `Context.mode`.
MODES = (
    *(((kind, 'OBJECT', 'OBJECT')) for kind in (
        None, 'MESH', 'CURVE', 'SURFACE', 'META', 'FONT', 'CURVES', 'POINTCLOUD', 'VOLUME', 'GREASEPENCIL',
        'ARMATURE', 'LATTICE', 'EMPTY', 'LIGHT', 'LIGHT_PROBE', 'CAMERA', 'SPEAKER')),
    ('MESH', 'EDIT', 'EDIT_MESH'),
    ('CURVE', 'EDIT', 'EDIT_CURVE'),
    ('SURFACE', 'EDIT', 'EDIT_SURFACE'),
    ('META', 'EDIT', 'EDIT_METABALL'),
    ('FONT', 'EDIT', 'EDIT_TEXT'),
    ('ARMATURE', 'EDIT', 'EDIT_ARMATURE'),
    ('LATTICE', 'EDIT', 'EDIT_LATTICE'),
    ('CURVES', 'EDIT', 'EDIT_CURVES'),
    ('POINTCLOUD', 'EDIT', 'EDIT_POINTCLOUD'),
    ('GREASEPENCIL', 'EDIT', 'EDIT_GREASE_PENCIL'),
    ('ARMATURE', 'POSE', 'POSE'),
    ('MESH', 'SCULPT', 'SCULPT'),
    ('MESH', 'VERTEX_PAINT', 'PAINT_VERTEX'),
    ('MESH', 'WEIGHT_PAINT', 'PAINT_WEIGHT'),
    ('MESH', 'TEXTURE_PAINT', 'PAINT_TEXTURE'),
    ('MESH', 'PARTICLE_EDIT', 'PARTICLE'),
    ('CURVES', 'SCULPT_CURVES', 'SCULPT_CURVES'),
    ('GREASEPENCIL', 'PAINT_GREASE_PENCIL', 'PAINT_GREASE_PENCIL'),
    ('GREASEPENCIL', 'SCULPT_GREASE_PENCIL', 'SCULPT_GREASE_PENCIL'),
    ('GREASEPENCIL', 'WEIGHT_GREASE_PENCIL', 'WEIGHT_GREASE_PENCIL'),
    ('GREASEPENCIL', 'VERTEX_GREASE_PENCIL', 'VERTEX_GREASE_PENCIL'),
)

# What entries depend on. Each is changed on its own, on top of everything being off and being on.
CONDITIONS = (
    {},
    {'every': True},
    {'fullscreen': True},
    {'show_statusbar': False},
    {'project': True},
    {'show_developer_ui': True},
    {'use_multiview': True},
    {'is_saved': True},
    {'sequencer': True},
    {'use_paint_mask': True},
    {'use_paint_mask_vertex': True},
    {'use_gpencil_select_mask_point': True},
    {'pose_object': True},
    {'stroke_method': 'CURVE'},
    {'tool': 'builtin_brush.Draw'},
    {'gpencil_stroke_placement_view3d': 'SURFACE'},
    {'snap_elements': {'INCREMENT', 'VOLUME', 'FACE_NEAREST'}},
    {'use_proportional_edit': True, 'use_proportional_edit_objects': True},
    {'show_overlays': False, 'every': True},
    {'show_gizmo': False, 'every': True},
    {'type': 'WIREFRAME'},
    {'type': 'MATERIAL'},
    {'type': 'RENDERED'},
    {'type': 'RENDERED', 'support_pause_render': True},
    {'display_type': 'WIRE', 'every': True},
    {'show_region_tool_header': False},
    {'quadview': True},
)


class Data:
    """A value of the API: known names give what the case says, every other name another `Data`."""

    def __init__(self, known, every, name=''):
        self.__dict__.update(_known=known, _every=every, _name=name)

    def __getattr__(self, name):
        if name.startswith('__'):
            raise AttributeError(name)
        if name in self._known:
            return self._known[name]
        return Data(self._known, self._every, name)

    def __setattr__(self, name, value):
        pass

    def __call__(self, *_args, **_kwargs):
        return Data(self._known, self._every, self._name)

    def __getitem__(self, key):
        return Data(self._known, self._every, str(key))

    def __bool__(self):
        return self._every

    def __iter__(self):
        return iter(())

    def __len__(self):
        return 2 if self._every else 0

    def __contains__(self, _item):
        return self._every

    def __eq__(self, other):
        return isinstance(other, Data) and other._name == self._name

    def __hash__(self):
        return hash(self._name)

    def __str__(self):
        return self._name

    def __format__(self, spec):
        return format(self._name, '' if spec.endswith(('d', 'f')) else spec)

    def __int__(self):
        return int(self._every)

    def __neg__(self):
        return self

    __index__ = __int__

    def __float__(self):
        return float(self._every)

    def __lt__(self, _other):
        return self._every

    __gt__ = __le__ = __ge__ = __lt__

    def __add__(self, _other):
        return self

    __radd__ = __sub__ = __rsub__ = __mul__ = __rmul__ = __truediv__ = __and__ = __or__ = __add__

    def __enter__(self):
        return self

    def __exit__(self, *_args):
        return False


class _Properties:
    def __init__(self, options):
        object.__setattr__(self, '_options', options)

    def __setattr__(self, name, value):
        self._options[name] = str(value)

    def __getattr__(self, name):
        if name.startswith('__'):
            raise AttributeError(name)
        return _Items(self._options, name)


class _Items:
    """An operator's property with several values, set one by one."""

    def __init__(self, options, name):
        self.options, self.name = options, name

    def __setitem__(self, index, value):
        self.options[f'{self.name}[{index}]'] = str(value)


class Entry(SimpleNamespace):
    """`name`, `options`, `path` of what was opened to get here, `layout`, `drawn` (how it looks)."""

    def key(self):
        return json.dumps([self.name, self.options, self.layout.usable()], sort_keys=True)


class Layout:
    # Nothing to do or see by itself.
    SILENT = {'separator', 'separator_spacer', 'label', 'context_string_set'}

    def __init__(self, types, context, entries, path=(), parent=None, opened=()):
        self.__dict__.update(types=types, context=context, entries=entries, path=path, parent=parent,
                             opened=opened, enabled=True, pointers={}, operator_context=None, property_split_factor=0.4)
        if parent:
            self.operator_context = parent.operator_context
            self.pointers = dict(parent.pointers)

    def usable(self):
        return bool(self.enabled) and (self.parent is None or self.parent.usable())

    def _add(self, name, drawn=None, **options):
        entry = Entry(name=name, options=options, path=self.path, layout=self, drawn=drawn or {},
                      operator_context=self.operator_context)
        self.entries.append(entry)
        return _Properties(options)

    def _sub(self, *_args, **_kwargs):
        return Layout(self.types, self.context, self.entries, self.path, self, self.opened)

    row = column = split = box = grid_flow = column_flow = menu_pie = _sub

    def panel(self, *_args, **_kwargs):
        return self._sub(), self._sub()

    panel_prop = panel

    def context_pointer_set(self, name, data):
        self.pointers[name] = data

    def operator(self, idname, **kwargs):
        return self._add('operator ' + idname, kwargs)

    def operator_enum(self, idname, property, **kwargs):
        return self._add(f'operator {idname} every {property}', kwargs)

    operator_menu_enum = operator_enum

    def prop(self, _data, name, **kwargs):
        self._add('prop ' + name, kwargs)

    prop_menu_enum = prop_tabs_enum = prop

    def prop_enum(self, _data, name, value, **kwargs):
        self._add('prop ' + name, kwargs, value=str(value))

    def prop_search(self, _data, name, *_args, **kwargs):
        self._add('prop ' + name, kwargs)

    def prop_with_popover(self, data, name, *, panel, **kwargs):
        self.prop(data, name, **kwargs)
        self.popover(panel, _drawn=kwargs)

    def prop_with_menu(self, data, name, *, menu, **kwargs):
        self.prop(data, name, **kwargs)
        self.menu(menu)

    def _open(self, name, step):
        cls = getattr(self.types, name)
        if name in self.opened or 'draw' not in cls.__dict__ and not any('draw' in c.__dict__ for c in cls.__mro__):
            return
        context = self.context
        if 'ios_target_area' in self.pointers and context.area.type == 'TOPBAR':
            context = context.view_context
        poll = getattr(cls, 'poll', None) if any('poll' in c.__dict__ for c in cls.__mro__) else None
        if poll is not None and not poll(context):
            return
        layout = Layout(self.types, context, self.entries, self.path + step, self, self.opened + (name,))
        layout.operator_context = None

        class Instance:
            def __getattr__(self, attribute):
                value = next((c.__dict__[attribute] for c in cls.__mro__ if attribute in c.__dict__), None)
                if value is None:
                    raise AttributeError(attribute)
                return value.__get__(self, cls) if hasattr(value, '__get__') else value
        instance = Instance()
        instance.layout = layout
        instance.is_popover = True
        funcs = cls.__dict__.get('draw_funcs', [cls])
        for func in funcs:
            if func is not cls:
                func(instance, context)
                continue
            for method in ('draw_header', 'draw_header_preset', 'draw'):
                if any(method in c.__dict__ for c in cls.__mro__):
                    getattr(instance, method)(context)
        for child in list(vars(self.types).values()):
            if isinstance(child, type) and child.__dict__.get('bl_parent_id') == name:
                layout._open(child.__name__, ())

    def menu(self, name, text="", icon='NONE', **kwargs):
        # Not `Entry.options`: the same menu may have another name on the iPad.
        self._add('menu ' + name, {'text': text, 'icon': icon, **kwargs})
        self._open(name, (name,))

    def menu_contents(self, name):
        if name == 'TOPBAR_MT_ios_workspaces':
            # Made in C++.
            self._add('operator workspace.ios_activate')
        self._open(name, ())

    def popover(self, panel, _drawn=None, **kwargs):
        self._add('popover ' + panel, _drawn or kwargs)
        self._open(panel, (panel,))

    def popover_group(self, *, context, category, **kwargs):
        self._add(f'popover group {context} {category}')

    def template_header(self):
        self._add('change_editor')

    def __getattr__(self, name):
        if name in self.SILENT:
            return lambda *_args, **_kwargs: None
        if name.startswith('template_'):
            def template(*args, **kwargs):
                texts = [arg for arg in args if isinstance(arg, str)]
                self._add(' '.join([name, *texts]), kwargs)
                return self._every_template()
            return template
        raise AttributeError(name)

    def _every_template(self):
        return self.context.every

    def __setattr__(self, name, value):
        self.__dict__[name] = value


def make_context(case, condition, *, areas=1, target=0, bar=True, in_topbar=False):
    kind, object_mode, mode = case
    condition = dict(condition)
    every = condition.pop('every', False)
    known = {
        'type': 'SOLID', 'light': 'STUDIO', 'color_type': 'MATERIAL', 'show_overlays': True, 'show_gizmo': True,
        'use_paint_mask': False, 'use_paint_mask_vertex': False, 'snap_elements': {'INCREMENT'},
        'proportional_edit_falloff': 'SMOOTH', 'gpencil_stroke_placement_view3d': 'ORIGIN',
        'transform_pivot_point': 'MEDIAN_POINT', 'stroke_method': 'SPACE', 'support_pause_render': False,
        'show_region_tool_header': True, 'engine': 'BLENDER_EEVEE', 'use_filter_by_owner': False,
        'has_support_canvas': False, 'name': 'Name', 'path': '', 'app_template': '', 'identifier': 'NAME',
        'icon': 'NONE', 'icon_from_show_object_viewport': 1, 'icon_value': 1, 'mode': object_mode,
        'rna_type': None, 'mesh_select_mode': (True, False, False),
    }
    fullscreen = condition.pop('fullscreen', False)
    show_statusbar = condition.pop('show_statusbar', True)
    pose_object = condition.pop('pose_object', False)
    sequencer = condition.pop('sequencer', False)
    tool = condition.pop('tool', 'builtin.select')
    project = condition.pop('project', False)
    quadview = condition.pop('quadview', False)
    display = condition.pop('type', 'SOLID')
    known.update(condition)

    def data(name='', **more):
        return Data({**known, **more}, every, name)

    obj = None if kind is None else data('object', type=kind, mode=object_mode, data=data('data', type=kind))
    shading = data('shading', type=display)
    view = data('view', type='VIEW_3D', shading=shading,
                region_quadviews=[1, 2, 3, 4] if quadview else [])

    screen = stand_in._screen(0)
    all_areas = [SimpleNamespace(
        x=index, y=0, width=500 + index, height=500, type='VIEW_3D', ui_type='VIEW_3D', show_menus=True,
        spaces=SimpleNamespace(active=view), tag_redraw=lambda: None,
        regions=[SimpleNamespace(type='HEADER', height=1 if bar else 64, width=500, alignment='TOP'),
                 SimpleNamespace(type='WINDOW', height=400, width=500, alignment='NONE')],
    ) for index in range(areas)]
    type(screen).areas = all_areas
    type(screen).show_fullscreen = fullscreen
    type(screen).show_statusbar = show_statusbar
    scene = data('scene')
    if sequencer:
        sequencer_scene = data('sequencer', use_sequencer=True, render=data('render', use_sequencer=True))
    else:
        sequencer_scene = None
    sys.modules['bpy'].data = data('blend', project=project, workspaces=[1, 2, 3], use_autopack=False)

    known_context = {
        'active_object': obj, 'object': obj, 'mode': mode,
        'edit_object': obj if object_mode == 'EDIT' else None,
        'pose_object': obj if (object_mode == 'POSE' or pose_object) else None,
        'space_data': view, 'screen': screen, 'scene': scene, 'sequencer_scene': sequencer_scene,
        'strips': [1] if sequencer else [], 'selected_objects': [obj] if obj else [],
        'window': data('window', scene=scene, parent=None), 'every': every,
        'area': all_areas[target] if all_areas else None,
        'region': SimpleNamespace(type='HEADER', alignment='TOP', width=1640, height=120),
        'workspace': data('workspace', tools=SimpleNamespace(
            from_space_view3d_mode=lambda *_args, **_kwargs: data('tool', idname=tool))),
        'engine': 'BLENDER_EEVEE',
    }
    in_view = Data({**known, **known_context}, every, 'context')
    if not in_topbar:
        return in_view
    # Menus of the bar that belong to the 3D view are opened in it, see `Layout._open`.
    known_context.update(
        view_context=in_view, space_data=data('topbar', type='TOPBAR'),
        area=SimpleNamespace(type='TOPBAR', x=0, y=2000, width=1640, height=120, show_menus=True),
        # Set by `ED_icon_bar_region_layout_ios`.
        ios_icon_first=1000, ios_target_area=all_areas[target] if all_areas else None)
    return Data({**known, **known_context}, every, 'context')


def draw_header(types, context, name, alignment='TOP'):
    """Draw a header like Blender does, with what other files added to it."""
    entries = []
    layout = Layout(types, context, entries)
    region = context.region
    region.alignment = alignment
    cls = getattr(types, name)
    for func in cls.__dict__.get('draw_funcs', [cls]):
        instance = object.__new__(type('Instance', (cls,), {}))
        instance.layout = layout
        if func is cls:
            instance.draw(context)
        else:
            func(instance, context)
    return entries


def load(platform):
    """Import and register `bl_ui`, then fill in what the headers need from the running program."""
    sys.path.insert(0, str(stand_in.REPOSITORY / 'scripts/modules'))
    sys.meta_path.insert(0, stand_in._StubFinder())
    translations = importlib.import_module('bpy.app.translations')
    for name in ('pgettext_iface', 'pgettext_tip', 'pgettext_rpt', 'pgettext_data'):
        setattr(translations, name, lambda text, _context=None: text)
    _bl_ui, types = stand_in.load_bl_ui(platform)
    sys.modules['bpy'].path = SimpleNamespace(display_name=lambda name, **_kwargs: str(name))
    sys.modules['bpy'].utils.app_template_paths = lambda **_kwargs: []

    # The settings of the active tool are the same on every platform, and read the icons from files.
    from bl_ui.space_toolsystem_common import ToolSelectPanelHelper

    def draw_active_tool_header(context, layout, **_kwargs):
        layout._add('settings of the active tool')
        return context.workspace.tools.from_space_view3d_mode('')
    ToolSelectPanelHelper.draw_active_tool_header = staticmethod(draw_active_tool_header)
    ToolSelectPanelHelper.tool_active_from_context = staticmethod(
        lambda context: context.workspace.tools.from_space_view3d_mode(''))

    def draw_collapsible(cls, context, layout):
        layout.row(align=True).menu_contents(cls.__name__)
    types.Menu.draw_collapsible = classmethod(draw_collapsible)
    for value in list(vars(types).values()):
        if isinstance(value, type) and value.__name__.endswith('_editor_menus'):
            value.draw_collapsible = classmethod(draw_collapsible)

    class Items(dict):
        def __iter__(self):
            return iter(self.values())

        def __missing__(self, key):
            return SimpleNamespace(identifier=key, name=key.title(), icon='NONE', value=0, description='')

    items = Items()
    for _kind, object_mode, _mode in MODES:
        items[object_mode] = items[object_mode]

    class Properties(dict):
        def __missing__(self, key):
            return SimpleNamespace(enum_items=items, translation_context='', name=key, icon='NONE')
    for name in ('Object', 'ToolSettings'):
        getattr(types, name).bl_rna = SimpleNamespace(properties=Properties())
    return types
