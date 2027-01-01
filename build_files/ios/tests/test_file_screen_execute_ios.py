#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""When the file screen's button is ready. The lines are cut out of `file_screen_ios.cc` and run with
stand-ins."""
from pathlib import Path
import platform
import shutil
import unittest

from test_keys_names_and_selection_ios import PRELUDE, between, run

SCREEN = (Path(__file__).resolve().parents[3] / 'source' / 'blender' / 'editors' / 'space_file' /
          'file_screen_ios.cc')

PROGRAM = PRELUDE + r'''
#define STREQ(a, b) (strcmp(a, b) == 0)
enum { FILE_DIRSEL_ONLY = 1 };
struct Type { const char *idname; };
struct Operator { Type *type; };
struct SpaceFile { Operator *op; };
struct Params { int flag = 0; char file[64] = ""; };
struct State { bool execute_enabled = false; };

static bool ready(const char *idname, int flag, const char *file, bool saves, bool is_file)
{
  Type type{idname};
  Operator op{&type};
  SpaceFile space{&op};
  SpaceFile *sfile = &space;
  Params storage;
  storage.flag = flag;
  strcpy(storage.file, file);
  Params *params = &storage;
  State state;
''' + between(SCREEN, '  /* Saving needs a name', '  return state;') + r'''
  return state.execute_enabled;
}

int main()
{
  /* The render output may be a folder alone. */
  CHECK(ready("BUTTONS_OT_file_browse", 0, "", false, false));
  CHECK(ready("BUTTONS_OT_file_browse", 0, "", true, false));
  CHECK(!ready("WM_OT_open_mainfile", 0, "", false, false));
  CHECK(ready("WM_OT_open_mainfile", 0, "a.blend", false, true));
  CHECK(!ready("WM_OT_save_as_mainfile", 0, "", true, false));
  CHECK(ready("WM_OT_save_as_mainfile", 0, "a.blend", true, false));
  CHECK(ready("WM_OT_open_mainfile", FILE_DIRSEL_ONLY, "", false, false));
  return 0;
}
'''


@unittest.skipUnless(platform.system() == 'Darwin' and shutil.which('xcrun'), 'requires the Xcode compiler')
class FileScreenExecuteTests(unittest.TestCase):
    def test_when_the_button_is_ready(self):
        run(self, PROGRAM)


if __name__ == '__main__':
    unittest.main()
