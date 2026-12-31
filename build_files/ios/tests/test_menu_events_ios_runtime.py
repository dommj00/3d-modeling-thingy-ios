#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile the real menu handling of the iPad, and use it with a finger."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
INTERFACE = BLENDER / 'editors' / 'interface'
GUARDED = REPOSITORY / 'intern' / 'guardedalloc'


def cut(text, start, end='\n}\n'):
    begin = text.index(start)
    return text[begin:text.index(end, begin) + len(end)]


def write_parts(root):
    """What is cut out of files that can't be compiled as a whole, and headers that a build makes."""
    handlers = (INTERFACE / 'interface_handlers.cc').read_text(encoding='utf-8')
    types = sorted(set(re.findall(r'\bRNA_[A-Z][A-Za-z0-9]*[a-z][A-Za-z0-9]*\b', handlers)))
    properties = sorted(set(re.findall(r'&(rna_\w+)', handlers)))
    (root / 'RNA_prototypes.hh').write_text(
        '#pragma once\n#include "RNA_types.hh"\nnamespace blender {\nstruct PropertyRNA;\n' +
        ''.join(f'inline StructRNA *{name};\n' for name in types) +
        ''.join(f'inline char {name}_data;\n'
                f'inline PropertyRNA &{name} = reinterpret_cast<PropertyRNA &>({name}_data);\n'
                for name in properties) + '}\n', encoding='utf-8')
    events = (BLENDER / 'windowmanager/intern/wm_event_system.cc').read_text(encoding='utf-8')
    (root / 'wm_handlers.inc').write_text('\n'.join((
        cut(events, 'enum eHandlerActionFlag {', '\n};\n'),
        'ENUM_OPERATORS(eHandlerActionFlag);\n#define WM_HANDLER_CONTINUE ((eHandlerActionFlag)0)',
        cut(events, 'wmEventHandler_UI *WM_event_add_ui_handler('),
        cut(events, 'void WM_event_remove_ui_handler('),
        cut(events, 'static bool wm_event_always_pass('),
        cut(events, 'static eHandlerActionFlag wm_handler_ui_call('))), encoding='utf-8')
    popup = (INTERFACE / 'regions/interface_region_popup.cc').read_text(encoding='utf-8')
    (root / 'popup_block.inc').write_text(
        ''.join(cut(popup, start) for start in (
            'static void popup_block_position(', 'static void popup_block_clip(', 'void popup_block_scrolltest(',
            'Block *popup_block_refresh(', 'PopupBlockHandle *popup_block_create(')),
        encoding='utf-8')
    # The computer that runs the test isn't an iPad.
    (root / 'as_ios.hh').write_text(
        '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')


def symbols(kind, objects):
    result = subprocess.run(['xcrun', 'nm', '-gj', kind, *map(str, objects)], capture_output=True, text=True)
    return set(result.stdout.split())


def write_missing(path, objects):
    """Most of Blender isn't in the program. A case that needs more of it fails with the name."""
    missing = sorted(
        name for name in symbols('--undefined-only', objects) - symbols('--defined-only', objects)
        if re.match(r'__Z.*(7blender|CLG_|GHOST_)|_BLI_|_GHOST', name) and not name.startswith('__ZNSt'))
    if platform.machine() == 'arm64':
        code = 'adrp x0, L{0}@PAGE\nadd x0, x0, L{0}@PAGEOFF\nb _test_missing\n'
    else:
        code = 'leaq L{0}(%rip), %rdi\njmp _test_missing\n'
    path.write_text(
        '.text\n' + ''.join(f'.globl {name}\n.p2align 2\n{name}:\n{code.format(i)}'
                            for i, name in enumerate(missing)) +
        '.cstring\n' + ''.join(f'L{i}: .asciz "{name}"\n' for i, name in enumerate(missing)), encoding='utf-8')


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class MenuEventsTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-menu-events-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        write_parts(root)
        cls.executable = root / 'menu-events'
        includes = [root, INTERFACE, BLENDER / 'editors/include',
                    *(BLENDER / name for name in (
                        'animrig', 'asset_system', 'blenfont', 'blenkernel', 'blenlib', 'blenloader',
                        'blentranslation', 'bmesh', 'depsgraph', 'draw', 'functions', 'geometry', 'gpu', 'imbuf',
                        'makesdna', 'makesrna', 'nodes', 'python', 'render', 'sequencer', 'windowmanager')),
                    GUARDED, *(REPOSITORY / 'intern' / name for name in ('atomic', 'profile', 'clog', 'ghost')),
                    REPOSITORY / 'extern' / 'fmtlib' / 'include']
        compiler = ['xcrun', '--sdk', 'macosx', 'clang++', '-O0', '-w', '-funsigned-char', *cls.flags]

        def compile_file(source):
            output = root / (source.stem + '.o')
            result = subprocess.run(
                [*compiler, '-std=c++20', '-include', str(root / 'as_ios.hh'), *(f'-I{path}' for path in includes),
                 '-c', str(source), '-o', str(output)], capture_output=True, text=True, timeout=600)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)
            return output

        sources = [Path(__file__).with_name('menu_events_ios_runtime.cc'),
                   *(INTERFACE / name for name in (
                       'interface_query.cc', 'interface_dropdown_ios.cc', 'interface_target_ios.cc')),
                   *(BLENDER / 'blenlib/intern' / name for name in ('rct.cc', 'listbase.cc')),
                   *sorted((GUARDED / 'intern').glob('*.cc'))]
        with ThreadPoolExecutor() as pool:
            objects = list(pool.map(compile_file, sources))
        write_missing(root / 'missing.s', objects)
        result = subprocess.run(
            [*compiler, '-Wl,-dead_strip', *map(str, objects), str(root / 'missing.s'), '-o', str(cls.executable)],
            capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)

    def test_a_tap_uses_the_row(self):
        self.run_case('tap')

    def test_the_app_goes_on_after_a_row_a_slider_or_a_submenu(self):
        self.run_case('freeze')

    def test_menus_without_a_viewport(self):
        self.run_case('without_target')

    def test_a_drag_from_any_row_scrolls_and_uses_nothing(self):
        self.run_case('drag')

    def test_a_drag_in_menus_without_a_viewport(self):
        self.run_case('drag_without_target')

    def test_a_drag_over_the_bar_opens_nothing(self):
        self.run_case('drag_over_bar')

    def test_submenus_three_deep(self):
        self.run_case('submenu')

    def test_back_row(self):
        self.run_case('back')

    def test_popovers(self):
        self.run_case('popover')

    def test_the_arrows_of_a_long_menu(self):
        self.run_case('arrow')

    def test_a_menu_that_fits_has_no_arrows(self):
        self.run_case('no_arrow')

    def test_menus_of_the_bar_start_below_it(self):
        self.run_case('place_bar')

    def test_menus_never_cover_their_button(self):
        self.run_case('place_button')

    def test_submenus_of_menus_at_the_finger(self):
        self.run_case('place_finger')


class MenuEventsSanitizerTests(MenuEventsTests):
    """The same cases, stopping at any use of something that was freed."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
             '-fno-sanitize=alignment')  # The thread data of guardedalloc needs 128 bytes, ASan gives 64.


if __name__ == '__main__':
    unittest.main()
