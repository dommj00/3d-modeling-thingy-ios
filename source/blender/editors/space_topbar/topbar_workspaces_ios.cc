/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup sptopbar
 *
 * iPad: the workspaces as entries of a menu, in the order of the tabs on other platforms.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include "BLI_listbase.hh"
#  include "BLI_string_utf8.hh"

#  include "BLT_translation.hh"

#  include "BKE_context.hh"
#  include "BKE_lib_id.hh"
#  include "BKE_main.hh"
#  include "BKE_screen.hh"

#  include "DNA_windowmanager_types.h"
#  include "DNA_workspace_types.h"

#  include "RNA_access.hh"
#  include "RNA_define.hh"

#  include "ED_screen.hh"

#  include "UI_interface_layout.hh"
#  include "UI_resources.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "topbar_workspaces_ios.hh"

namespace blender {

static wmOperatorStatus workspace_activate_exec(bContext *C, wmOperator *op)
{
  wmWindow *win = CTX_wm_window(C);
  const std::string name = RNA_string_get(op->ptr, "name");
  for (WorkSpace &workspace : CTX_data_main(C)->workspaces) {
    if (name == workspace.id.name + 2) {
      /* The same as a tab does, see `rna_Window_workspace_update`. */
      win->workspace_hook->temp_workspace_store = &workspace;
      WM_event_add_notifier(C, NC_SCREEN | ND_WORKSPACE_SET, &workspace);
      win->workspace_hook->temp_workspace_store = nullptr;
      return OPERATOR_FINISHED;
    }
  }
  return OPERATOR_CANCELLED;
}

static void WORKSPACE_OT_ios_activate(wmOperatorType *ot)
{
  ot->name = "Open Workspace";
  ot->description = "Show this workspace in the window";
  ot->idname = "WORKSPACE_OT_ios_activate";

  ot->exec = workspace_activate_exec;
  ot->poll = ED_operator_screenactive;
  ot->flag = OPTYPE_INTERNAL;

  RNA_def_string(ot->srna, "name", nullptr, MAX_ID_NAME - 2, "Name", "");
}

static void workspaces_menu_draw(const bContext *C, Menu *menu)
{
  const WorkSpace *active = CTX_wm_workspace(C);
  for (const ID *id : BKE_id_ordered_list(which_libbase(CTX_data_main(C), ID_WS))) {
    PointerRNA ptr = menu->layout->op("WORKSPACE_OT_ios_activate",
                                      id->name + 2,
                                      id == &active->id ? ICON_CHECKMARK : ICON_BLANK1);
    RNA_string_set(&ptr, "name", id->name + 2);
  }
}

void topbar_workspaces_operatortypes_ios()
{
  WM_operatortype_append(WORKSPACE_OT_ios_activate);
}

void topbar_workspaces_menu_register_ios()
{
  MenuType *mt = MEM_new_zeroed<MenuType>(__func__);
  STRNCPY_UTF8(mt->idname, "TOPBAR_MT_ios_workspaces");
  STRNCPY_UTF8(mt->label, N_("Workspaces"));
  STRNCPY_UTF8(mt->translation_context, BLT_I18NCONTEXT_DEFAULT_BPYRNA);
  mt->draw = workspaces_menu_draw;
  WM_menutype_add(mt);
}

}  // namespace blender

#endif /* OS_IOS */
