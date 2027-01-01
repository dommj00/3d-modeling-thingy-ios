#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the iPad layers panel's real layout and ownership rules."""
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
GUARDED = REPOSITORY / 'intern' / 'guardedalloc'


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class LayersPanelRuntimeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-layers-panel-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        screen = (BLENDER / 'blenkernel/intern/screen.cc').read_text(encoding='utf-8')
        start = screen.index('bool BKE_screen_scredge_equals(')
        end = screen.index('/** \\} */', start)
        (root / 'screen_verts_extract.inc').write_text(screen[start:end], encoding='utf-8')

        cls.executable = root / 'layers-panel-runtime'
        includes = [root, BLENDER / 'blenkernel', BLENDER / 'blenlib', BLENDER / 'makesdna',
                    BLENDER / 'makesrna', GUARDED, REPOSITORY / 'intern' / 'atomic',
                    REPOSITORY / 'intern' / 'profile', REPOSITORY / 'extern' / 'fmtlib' / 'include']
        command = ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', '-funsigned-char',
                   *(f'-I{path}' for path in includes),
                   str(Path(__file__).with_name('layers_panel_runtime.cc')),
                   str(BLENDER / 'blenlib/intern/listbase.cc'),
                   *map(str, sorted((GUARDED / 'intern').glob('*.cc'))),
                   '-o', str(cls.executable)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)

    def run_case(self, case):
        result = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS:', result.stdout)
        # `BKE_screen_remove_unused_scredges` prints when an area lost an edge.
        self.assertNotIn('error:', result.stdout)

    def test_built_in_layouts_get_the_panel_on_the_left_once(self):
        self.run_case('startup')

    def test_hiding_and_showing_restores_every_layout(self):
        self.run_case('toggle')

    def test_width_follows_the_screen_and_the_user(self):
        self.run_case('width')

    def test_rotation_restores_the_normal_or_dragged_width(self):
        self.run_case('rotate')

    def test_only_our_own_areas_belong_to_the_panel(self):
        self.run_case('identity')

    def test_hidden_editors_have_one_owner(self):
        self.run_case('hidden')


if __name__ == '__main__':
    unittest.main()
