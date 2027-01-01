#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""
The buttons of the iPad layers panel, loaded the way the app loads them: through `bl_ui/__init__.py`.

`bpy` is a stand-in, since tests do not have a built Blender.
"""
import importlib
import importlib.abc
import importlib.machinery
from pathlib import Path
import subprocess
import sys
from types import ModuleType, SimpleNamespace
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
STARTUP = REPOSITORY / 'scripts/startup'


class _Meta(type):
    def __getattr__(cls, name):
        if name.startswith('__'):
            raise AttributeError(name)
        if name == 'is_registered':
            return True
        return _Any()


class _Header(metaclass=_Meta):
    """Base of every UI class: keeps its extra draw functions like Blender does."""

    @classmethod
    def _funcs(cls):
        return cls.__dict__.get('draw_funcs') or (setattr(cls, 'draw_funcs', [cls]) or cls.draw_funcs)

    @classmethod
    def append(cls, func):
        cls._funcs().append(func)

    @classmethod
    def prepend(cls, func):
        cls._funcs().insert(0, func)

    @classmethod
    def remove(cls, func):
        cls._funcs().remove(func)


class _Any:
    """Accepts any use, for the parts of the API that do not matter here."""

    def __getattr__(self, name):
        if name.startswith('__'):
            raise AttributeError(name)
        return _Any()

    def __call__(self, *args, **kwargs):
        # Used as a decorator.
        if len(args) == 1 and callable(args[0]) and not kwargs:
            return args[0]
        return _Any()

    def __iter__(self):
        return iter(())

    def __bool__(self):
        return False

    def __or__(self, other):
        return self

    __ror__ = __sub__ = __add__ = __radd__ = __or__

    def __getitem__(self, key):
        return _Any()

    def __contains__(self, item):
        return False


class _Types(ModuleType):
    __path__ = []

    def __getattr__(self, name):
        if name.startswith('__'):
            raise AttributeError(name)
        value = _Meta(name, (_Header,), {})
        setattr(self, name, value)
        return value


class _Stub(ModuleType):
    __path__ = []

    def __getattr__(self, name):
        if name.startswith('__'):
            raise AttributeError(name)
        if name.endswith('_utils'):
            return importlib.import_module(f'{self.__name__}.{name}')
        if name[0].isupper() and self.__name__ != 'bpy.props':
            # A mix-in class, such as `rna_prop_ui.PropertyPanel`.
            return _Meta(name, (object,), {'bl_order': 0})
        return _Any()


class _StubFinder(importlib.abc.MetaPathFinder, importlib.abc.Loader):
    """Stand-ins for modules that need a running Blender."""

    ROOTS = {'bpy', 'bpy_extras', 'mathutils', 'rna_prop_ui', 'nodeitems_utils', 'nodeitems_builtins',
             'addon_utils', 'bl_operators', 'bl_app_override', 'keyingsets_utils', '_bpy', 'gpu', 'blf',
             'bl_keymap_utils', 'bl_i18n_utils', 'rna_info', 'rna_keymap_ui', 'cycles', 'idprop',
             'graphviz_export', 'freestyle', 'parameter_editor'}

    def find_spec(self, name, path=None, target=None):
        if name.partition('.')[0] in self.ROOTS:
            return importlib.machinery.ModuleSpec(name, self, is_package=True)
        return None

    def create_module(self, spec):
        return (_Types if spec.name == 'bpy.types' else _Stub)(spec.name)

    def exec_module(self, module):
        pass


def load_bl_ui(platform):
    """Import and register all of `bl_ui`. Runs in a process of its own, see `UITests`."""
    sys.platform = platform
    sys.dont_write_bytecode = True
    sys.meta_path.insert(0, _StubFinder())
    sys.path.insert(0, str(STARTUP))
    types = importlib.import_module('bpy.types')
    utils = importlib.import_module('bpy.utils')
    bpy = importlib.import_module('bpy')
    bpy.types, bpy.utils = types, utils
    utils.register_class = lambda cls: setattr(types, cls.__name__, cls)
    utils.unregister_class = lambda cls: None
    utils.register_classes_factory = lambda classes: (lambda: None, lambda: None)
    bl_ui = importlib.import_module('bl_ui')
    bl_ui.register()
    return bl_ui, types


class _Layout:
    def __init__(self):
        self.buttons = []

    def operator(self, idname, **kwargs):
        self.buttons.append((idname, kwargs))


def _screen(visible, xs=(0, 500, 1500)):
    screen = {} if visible is None else {'ios_layers_panel': {'visible': visible}}

    class Screen(dict):
        areas = [SimpleNamespace(x=x) for x in xs]
        show_fullscreen = False
    return Screen(screen)


def _draw(func, screen, area_index=0, alignment='TOP'):
    layout = _Layout()
    func(SimpleNamespace(layout=layout), SimpleNamespace(
        screen=screen, area=screen.areas[area_index], region=SimpleNamespace(alignment=alignment)))
    return layout.buttons


def child_ios():
    bl_ui, types = load_bl_ui('ios')
    module = sys.modules['bl_ui.space_layers_ios']
    top = types.TOPBAR_HT_upper_bar.draw_funcs
    outliner = types.OUTLINER_HT_header.draw_funcs
    assert top.count(module._draw_topbar_button) == 1 and top[0] is module._draw_topbar_button
    assert outliner.count(module._draw_outliner_close) == 1

    # The operator is C++ now: a Python one with its name would replace it.
    assert not hasattr(module, 'SCREEN_OT_ios_layers_panel')
    assert module.classes == ()

    for visible, pressed in ((None, False), (0, False), (1, True)):
        (idname, options), = _draw(top[0], _screen(visible))
        assert idname == 'screen.ios_layers_panel' and options['depress'] is pressed
    assert _draw(top[0], _screen(1), alignment='RIGHT') == []
    # A maximized editor has the way back in its place.
    screen = _screen(1)
    type(screen).show_fullscreen = True
    assert [name for name, _options in _draw(top[0], screen)] == ['screen.back_to_previous']

    # Only the panel's own Outliner has the arrow that hides it.
    assert len(_draw(outliner[-1], _screen(1), 0)) == 1
    assert _draw(outliner[-1], _screen(1), 2) == []
    assert _draw(outliner[-1], _screen(0), 0) == []

    bl_ui.unregister()
    assert module._draw_topbar_button not in top and module._draw_outliner_close not in outliner


def child_desktop():
    _bl_ui, types = load_bl_ui('darwin')
    module = sys.modules['bl_ui.space_layers_ios']
    for cls in (types.TOPBAR_HT_upper_bar, types.OUTLINER_HT_header):
        for func in (module._draw_topbar_button, module._draw_outliner_close):
            assert func not in cls._funcs()


class UITests(unittest.TestCase):
    def run_child(self, name):
        result = subprocess.run([sys.executable, '-B', __file__, name],
                                capture_output=True, text=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_buttons_on_ios(self):
        self.run_child('child_ios')

    def test_nothing_on_desktop(self):
        self.run_child('child_desktop')


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1].startswith('child_'):
        globals()[sys.argv[1]]()
    else:
        unittest.main()
