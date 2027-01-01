/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * The icons in the iPad's top bar, see `UI_icon_bar_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include "BLI_rect.hh"

#  include "BKE_screen.hh"
#  include "BKE_theme_ios.hh"

#  include "DNA_screen_types.h"
#  include "DNA_userdef_types.h"

#  include "GPU_state.hh"

#  include "UI_icon_bar_ios.hh"
#  include "UI_interface_icons.hh"

#  include "interface_icon_bar_ios.hh"
#  include "interface_intern.hh"
#  include "interface_text_ios.hh"

namespace blender::ui {

using namespace icon_bar_ios;

/** Pixels in a point on the screen. */
static float point_size()
{
  return UI_SCALE_FAC / text_ios::SCREEN_POINTS;
}

static SlotType slot_type(const Button &but)
{
  if (ELEM(but.type, ButtonType::Sepr, ButtonType::SeprLine, ButtonType::SeprSpacer)) {
    return SlotType::Line;
  }
  const bool is_icon = (but.flag & UI_HAS_ICON) && but.drawstr.empty() &&
                       but.type != ButtonType::Label;
  return is_icon ? SlotType::Icon : SlotType::Other;
}

int icon_bar_place_ios(ARegion *region)
{
  const float point = point_size();
  int width = 0;
  for (Block &block : region->runtime->uiblocks) {
    std::vector<Slot> items;
    for (const Button &but : block.buttons()) {
      items.push_back({slot_type(but), int(BLI_rctf_size_x(&but.rect))});
    }
    width = std::max(width, place(items, region->winx, point));

    const float center = region->winy / 2.0f;
    int i = 0;
    for (Button &but : block.buttons()) {
      const Slot &item = items[i++];
      but.rect.xmin = item.xmin;
      but.rect.xmax = item.xmin + item.width;
      but.is_icon_bar_ios = item.type == SlotType::Icon;
      if (item.type != SlotType::Other) {
        const float height = (item.type == SlotType::Icon ? SLOT_HEIGHT : ICON_SIZE) * point;
        but.rect.ymin = center - height / 2.0f;
        but.rect.ymax = center + height / 2.0f;
      }
    }
    /* Needed to find what is below a finger. */
    block.rect.xmin = 0.0f;
    block.rect.xmax = width;
    block.rect.ymin = 0.0f;
    block.rect.ymax = region->winy;
  }
  return width;
}

bool icon_bar_button_draw_ios(const Button *but, const rcti *rect)
{
  if (!but->is_icon_bar_ios) {
    return false;
  }
  const float point = point_size();
  const bool is_open = (but->flag & (UI_SELECT | UI_SELECT_DRAW)) ||
                       button_has_open_menu_ios(but);
  const uiWidgetColors &colors = theme::theme_get()->tui.wcol_pulldown;

  GPU_blend(GPU_BLEND_ALPHA);
  if (is_open) {
    rctf back;
    BLI_rctf_rcti_copy(&back, rect);
    BLI_rctf_pad(&back, -1.5f * point, 0.0f);
    const uint32_t rgb = bke::theme_ios::ACTIVE;
    const float color[4] = {((rgb >> 16) & 0xff) / 255.0f,
                            ((rgb >> 8) & 0xff) / 255.0f,
                            (rgb & 0xff) / 255.0f,
                            1.0f};
    draw_roundbox_corner_set(CNR_ALL);
    draw_roundbox_4fv(&back, true, 10.0f * point, color);
  }

  const float size = ICON_SIZE * point;
  const float alpha = (but->flag & (BUT_DISABLED | BUT_INACTIVE)) ? 0.35f : 1.0f;
  icon_draw_ex(int(BLI_rcti_cent_x_fl(rect) - size / 2.0f),
               int(BLI_rcti_cent_y_fl(rect) - size / 2.0f),
               but->icon,
               ICON_DEFAULT_HEIGHT / size,
               alpha,
               0.0f,
               is_open ? colors.text_sel : colors.text,
               false,
               nullptr);
  GPU_blend(GPU_BLEND_NONE);
  return true;
}

}  // namespace blender::ui

#endif /* OS_IOS */
