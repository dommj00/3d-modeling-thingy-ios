#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Change layouts with Blender's own code while Character Mode hides the timeline."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import time
import unittest

from test_menu_events_ios_runtime import BLENDER, GUARDED, REPOSITORY, cut, write_missing

SCREEN = BLENDER / 'editors' / 'screen'
SPACES = {'VIEW3D': 1, 'OUTLINER': 3, 'PROPS': 4, 'FILE': 5, 'IMAGE': 6, 'INFO': 7, 'SEQ': 8, 'TEXT': 9,
          'ACTION': 12, 'NODE': 16, 'CONSOLE': 18, 'CLIP': 20, 'SHEET': 23}
# Every built-in workspace with its editors, read from `startup.blend` and the app templates. The number after
# an action editor is its mode: 6 is a timeline, the others are dope sheets.
LAYOUTS = '''
Layout|PROPS 1577 1919 21 863|OUTLINER 1577 1919 863 1054|ACTION6 0 1577 21 98|VIEW3D 0 1577 98 1054
Modeling|PROPS 1577 1919 21 863|OUTLINER 1577 1919 863 1054|VIEW3D 0 1577 21 1054
Sculpting|PROPS 1565 1893 21 829|OUTLINER 1565 1893 829 1003|VIEW3D 0 1565 21 1003
UV Editing|PROPS 1577 1919 21 863|OUTLINER 1577 1919 863 1054|IMAGE 0 789 21 1054|VIEW3D 789 1577 21 1054
Shading|PROPS 1577 1919 21 863|OUTLINER 1577 1919 863 1054|IMAGE 0 292 21 538|NODE 292 1577 21 538\
|FILE 0 292 538 1054|VIEW3D 292 1577 538 1054
Animation|PROPS 1577 1919 21 863|OUTLINER 1577 1919 863 1054|VIEW3D 0 562 457 1054|ACTION3 0 1577 21 457\
|VIEW3D 562 1577 457 1054
Rendering|PROPS 1577 1919 21 1054|ACTION6 0 1577 21 98|IMAGE 0 1577 98 1054
Compositing|PROPS 1577 1919 578 1054|IMAGE 0 1577 578 1054|ACTION6 0 1919 21 73|NODE 0 1919 73 578
Geometry Nodes|PROPS 1577 1919 21 863|NODE 0 1577 98 578|VIEW3D 657 1577 578 1054|SHEET 0 657 578 1054\
|OUTLINER 1577 1919 863 1054|ACTION6 0 1577 21 98
Scripting|PROPS 1577 1919 21 629|OUTLINER 1577 1919 850 1054|INFO 0 561 21 193|OUTLINER 1577 1919 629 850\
|TEXT 561 1577 21 1054|VIEW3D 0 561 659 1054|CONSOLE 0 561 193 659
2D Animation|PROPS 1586 1919 21 873|OUTLINER 1586 1919 873 1054|ACTION2 0 1586 21 196|VIEW3D 0 1586 196 1054
2D Full Canvas|ACTION2 0 1919 0 90|VIEW3D 0 1919 90 1054
2D second layout|PROPS 1655 1919 20 804|OUTLINER 1655 1919 804 972|VIEW3D 0 562 363 972|ACTION3 0 1655 47 363\
|ACTION6 0 1655 20 47|VIEW3D 562 1655 363 972
Storyboarding|PROPS 1586 1919 21 873|OUTLINER 1586 1919 873 1054|ACTION2 0 1586 195 358|VIEW3D 0 1586 358 1054\
|SEQ 0 1586 21 195
Storyboarding Video Editing|SEQ 0 1919 21 294|PROPS 1586 1919 294 1054|SEQ 0 1586 294 1054
VFX Masking|PROPS 1586 1919 21 874|OUTLINER 1586 1919 874 1054|ACTION3 0 1586 21 129|CLIP 0 1586 129 680\
|ACTION4 0 901 680 1054|NODE 901 1586 680 1054
VFX Motion Tracking|PROPS 1586 1919 21 874|OUTLINER 1586 1919 874 1054|CLIP 0 1586 50 196|ACTION3 0 1586 21 50\
|CLIP 0 1586 196 750|CLIP 0 835 750 1054|VIEW3D 835 1586 750 1054
VFX Rendering|PROPS 1586 1919 21 1054|ACTION6 0 1586 21 98|IMAGE 0 1586 98 1054
Video Editing|FILE 0 768 983 2108|SEQ 0 3172 43 983|PROPS 3172 3839 43 2108|SEQ 768 3172 983 2108
Video Editing Compositing|NODE 0 1288 983 2108|SEQ 0 3172 43 983|PROPS 3172 3839 43 2108|SEQ 1288 3172 983 2108
Video Editing Rendering|PROPS 3172 3839 43 2108|ACTION6 0 3172 43 197|IMAGE 0 3172 197 2108
'''


