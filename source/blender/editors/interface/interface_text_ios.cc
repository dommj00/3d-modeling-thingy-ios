/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * What the text of a button is for on the iPad, see `interface_text_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include "BLI_math_vector_c.hh"
#  include "BLI_rect.hh"

#  include "BLF_api.hh"

#  include "UI_interface_layout.hh"
#  include "UI_resources.hh"

#  include "interface_intern.hh"
#  include "interface_tabs_ios.hh"
#  include "interface_text_button_ios.hh"
#  include "interface_tool_ios.hh"

namespace blender::ui {

using text_ios::Role;

static Role button_text_role(const Button *but, const rcti *rect)
{
  if (but->text_role_ios != Role::Normal) {
    return but->text_role_ios;
  }
  if (rect && tool_is_stacked_ios(but, rect)) {
    return Role::Tool;
  }
  if (ELEM(but->type,
           ButtonType::Num,
           ButtonType::NumSlider,
           ButtonType::Text,
           ButtonType::SearchMenu))
  {
    return Role::Value;
  }
  /* Names of settings are the only labels on the right of their space. */
  if (but->type == ButtonType::Label && (but->drawflag & BUT_TEXT_RIGHT) &&
      but->icon == ICON_NONE)
  {
    return Role::SettingName;
  }
  if (but->block->is_dropdown_ios) {
    return but->type == ButtonType::Label ? Role::MenuTitle : Role::MenuRow;
  }
  return but->block->is_statusbar_ios ? Role::StatusBar : Role::Normal;
}

float button_text_scale_ios(const Button *but)
{
  return role_scale(button_text_role(but, nullptr));
}

float dropdown_text_scale_ios(const Block *block)
{
  return block->is_dropdown_ios ? role_scale(Role::MenuRow) : 1.0f;
}

void button_text_style_ios(const Button *but, const rcti *rect, uiFontStyle *fstyle)
{
  const Role role = button_text_role(but, rect);
  if (role_is_bold(role)) {
    fstyle->character_weight = 700;
  }
  if (tab_tile_is_ios(but)) {
    /* Already the largest size that fits, the same for all tiles. */
    fstyle->points *= tab_tile_text_scale_ios(but);
    return;
  }
  fstyle->points *= role_scale(role);
}

void button_text_fit_ios(const Button *but,
                         const rcti *button_rect,
                         int available,
                         const int margin,
                         uiFontStyle *fstyle)
{
  if (but->editstr || but->drawstr.empty() || tab_tile_is_ios(but)) {
    return;
  }
  /* These use all of their space, see `text_clip_middle()`. */
  if (!ELEM(but->type, ButtonType::Label, ButtonType::Menu, ButtonType::Popover)) {
    available -= margin;
  }
  fontstyle_set(fstyle);
  const float width = BLF_width(fstyle->uifont_id, but->drawstr.c_str(), but->drawstr.size());
  fstyle->points *= text_ios::fit_factor(button_text_role(but, button_rect), width, available);
}

void button_text_color_ios(const Button *but, uchar color[4])
{
  /* Red for errors and other colors with a meaning stay. */
  if (role_is_secondary(button_text_role(but, nullptr)) && !(but->flag & BUT_REDALERT)) {
    copy_v3_v3_uchar(color, theme::theme_get()->tui.wcol_menu_back.text);
  }
}

void placeholder_color_ios(uchar color[4])
{
  const uchar alpha = color[3];
  copy_v3_v3_uchar(color, theme::theme_get()->tui.wcol_menu_back.text);
  color[3] = alpha;
}

void button_text_role_set_ios(Button *but, const Role role)
{
  but->text_role_ios = role;
}

}  // namespace blender::ui

#endif /* OS_IOS */
