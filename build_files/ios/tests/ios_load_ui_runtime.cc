/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Runs the real "Load UI" rules and the real choice of previous editor as they are compiled for
 * iPad. Properties of the operator are a stand-in. See `test_ios_load_ui_runtime.py`. */

#include "BLI_build_config.hh"
#undef OS_IOS
#define OS_IOS 1

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "BKE_global.hh"
#include "DNA_space_types.h"
#include "DNA_userdef_types.h"
#include "RNA_access.hh"
#include "WM_types.hh"

#include "screen_layers_panel_ios.hh"

#include "blendfile_ios.hh"
#include "wm_files_ios.hh"

namespace blender {
Global G;
UserDef U;

static bool has_load_ui, load_ui_is_set, load_ui;

PropertyRNA *RNA_struct_find_property(PointerRNA * /*ptr*/, const char * /*identifier*/)
{
  return has_load_ui ? reinterpret_cast<PropertyRNA *>(&load_ui) : nullptr;
}
bool RNA_property_is_set(PointerRNA * /*ptr*/, PropertyRNA * /*prop*/)
{
  return load_ui_is_set;
}
bool RNA_property_boolean_get(PointerRNA * /*ptr*/, PropertyRNA * /*prop*/)
{
  return load_ui;
}
void RNA_property_boolean_set(PointerRNA * /*ptr*/, PropertyRNA * /*prop*/, bool value)
{
  load_ui = value;
  load_ui_is_set = true;
}
void BKE_spacedata_freelist(ListBaseT<SpaceLink> *lb)
{
  lb->clear_no_delete();
}

#include "area_prevspace_extract.inc"
}  // namespace blender

void _BLI_assert_print_pos(const char *file, int line, const char * /*function*/, const char *id)
{
  printf("FAIL: assert %s:%d: %s\n", file, line, id);
  exit(1);
}
void _BLI_assert_print_backtrace() {}

using namespace blender;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: line %d: %s\n", __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

enum Choice { NO_CHOICE, LOAD_UI, KEEP_UI };

/** Whether the file loads its own layout. */
static bool read_file(const char *idname, const Choice choice)
{
  has_load_ui = true;
  load_ui_is_set = choice != NO_CHOICE;
  load_ui = choice == LOAD_UI;
  wmOperatorType type;
  type.idname = idname;
  wmOperator op;
  op.type = &type;
  bool result;
  {
    const LoadUIScopeIOS scope(&op);
    result = (G.fileflags & G_FILE_NO_UI) == 0;
    CHECK(result == load_ui);
  }
  /* Whatever was chosen, the next file starts from the preference. */
  CHECK(((G.fileflags & G_FILE_NO_UI) != 0) == ((U.flag & USER_FILENOUI) != 0));
  return result;
}

static void case_load_ui()
{
  const char *file_new = "WM_OT_read_homefile", *file_open = "WM_OT_open_mainfile";
  for (const bool keep_ui : {true, false}) {
    U.flag = eUserPref_Flag(keep_ui ? USER_FILENOUI : 0);
    for (const bool stale : {false, true}) {
      G.fileflags = stale ? G_FILE_NO_UI : 0;
      CHECK(read_file(file_new, NO_CHOICE));
      CHECK(read_file(file_open, NO_CHOICE) == !keep_ui);
      CHECK(!read_file(file_new, KEEP_UI));
      CHECK(read_file(file_open, NO_CHOICE) == !keep_ui);
      CHECK(read_file(file_open, LOAD_UI));
      CHECK(read_file(file_open, NO_CHOICE) == !keep_ui);
      CHECK(!read_file(file_open, KEEP_UI));
      CHECK(read_file(file_new, NO_CHOICE));
    }
  }
}

static void case_preference()
{
  /* Saved with "Load UI" on: switched off once. */
  UserDef userdef;
  userdef.flag = eUserPref_Flag(USER_AUTOSAVE);
  userdef_load_ui_default_ios(&userdef);
  CHECK(userdef.flag & USER_FILENOUI);
  CHECK(userdef.flag & USER_AUTOSAVE);
  /* Turned on by the user, saved, and read again: stays on. */
  userdef.flag &= ~USER_FILENOUI;
  userdef_load_ui_default_ios(&userdef);
  CHECK((userdef.flag & USER_FILENOUI) == 0);
}

static void case_previous_editor()
{
  ScrArea area;
  SpaceLink view, hidden, older;
  view.spacetype = SPACE_VIEW3D;
  hidden.spacetype = SPACE_OUTLINER;
  hidden.link_flag = SPACE_FLAG_IOS_PANEL_HIDDEN;
  older.spacetype = SPACE_IMAGE;
  BLI_addtail(&area.spacedata, &view);
  BLI_addtail(&area.spacedata, &hidden);
  CHECK(area_get_prevspace(&area) == nullptr);
  BLI_addtail(&area.spacedata, &older);
  CHECK(area_get_prevspace(&area) == &older);

  /* Freeing stored editors leaves the panel's. */
  {
    const ScreenLayersPanelKeepSpacesIOS keep_spaces(area);
    CHECK(area.spacedata.count() == 2);
    BLI_remlink(&area.spacedata, &older);
  }
  CHECK(area.spacedata.count() == 2 && area.spacedata.first() == &view);
  CHECK(area.spacedata.last() == &hidden);

  /* A split half does not get them. */
  screen_layers_panel_area_copied_ios(&area);
  CHECK(area.spacedata.count() == 1 && area.spacedata.first() == &view);
}

int main(int argc, char **argv)
{
  if (argc != 2) {
    return 2;
  }
  if (STREQ(argv[1], "load_ui")) {
    case_load_ui();
  }
  else if (STREQ(argv[1], "preference")) {
    case_preference();
  }
  else if (STREQ(argv[1], "previous_editor")) {
    case_previous_editor();
  }
  else {
    return 2;
  }
  printf("PASS: %s\n", argv[1]);
  fflush(stdout);
  _Exit(0);
}
