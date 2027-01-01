#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The save sheet in Blender's event handling. All of `wm_save_sheet_ios.cc` and the function that
handles file screen events are compiled as they are, the window manager, the operators and the native
sheet are stand-ins. Files are really written."""
from pathlib import Path
import platform
import re
import subprocess
import tempfile
import unittest

from test_keys_names_and_selection_ios import between

REPOSITORY = Path(__file__).resolve().parents[3]
BLENDER = REPOSITORY / 'source' / 'blender'
SHEET = BLENDER / 'windowmanager' / 'intern' / 'wm_save_sheet_ios.cc'
EVENTS = BLENDER / 'windowmanager' / 'intern' / 'wm_event_system.cc'
PLACES = BLENDER / 'editors' / 'space_file' / 'file_places_ios.cc'
PROGRAM = Path(__file__).with_name('save_sheet_events_ios.cc')


def source():
    sheet = re.sub(r'^\s*#\s*include .*$', '', SHEET.read_text(encoding='utf-8'), flags=re.M)
    events = between(EVENTS, 'static eHandlerActionFlag wm_handler_fileselect_do(',
                     'static eHandlerActionFlag wm_handler_fileselect_call(')
    program = PROGRAM.read_text(encoding='utf-8')
    return program.replace('/* @SHEET */', sheet).replace(
        '/* @EVENTS */', 'namespace blender {\n' + events + '}\n').replace(
        '/* @PLACES */', '#include "%s"' % PLACES)


@unittest.skipUnless(platform.system() == 'Darwin', 'requires the Apple toolchain')
class SaveSheetEventsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory(prefix='blender-save-events-')
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name).resolve()
        (root / 'main.cc').write_text(source(), encoding='utf-8')
        (root / 'BLI_build_config.hh').write_text('#pragma once\n#define OS_IOS 1\n', encoding='utf-8')
        cls.program = root / 'main'
        build = subprocess.run(
            ['xcrun', 'clang++', '-std=c++20', '-w', '-g', '-fsanitize=address,undefined',
             '-fno-sanitize-recover=all', '-I', str(root), '-I', str(BLENDER / 'editors' / 'include'),
             '-I', str(REPOSITORY / 'intern' / 'ghost'), str(root / 'main.cc'), '-o', str(cls.program)],
            capture_output=True, text=True, timeout=300)
        if build.returncode:
            raise RuntimeError(build.stderr[-8000:])
        cls.root = root

    def run_case(self, case):
        folder = self.root / case
        folder.mkdir()
        result = subprocess.run([str(self.program), str(folder), case], capture_output=True, text=True,
                                timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr[-4000:])

    def test_save_writes_where_the_sheet_says_and_opens_no_window(self):
        self.run_case('save')

    def test_cancel_cancels_the_operator(self):
        self.run_case('cancel')

    def test_a_maximized_editor_is_left_alone(self):
        self.run_case('maximized')

    def test_a_second_save_replaces_the_sheet(self):
        self.run_case('second')

    def test_opening_a_file_takes_the_sheet_away(self):
        self.run_case('opened')

    def test_more_options_opens_the_file_screen(self):
        self.run_case('more')

    def test_an_extension_that_changes_is_shown_before_writing_over_a_file(self):
        self.run_case('extension')

    def test_what_waits_for_the_save_runs_after_it_and_not_after_cancel(self):
        self.run_case('waiting')

    def test_a_failed_save_says_so_in_plain_words(self):
        self.run_case('errors')

    def test_a_folder_is_the_same_however_it_is_written(self):
        self.run_case('spelling')

    def test_blender_learns_that_a_folder_can_be_written_again(self):
        self.run_case('writable')

    def test_several_files_and_folders_get_the_file_screen(self):
        self.run_case('several')


if __name__ == '__main__':
    unittest.main()
