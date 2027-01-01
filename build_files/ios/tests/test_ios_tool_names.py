#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Tool names shown in the iPad tool bar."""
import importlib.util
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest import mock

SOURCE = Path(__file__).resolve().parents[3] / 'scripts/startup/bl_ui/space_toolsystem_ios.py'


class ToolNameTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        spec = importlib.util.spec_from_file_location('space_toolsystem_ios_test', SOURCE)
        cls.module = importlib.util.module_from_spec(spec)
        # Only for the list of the Mirror button, which isn't drawn here.
        types = SimpleNamespace(Menu=object)
        with mock.patch('sys.platform', 'ios'), mock.patch('sys.dont_write_bytecode', True), \
                mock.patch.dict('sys.modules', {'bpy': SimpleNamespace(types=types), 'bpy.types': types}):
            spec.loader.exec_module(cls.module)

    def label(self, idname, label):
        return self.module.tool_label(SimpleNamespace(idname=idname, label=label))

    def test_rotate_and_scale_keep_blender_names(self):
        self.assertEqual(self.label('builtin.rotate', 'Rotate'), 'Rotate')
        self.assertEqual(self.label('builtin.scale', 'Scale'), 'Scale')

    def test_other_short_names_are_kept(self):
        self.assertEqual(self.label('builtin.select', 'Tweak'), 'Tweak')
        self.assertEqual(self.label('builtin.select_box', 'Select Box'), 'Select')
        self.assertEqual(self.label('builtin.extrude_region', 'Extrude Region'), 'Region')


if __name__ == '__main__':
    unittest.main()
