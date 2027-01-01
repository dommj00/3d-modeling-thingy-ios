/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * iPad header titles, see `UI_header_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include "BLI_string.hh"

#  include "BKE_screen.hh"

#  include "UI_header_ios.hh"
#  include "UI_interface_c.hh"

#  include "interface_intern.hh"

namespace blender::ui {

void header_title_button_ios(Block *block, const char *menu_idname)
{
  for (Button &but : block->buttons()) {
    const MenuType *menu_type = button_menutype_get(&but);
    if (menu_type && STREQ(menu_type->idname, menu_idname)) {
      if (but.type == ButtonType::Pulldown) {
        button_type_set_menu_from_pulldown(&but);
      }
      but.text_role_ios = text_ios::Role::PanelTitle;
    }
  }
}

}  // namespace blender::ui

#endif /* OS_IOS */
