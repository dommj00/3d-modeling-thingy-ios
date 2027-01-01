#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile and run the iPad "Load UI" rules, and check that the panel's hooks are in place."""
from pathlib import Path
import platform
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
GUARDED = REPOSITORY / 'intern' / 'guardedalloc'


def function_source(path, signature):
    text = (BLENDER / path).read_text(encoding='utf-8')
    start = text.index(signature)
    return text[start:text.index('\n}\n', start) + 3]


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Xcode compiler')
class LoadUIRuntimeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-ios-load-ui-runtime-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        (root / 'area_prevspace_extract.inc').write_text(
            function_source('editors/screen/area.cc', 'static SpaceLink *area_get_prevspace('),
            encoding='utf-8')
        cls.executable = root / 'load-ui-runtime'
        includes = [root, BLENDER / 'blenkernel', BLENDER / 'blenkernel/intern', BLENDER / 'blenlib',
                    BLENDER / 'makesdna', BLENDER / 'makesrna', BLENDER / 'windowmanager',
                    BLENDER / 'windowmanager/intern', BLENDER / 'editors/screen', BLENDER / 'gpu',
                    BLENDER / 'editors/include', GUARDED, REPOSITORY / 'intern/atomic',
                    REPOSITORY / 'intern/clog', REPOSITORY / 'intern/profile',
                    REPOSITORY / 'extern/fmtlib/include']
        command = ['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-O0', '-funsigned-char',
                   '-Wl,-dead_strip', *(f'-I{path}' for path in includes),
                   str(Path(__file__).with_name('ios_load_ui_runtime.cc')),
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

    def test_new_loads_the_layout_and_open_follows_the_preference(self):
        self.run_case('load_ui')

    def test_preference_is_switched_off_once(self):
        self.run_case('preference')

    def test_hidden_editors_are_not_the_previous_editor(self):
        self.run_case('previous_editor')


class HookTests(unittest.TestCase):
    """The rules are tested by running them. This only checks that Blender's code asks for them."""

    HOOKS = (
        ('editors/screen/area.cc', 'static void area_init_type_fallback(',
         'screen_layers_panel_is_hidden_space_ios('),
        ('editors/screen/area.cc', 'void ED_area_newspace(', 'screen_layers_panel_is_hidden_space_ios('),
        ('editors/screen/area.cc', 'void ED_region_visibility_change_update(',
         'screen_layers_panel_region_shown_ios('),
        ('editors/screen/screen_edit.cc', 'ScrArea *area_split(', 'screen_layers_panel_area_copied_ios(newa)'),
        ('editors/screen/screen_edit.cc', 'static void screen_delarea(',
         'screen_layers_panel_area_remove_ios('),
        ('editors/screen/screen_edit.cc', 'static void screen_refresh_if_needed(',
         'screen_layers_panel_refresh_ios('),
        ('editors/screen/screen_ops.cc', 'static void area_dupli_fn(', 'screen_layers_panel_area_copied_ios(area)'),
        ('editors/screen/screen_ops.cc', 'static wmOperatorStatus spacedata_cleanup_exec(',
         'ScreenLayersPanelKeepSpacesIOS'),
        ('editors/screen/screen_ops.cc', 'void ED_region_visibility_change_update_animated(',
         'screen_layers_panel_region_shown_ios('),
        ('editors/screen/screen_ops.cc',
         'static wmOperatorStatus region_scale_modal(bContext *C, wmOperator *op, const wmEvent *event)\n{',
         'screen_layers_panel_region_shown_ios('),
        ('windowmanager/intern/wm_files.cc', 'static wmOperatorStatus wm_homefile_read_exec(',
         'LoadUIScopeIOS load_ui_scope(op)'),
        ('windowmanager/intern/wm_files.cc', 'static wmOperatorStatus wm_open_mainfile__open(',
         'LoadUIScopeIOS load_ui_scope(op)'),
        ('blenkernel/intern/blendfile.cc', 'static UserDef *blendfile_userdef_take_valid(',
         'userdef_load_ui_default_ios('),
        ('blenkernel/intern/blendfile.cc', 'UserDef *BKE_blendfile_userdef_from_defaults(',
         'userdef_load_ui_default_ios('),
        ('blenloader/intern/versioning_defaults.cc', 'static void blo_update_defaults_screen(',
         'blo_update_defaults_layout_ios('),
    )

    def test_hooks(self):
        for path, signature, hook in self.HOOKS:
            with self.subTest(function=signature):
                self.assertIn(hook, function_source(path, signature))


if __name__ == '__main__':
    unittest.main()