def layouts_source():
    lines = []
    for line in LAYOUTS.strip().splitlines():
        name, *areas = line.split('|')
        items = []
        for area in areas:
            kind, *rect = area.split()
            mode = kind[6:] if kind.startswith('ACTION') else ''
            items.append(f'{{{SPACES[kind.removesuffix(mode) if mode else kind]}, {mode or 0}, {", ".join(rect)}}}')
        lines.append(f'{{"{name}", {{{", ".join(items)}}}}},\n')
    return ''.join(lines)


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class CharacterModeRuntimeTests(unittest.TestCase):
    flags = ()

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-character-mode-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        (root / 'layouts.inc').write_text(layouts_source(), encoding='utf-8')
        (root / 'as_ios.hh').write_text(
            '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')
        screen = (BLENDER / 'blenkernel/intern/screen.cc').read_text(encoding='utf-8')
        start = screen.index('bool BKE_screen_scredge_equals(')
        (root / 'screen_parts.inc').write_text(
            screen[start:screen.index('/** \\} */', start)] +
            cut(screen, 'ScrArea *BKE_screen_area_map_find_area_xy(') +
            cut(screen, 'ScrArea *BKE_screen_find_area_xy('), encoding='utf-8')
        area = (SCREEN / 'area.cc').read_text(encoding='utf-8')
        (root / 'area_parts.inc').write_text(cut(area, 'static void area_calc_totrct('), encoding='utf-8')
        (root / 'area_swap.inc').write_text(cut(area, 'void ED_area_data_swap('), encoding='utf-8')
        draw = (SCREEN / 'screen_draw.cc').read_text(encoding='utf-8')
        edges = cut(draw, 'void ED_screen_draw_edges(')
        loops = re.findall(r'\n  for \(ScrArea &area : screen->areabase\) \{\n    if .*?\n  \}\n', edges, re.S)
        self_drawn = [loop for loop in loops if 'draw' in loop]
        assert len(self_drawn) == 2, 'other lines are drawn now'
        (root / 'screen_draw_parts.inc').write_text(
            cut(draw, 'static void drawscredge_area(') +
            'static void draw(bScreen *screen)\n{\n  const float edge_thickness = 4.0f, padding = 0.5f;\n'
            '  const float outline1[4] = {}, outline2[4] = {};\n  ScrArea *active_area = nullptr;\n  rctf bounds;\n' +
            ''.join(self_drawn) + '}\n', encoding='utf-8')
        ops = (SCREEN / 'screen_ops.cc').read_text(encoding='utf-8')
        (root / 'screen_ops_parts.inc').write_text(
            cut(ops, 'static void area_move_set_limits(') + cut(ops, 'static bool area_split_allowed('),
            encoding='utf-8')
        handlers = (SCREEN / 'screen_edit.cc').read_text(encoding='utf-8')
        types = sorted(set(re.findall(r'\bRNA_[A-Z][A-Za-z0-9]*[a-z][A-Za-z0-9]*\b', handlers)))
        (root / 'RNA_prototypes.hh').write_text(
            '#pragma once\n#include "RNA_types.hh"\nnamespace blender {\n' +
            ''.join(f'inline StructRNA *{name};\n' for name in types) + '}\n', encoding='utf-8')

        includes = [root, SCREEN, BLENDER / 'editors/include',
                    *(BLENDER / name for name in (
                        'animrig', 'asset_system', 'blenfont', 'blenkernel', 'blenlib', 'blenloader',
                        'blentranslation', 'bmesh', 'depsgraph', 'draw', 'functions', 'geometry', 'gpu', 'imbuf',
                        'makesdna', 'makesrna', 'nodes', 'python', 'render', 'sequencer', 'windowmanager')),
                    GUARDED, *(REPOSITORY / 'intern' / name for name in ('atomic', 'profile', 'clog', 'ghost')),
                    REPOSITORY / 'extern' / 'fmtlib' / 'include']
        compiler = ['xcrun', '--sdk', 'macosx', 'clang++', '-O1', '-w', '-funsigned-char', *cls.flags]

        def compile_file(source):
            output = root / (source.stem + '.o')
            result = subprocess.run(
                [*compiler, '-std=c++20', '-include', str(root / 'as_ios.hh'), *(f'-I{path}' for path in includes),
                 '-c', str(source), '-o', str(output)], capture_output=True, text=True, timeout=600)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)
            return output

        sources = [Path(__file__).with_name('character_mode_runtime.cc'),
                   *(SCREEN / name for name in (
                       'screen_edit.cc', 'screen_geometry.cc', 'screen_character_mode_ios.cc')),
                   *(BLENDER / 'blenlib/intern' / name for name in ('rct.cc', 'listbase.cc', 'rand.cc', 'math_vector.cc')),
                   *sorted((GUARDED / 'intern').glob('*.cc'))]
        with ThreadPoolExecutor() as pool:
            objects = list(pool.map(compile_file, sources))
        write_missing(root / 'missing.s', objects)
        cls.executable = root / 'character-mode'
        result = subprocess.run(
            [*compiler, '-Wl,-dead_strip', *map(str, objects), str(root / 'missing.s'), '-o', str(cls.executable)],
            capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

        # They don't depend on each other, so run them at the same time.
        def run(case):
            return subprocess.run([str(cls.executable), case], capture_output=True, text=True, timeout=120)
        cases = ('split0', 'split1', 'split2', 'split3', 'toggle', 'join', 'close', 'move', 'mixed', 'keep',
                 'swap', 'lines', 'windows')
        with ThreadPoolExecutor(4) as pool:
            cls.results = dict(zip(cases, pool.map(run, cases)))

    def run_case(self, case):
        result = self.results[case]
        self.assertEqual(result.returncode, 0, result.stdout[-3000:] + result.stderr)
        self.assertIn('PASS:', result.stdout)

    def test_on_and_off_in_every_built_in_workspace(self):
        self.run_case('toggle')

    def test_splitting(self):
        for part in range(4):
            self.run_case(f'split{part}')

    def test_joining(self):
        self.run_case('join')

    def test_closing(self):
        self.run_case('close')

    def test_moving_borders(self):
        self.run_case('move')

    def test_everything_in_any_order_with_the_layers_panel(self):
        self.run_case('mixed')

    def test_timelines_that_stay(self):
        self.run_case('keep')

    def test_swapping(self):
        self.run_case('swap')

    def test_no_line_is_left_where_the_timeline_was(self):
        self.run_case('lines')

    def test_two_windows(self):
        self.run_case('windows')


class CharacterModeSanitizerTests(CharacterModeRuntimeTests):
    """The same cases, stopping at any use of an editor that was closed."""
    flags = ('-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
             '-fno-sanitize=alignment')  # The thread data of guardedalloc needs 128 bytes, ASan gives 64.


class CharacterModeFileTests(unittest.TestCase):
    def test_files_have_nothing_of_the_mode(self):
        action = (BLENDER / 'editors/space_action/space_action.cc').read_text(encoding='utf-8')
        # What keeps a timeline visible is in there.
        self.assertIn('runtime = SpaceAction_Runtime{};', cut(action, 'static void action_space_blend_read_data('))
        self.assertIn('shallow_data.runtime = {};', cut(action, 'static void action_space_blend_write('))
        for folder in ('makesdna', 'blenloader'):
            for path in (BLENDER / folder).rglob('*.[hc]*'):
                self.assertNotIn('character_mode', path.read_text(encoding='utf-8', errors='ignore').lower(), path)

    @unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
    def test_the_switch_is_remembered_after_a_restart(self):
        with tempfile.TemporaryDirectory(prefix='blender-character-mode-') as directory:
            root = Path(directory)
            name = f'blender-character-mode-test-{root.name[-8:]}'
            (root / 'main.cc').write_text(
                '#include "BKE_character_mode_ios.hh"\n#include <cstdlib>\nint main(int argc, char **argv) {\n'
                '  if (argc > 1) blender::BKE_character_mode_set_enabled_ios(atoi(argv[1]));\n'
                '  return blender::BKE_character_mode_enabled_ios() ? 11 : 10;\n}\n', encoding='utf-8')
            (root / 'as_ios.hh').write_text(
                '#include "BLI_build_config.hh"\n#undef OS_IOS\n#define OS_IOS 1\n', encoding='utf-8')
            result = subprocess.run(
                ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-w', '-funsigned-char', '-include',
                 str(root / 'as_ios.hh'),
                 *(f'-I{BLENDER / folder}' for folder in ('blenkernel', 'blenlib', 'makesdna', 'makesrna')),
                 f'-I{GUARDED}', f'-I{REPOSITORY / "extern/fmtlib/include"}', f'-I{REPOSITORY / "intern/atomic"}',
                 str(root / 'main.cc'), str(BLENDER / 'blenkernel/intern/character_mode_ios.cc'),
                 '-framework', 'CoreFoundation', '-Wl,-undefined,dynamic_lookup', '-o', str(root / name)],
                capture_output=True, text=True, timeout=300)
            self.assertEqual(result.returncode, 0, result.stderr)

            def run(*args):
                return subprocess.run([str(root / name), *args], timeout=60).returncode
            try:
                self.assertEqual(run(), 10, 'off by default')
                self.assertEqual(run('1'), 11)
                self.assertEqual(run(), 11, 'another start')
                self.assertEqual(run('0'), 10)
                self.assertEqual(run(), 10)
            finally:
                subprocess.run(['defaults', 'delete', name], capture_output=True)
                # The system writes an empty file a moment later.
                settings = Path.home() / 'Library/Preferences' / f'{name}.plist'
                for _ in range(50):
                    if settings.exists():
                        settings.unlink()
                        break
                    time.sleep(0.1)


if __name__ == '__main__':
    unittest.main()
