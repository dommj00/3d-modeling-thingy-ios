#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The sidebar's two bars, run through the region layout of `area.cc`, see `sidebar_ios_runtime.cc`.

`BLENDER_SIDEBAR_SOURCE` names another `source/blender` to measure, for example one from before."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

from test_swipe_ios_runtime import GUARDED, write_missing

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = Path(os.environ.get('BLENDER_SIDEBAR_SOURCE', REPOSITORY / 'source' / 'blender'))
BEFORE = not (BLENDER / 'editors/screen/screen_sidebar_ios.cc').exists()


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class SidebarTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-sidebar-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        editors = BLENDER / 'editors'
        # The generated list of types isn't there without a build, declare the ones that are named.
        named, props = set(), set()
        for path in (editors / 'screen/area.cc', editors / 'screen/area_query.cc',
                     editors / 'interface/interface_panel.cc', *editors.glob('screen/screen_*_ios.cc')):
            text = path.read_text(encoding='utf-8')
            named |= set(re.findall(r'\bRNA_([A-Z][A-Za-z0-9]*)\b', text))
            for struct, prop in re.findall(
                    r'WM_msg_(?:subscribe|publish)_rna_prop\(\s*[^,]+,[^,]+,[^,]+,\s*(\w+),\s*(\w+)', text):
                named.add(struct)
                props.add(f'rna_{struct}_{prop}')
        (root / 'RNA_prototypes.hh').write_text(
            '#pragma once\nnamespace blender {\n' +
            ''.join(f'extern struct StructRNA *RNA_{name};\n' for name in sorted(named)) +
            ''.join(f'extern struct PropertyRNA {name};\n' for name in sorted(props)) + '}\n', encoding='utf-8')
        (root / 'as_ios.hh').write_text(
            '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')
        cls.executable = root / 'sidebar'
        includes = [root, editors / 'screen', editors / 'interface', editors / 'include', editors / 'asset',
                    editors / 'space_view3d',
                    *(BLENDER / name for name in (
                        'animrig', 'asset_system', 'blenfont', 'blenkernel', 'blenlib', 'blenloader',
                        'blentranslation', 'bmesh', 'depsgraph', 'draw', 'functions', 'geometry', 'gpu', 'imbuf',
                        'makesdna', 'makesrna', 'nodes', 'python', 'render', 'sequencer', 'windowmanager')),
                    GUARDED, *(REPOSITORY / 'intern' / name for name in ('atomic', 'profile', 'clog', 'ghost')),
                    REPOSITORY / 'extern' / 'fmtlib' / 'include']
        compiler = ['xcrun', '--sdk', 'macosx', 'clang++', '-O0', '-w', '-funsigned-char',
                    *(('-DBEFORE_STEP_10',) if BEFORE else ()), *cls.flags]

        def compile_file(source):
            output = root / (source.stem + '.o')
            result = subprocess.run(
                [*compiler, '-std=c++20', '-ffunction-sections', '-include', str(root / 'as_ios.hh'),
                 *(f'-I{path}' for path in includes), '-c', str(source), '-o', str(output)],
                capture_output=True, text=True, timeout=900)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)
            return output

        sources = [Path(__file__).with_name('sidebar_ios_runtime.cc'),
                   editors / 'screen/area_query.cc', editors / 'screen/screen_toolbar_ios.cc',
                   *(() if BEFORE else (editors / 'screen/screen_sidebar_ios.cc',)),
                   editors / 'interface/interface_panel.cc',
                   *(REPOSITORY / 'source/blender/blenlib/intern' / name for name in ('rct.cc', 'listbase.cc')),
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
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result.stdout

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_both_bars_their_sizes_and_what_takes_a_touch(self):
        self.run_case('bars')

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_toolbar_and_sidebar_end_above_the_keys(self):
        self.run_case('keys')

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_smaller_and_larger_interface_scale(self):
        self.run_case('scales')

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_only_dragging_the_edge_changes_the_saved_width(self):
        self.run_case('width')

    def test_the_folder_list_is_not_a_toolbar(self):
        self.run_case('lists_are_not_toolbars')

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_character_mode_hides_animation_and_saves_nothing(self):
        self.run_case('character_mode')

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_the_arrow_brings_back_the_tabs(self):
        self.run_case('hidden_and_arrow')

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_a_file_opened_beside_the_panel_shows_only_the_tabs(self):
        self.run_case('file_load')

    @unittest.skipIf(BEFORE, 'the bars are new')
    def test_the_open_bar_ends_after_its_sections(self):
        print(self.run_case('content_height'))

    def test_measure(self):
        print(self.run_case('measure'))


class SidebarSanitizerTests(SidebarTests):
    # The thread data of guardedalloc needs 128 bytes, ASan gives 64.
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
             '-fno-sanitize=alignment', '-fno-sanitize=vptr')


if __name__ == '__main__':
    unittest.main()
