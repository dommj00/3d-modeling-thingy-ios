/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * iPad tab tiles, see `UI_tabs_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>
#  include <cstdlib>

#  include "BLI_rect.hh"

#  include "BKE_context.hh"
#  include "BKE_screen.hh"

#  include "DNA_screen_types.h"
#  include "DNA_userdef_types.h"

#  include "RNA_access.hh"

#  include "ED_screen.hh"

#  include "UI_interface_layout.hh"
#  include "UI_tabs_ios.hh"
#  include "UI_view2d.hh"

#  include "WM_types.hh"

#  include "interface_intern.hh"
#  include "interface_tabs_ios.hh"

namespace blender::ui {

/**
 * Movement after which a press is a swipe, in interface units. About 12 points, so a tap with an
 * unsteady finger still counts as a tap.
 */
constexpr float SWIPE_THRESHOLD = 10.0f;

float tab_tile_text_scale_ios(const Button *but)
{
  return but->tab_tile_text_scale_ios;
}

int tab_tile_name_width_ios(const std::string &name)
{
  return fontstyle_string_width_with_block_aspect(&style_get()->widget, name, 1.0f);
}

/** After the list of tabs changed, keep a pressed tile with its own tab. */
static bool tab_tile_is_same(const Button *a, const Button *b)
{
  return a->rnaprop == b->rnaprop && a->rnapoin.data == b->rnapoin.data &&
         a->hardmax == b->hardmax;
}

static void tab_tile_init(Button *but, const TabTile &tile, const float text_scale)
{
  BLI_rctf_rcti_copy(&but->rect, &tile.rect);
  but->tab_tile_text_scale_ios = text_scale;
  if (!tile.full_name.empty()) {
    but->tip_quick_func = [full_name = tile.full_name](const Button *) { return full_name; };
  }
  if (tile.dimmed) {
    but->flag |= BUT_INACTIVE;
  }
}

void tab_tiles_block_ios(const bContext *C,
                         ARegion *region,
                         PointerRNA *ptr,
                         PropertyRNA *prop,
                         const Span<TabTile> tiles,
                         const float text_scale,
                         const char *popover_panel,
                         const TabTile &popover_tile)
{
  Block *block = block_begin(C, region, "tab_tiles_ios", EmbossType::Emboss);

  for (const TabTile &tile : tiles) {
    Button *but = uiDefIconTextButR_prop(block,
                                         ButtonType::Row,
                                         tile.icon,
                                         tile.name,
                                         tile.rect.xmin,
                                         tile.rect.ymin,
                                         BLI_rcti_size_x(&tile.rect),
                                         BLI_rcti_size_y(&tile.rect),
                                         ptr,
                                         prop,
                                         -1,
                                         0,
                                         tile.value,
                                         std::nullopt);
    button_func_identity_compare_set(but, tab_tile_is_same);
    tab_tile_init(but, tile, text_scale);
  }

  /* The layout is only used to create the popover button, its place is set here. */
  const int64_t buttons_num = block->buttons_ptrs.size();
  Layout &layout = block_layout(block,
                                LayoutDirection::Vertical,
                                LayoutType::Panel,
                                popover_tile.rect.xmin,
                                popover_tile.rect.ymax,
                                BLI_rcti_size_x(&popover_tile.rect),
                                0,
                                0,
                                style_get_dpi());
  /* Beside the tile: the menu is too tall to fit above or below it on most screens, and hiding
   * tabs in the menu moves the tile up or down. */
  layout.popover(
      C, popover_panel, popover_tile.name, popover_tile.icon, PopupAttachDirection::Horizontal);
  block_layout_resolve(block);
  if (block->buttons_ptrs.size() > buttons_num) {
    tab_tile_init(block->buttons_ptrs.last().get(), popover_tile, text_scale);
  }

  block_end(C, block);
}

void tab_title_ios(Layout &above, Layout &beside, const char *name)
{
  Block *block = above.block();
  float used_width = 0.0f;
  for (const Button &but : block->buttons()) {
    used_width += BLI_rctf_size_x(&but.rect);
  }
  const float scale = role_scale(text_ios::Role::SectionTitle);
  /* Bold letters are a bit wider. The pin is on the right. */
  const float title_width = tab_tile_name_width_ios(name) * scale * 1.1f + 0.75f * UI_UNIT_X;
  const float available = block->panel ? block->panel->sizex : 0.0f;
  Layout &layout = used_width + title_width + 2.5f * UI_UNIT_X <= available ? beside : above;

  layout.label(name, ICON_NONE);
  Button *but = block->buttons_ptrs.last().get();
  but->text_role_ios = text_ios::Role::SectionTitle;
  BLI_rctf_resize_x(&but->rect, title_width);
}

void tab_title_button_ios(
    Block *block, const char *name, const int x, const int y, const int width, const int height)
{
  Button *but = uiDefBut(
      block, ButtonType::Label, name, x, y, width, height, nullptr, 0.0f, 0.0f, "");
  but->text_role_ios = text_ios::Role::SectionTitle;
  but->drawflag |= BUT_TEXT_LEFT;
}

void button_sidebar_tab_set_ios(Button *but)
{
  but->is_sidebar_tab_ios = true;
  but->text_role_ios = text_ios::Role::Tool;
}

bool tab_tile_swipe_ios(const bContext *C,
                        ARegion *region,
                        Button *but,
                        const wmEvent *event,
                        bool *is_swipe,
                        int *last_y)
{
  if (!*is_swipe) {
    const int movement = std::max(std::abs(event->xy[0] - event->prev_press_xy[0]),
                                  std::abs(event->xy[1] - event->prev_press_xy[1]));
    if (movement <= SWIPE_THRESHOLD * UI_SCALE_FAC) {
      return false;
    }
    *is_swipe = true;
    *last_y = event->xy[1];
    /* Don't show the tile as pressed anymore. */
    but->flag &= ~UI_HOVER;
  }

  /* The tiles follow the finger. The view is kept within the tiles by its own limits. */
  View2D *v2d = &region->v2d;
  const float delta = *last_y - event->xy[1];
  *last_y = event->xy[1];
  v2d->cur.ymin += delta;
  v2d->cur.ymax += delta;
  view2d_curRect_changed(C, v2d);
  ED_region_tag_redraw_no_rebuild(region);
  return true;
}

}  // namespace blender::ui

#endif /* OS_IOS */
