/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Buttons of the toolbar on the iPad, and of the lists beside it.
 */

#include "interface_tool_ios.hh"

#if OS_IOS

#  include <cstring>

#  include "BLI_math_vector_c.hh"
#  include "BLI_rect.hh"
#  include "BLI_string.hh"

#  include "BLF_api.hh"

#  include "ED_toolbar_ios.hh"

#  include "GPU_state.hh"

#  include "UI_interface_icons.hh"

#  include "WM_types.hh"

#  include "interface_dropdown_button_ios.hh"
#  include "interface_intern.hh"
#  include "interface_text_ios.hh"

namespace blender::ui {

using namespace tool_ios;

bool tool_list_fit_ios(Block *block)
{
  if (!(block->flag & BLOCK_POPUP_HOLD) || block->buttons_ptrs.is_empty()) {
    return false;
  }
  const float unit = UI_SCALE_FAC / toolbar_ios::SCREEN_POINTS;
  Button *first = nullptr;
  Button *last = nullptr;
  for (Button &but : block->buttons()) {
    but.rect.xmin = 0.0f;
    but.rect.xmax = int(toolbar_ios::BUTTON_WIDTH * unit);
    if (but.type != ButtonType::Sepr) {
      first = first ? first : &but;
      last = &but;
    }
  }
  /* The layout leaves room above and below, the border takes its place. */
  if (first) {
    for (Button &but : block->buttons()) {
      if (but.type == ButtonType::Sepr && but.rect.ymin >= first->rect.ymax) {
        but.rect.ymin = but.rect.ymax = first->rect.ymax;
      }
      else if (but.type == ButtonType::Sepr && but.rect.ymax <= last->rect.ymin) {
        but.rect.ymin = but.rect.ymax = last->rect.ymin;
      }
    }
  }
  block->bounds = int(TOOL_LIST_BORDER * unit);
  block->minbounds = 0;
  return true;
}

bool tool_is_action_ios(const Button *but)
{
  return but->optype && STRPREFIX(but->optype->idname, "VIEW3D_OT_ios_tool_");
}

/** The yellow and red that the icons of tools have, for icons that are only a shape. */
static void icon_color(const BIFIconID icon, uchar color[4])
{
  if (ELEM(icon, ICON_IOS_DUPLICATE, ICON_IOS_MIRROR)) {
    const uchar yellow[3] = {240, 211, 100};
    copy_v3_v3_uchar(color, yellow);
  }
  else if (icon == ICON_IOS_TRASH) {
    const uchar red[3] = {245, 142, 142};
    copy_v3_v3_uchar(color, red);
  }
}

void tool_stacked_draw_ios(Button *but,
                           const uiFontStyle *fstyle,
                           const rcti *rect,
                           const uchar color[4],
                           void (*icon_draw)(const Button *but,
                                             BIFIconID icon,
                                             float alpha,
                                             const rcti *rect,
                                             const uchar mono_color[4]))
{
  const float point = UI_SCALE_FAC / (text_ios::SCREEN_POINTS * but->block->aspect);

  uiFontStyle style = *fstyle;
  fontstyle_set(&style);
  const Name name = fit_name(
      std::string_view(but->drawstr.c_str(), but->drawstr.size()),
      float(BLI_rcti_size_x(rect)) - 2.0f * NAME_MARGIN * point,
      [&](const std::string &text) {
        return BLF_width(style.uifont_id, text.c_str(), text.size());
      });
  const Stack place = stack(float(BLI_rcti_size_y(rect)), name.lines_num, point);

  /* Tool icons draw at twice the size, growing to the right of their origin. */
  const BIFIconID icon = button_icon(but);
  const bool is_tool_icon = icon >= BIFICONID_LAST_STATIC;
  const float icon_size = but->is_sidebar_tab_ios ? SIDEBAR_ICON_SIZE : ICON_SIZE;
  const float icon_scale = icon_size / text_ios::SCREEN_POINTS /
                           float(is_tool_icon ? ICON_DEFAULT_HEIGHT_TOOLBAR : ICON_DEFAULT_HEIGHT);
  rcti icon_rect = *rect;
  icon_rect.ymin = rect->ymin + int(place.icon_ymin + (ICON_SIZE - icon_size) * point / 2.0f);
  icon_rect.ymax = icon_rect.ymin + int(icon_size * point);
  if (is_tool_icon) {
    BLI_rcti_translate(&icon_rect, -int(icon_size * point / 4.0f), 0);
  }
  uchar shape_color[4];
  copy_v4_v4_uchar(shape_color, color);
  icon_color(icon, shape_color);
  const float scale_prev = but->icon_scale;
  const int drawflag_prev = but->drawflag;
  but->icon_scale = icon_scale;
  but->drawflag &= ~(BUT_TEXT_LEFT | BUT_TEXT_RIGHT | BUT_ICON_LEFT);
  icon_draw(but, icon, float(color[3]) / 255.0f, &icon_rect, shape_color);
  but->icon_scale = scale_prev;
  but->drawflag = drawflag_prev;

  style.points *= name.scale;
  FontStyleDrawParams params{};
  params.align = UI_STYLE_TEXT_CENTER;
  for (int i = 0; i < name.lines_num; i++) {
    rcti line = *rect;
    line.ymax = rect->ymin + int(place.name_ymax - float(i) * LINE_HEIGHT * point);
    line.ymin = line.ymax - int(LINE_HEIGHT * point);
    fontstyle_draw(&style, &line, name.lines[i].c_str(), name.lines[i].size() + 1, color, &params);
  }

  if (dropdown_has_tick_ios(but)) {
    const float size = TICK_SIZE * point;
    GPU_blend(GPU_BLEND_ALPHA);
    icon_draw_ex(float(rect->xmax) - size - 2.0f * point,
                 float(rect->ymax) - size - 2.0f * point,
                 ICON_CHECKMARK,
                 float(ICON_DEFAULT_HEIGHT) / size,
                 1.0f,
                 0.0f,
                 color,
                 false,
                 UI_NO_ICON_OVERLAY_TEXT);
    GPU_blend(GPU_BLEND_NONE);
  }
}

}  // namespace blender::ui

#endif /* OS_IOS */
