/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spbuttons
 *
 * iPad: the tabs of the Properties editor as a grid of tiles above the settings. The rules are in
 * `buttons_tabs_grid_ios.hh`. Without enough room the usual column of icons is used.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"
#  include "BLI_string.hh"

#  include "BKE_context.hh"
#  include "BKE_screen.hh"

#  include "BLT_translation.hh"

#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"

#  include "ED_buttons.hh"
#  include "ED_buttons_ios.hh"
#  include "ED_screen.hh"

#  include "MEM_guardedalloc.h"

#  include "RNA_access.hh"
#  include "RNA_prototypes.hh"

#  include "UI_interface_c.hh"
#  include "UI_interface_icons.hh"
#  include "UI_resources.hh"
#  include "UI_tabs_ios.hh"
#  include "UI_view2d.hh"

#  include "buttons_intern.hh"
#  include "buttons_tabs_grid_ios.hh"

namespace blender {

using namespace ed::buttons;

static const char *VISIBILITY_PANEL = "PROPERTIES_PT_visibility";

/** The translated name, except for the one name that is too long for a tile. */
static std::string tab_name(const int tab, const char *name)
{
  return (tab == BCONTEXT_COMPOSITOR) ? IFACE_("Compositor") : name;
}

static std::string visibility_name()
{
  return IFACE_("Visibility");
}

static PropertyRNA *tabs_property(SpaceProperties *sbuts, PointerRNA *r_ptr, ID *owner_id)
{
  *r_ptr = RNA_pointer_create_discrete(owner_id, RNA_SpaceProperties, sbuts);
  return RNA_struct_find_property(r_ptr, "context");
}

/**
 * Width of the longest name of all tabs, also the ones that aren't shown now. This way selecting
 * another object never switches between the grid and the column of icons.
 */
static int tabs_name_width_max(SpaceProperties *sbuts)
{
  PointerRNA ptr;
  PropertyRNA *prop = tabs_property(sbuts, &ptr, nullptr);
  const char *translation_context = RNA_property_translation_context(prop);

  const EnumPropertyItem *items = nullptr;
  int items_num = 0;
  bool free_items = false;
  RNA_property_enum_items_ex(nullptr, &ptr, prop, true, &items, &items_num, &free_items);

  int width = ui::tab_tile_name_width_ios(visibility_name());
  for (int i = 0; i < items_num; i++) {
    if (items[i].identifier[0] != '\0') {
      const char *name = CTX_IFACE_(translation_context, items[i].name);
      width = std::max(width, ui::tab_tile_name_width_ios(tab_name(items[i].value, name)));
    }
  }
  if (free_items) {
    MEM_delete(items);
  }
  return width;
}

static TabsGrid tabs_grid_calc_for_area(const ScrArea *area, SpaceProperties *sbuts)
{
  int tabs_num = 0;
  for (const eSpaceButtons_Context tab : ED_buttons_tabs_list(sbuts)) {
    tabs_num += (tab != BCONTEXT_SEPARATOR);
  }

  TabsGridInput input;
  input.area_width = BLI_rcti_size_x(&area->totrct) + 1;
  input.area_height = BLI_rcti_size_y(&area->totrct) + 1;
  input.header_height = ED_area_headersize();
  input.cells_num = tabs_num + 1;
  input.name_width = tabs_name_width_max(sbuts);
  input.ui_scale = UI_SCALE_FAC;
  input.was_grid = sbuts->runtime->tabs_grid_ios.use_grid;
  return tabs_grid_calc(input);
}

int ED_buttons_tabs_grid_height_ios(const ScrArea *area, const ARegion *region)
{
  if (area->spacetype != SPACE_PROPERTIES || region->regiontype != RGN_TYPE_NAV_BAR) {
    return 0;
  }
  SpaceProperties *sbuts = area->spacedata.first_as<SpaceProperties>();
  /* Fonts and styles don't exist yet while starting. */
  if (sbuts == nullptr || sbuts->spacetype != SPACE_PROPERTIES || sbuts->runtime == nullptr ||
      ui::style_get() == nullptr)
  {
    return 0;
  }
  const TabsGrid grid = tabs_grid_calc_for_area(area, sbuts);
  TabsGridState &state = sbuts->runtime->tabs_grid_ios;
  state.use_grid = grid.use_grid;
  state.region_height = grid.use_grid ? grid.region_height : 0;
  return state.region_height;
}

void buttons_tabs_region_layout_ios(const bContext *C, ARegion *region)
{
  ScrArea *area = CTX_wm_area(C);
  SpaceProperties *sbuts = CTX_wm_space_properties(C);
  /* Find out which tabs there are for the current selection. */
  buttons_context_compute(C, sbuts);

  const TabsGrid grid = tabs_grid_calc_for_area(area, sbuts);
  const TabsGridState &state = sbuts->runtime->tabs_grid_ios;
  const int region_height = grid.use_grid ? grid.region_height : 0;
  if (grid.use_grid == state.use_grid && region_height == state.region_height) {
    return;
  }

  /* The regions are placed again before anything is drawn. This also tags the settings below, so
   * they are laid out after this. They would be blank until the next redraw otherwise. */
  ED_area_tag_region_size_update(area, region);
}

/** Show the tiles from `scroll` pixels below the top. */
static void tabs_view_set(ARegion *region, const TabsGrid &grid, const int scroll)
{
  View2D *v2d = &region->v2d;
  v2d->tot = {0.0f, float(region->winx), float(-grid.content_height), 0.0f};
  v2d->cur.xmin = 0.0f;
  v2d->cur.xmax = region->winx;
  v2d->cur.ymax = -scroll;
  v2d->cur.ymin = v2d->cur.ymax - region->winy;
}

bool buttons_tabs_grid_draw_ios(const bContext *C, ARegion *region)
{
  SpaceProperties *sbuts = CTX_wm_space_properties(C);
  TabsGridState &state = sbuts->runtime->tabs_grid_ios;
  if (!state.use_grid) {
    return false;
  }
  const TabsGrid grid = tabs_grid_calc_for_area(CTX_wm_area(C), sbuts);
  if (!grid.use_grid) {
    return false;
  }

  /* The same list of tabs as everywhere else, with translated names and the current icons. */
  PointerRNA ptr;
  PropertyRNA *prop = tabs_property(sbuts, &ptr, &CTX_wm_screen(C)->id);
  const EnumPropertyItem *items = nullptr;
  int items_num = 0;
  bool free_items = false;
  RNA_property_enum_items_gettexted(
      const_cast<bContext *>(C), &ptr, prop, &items, &items_num, &free_items);

  Vector<int> tabs;
  for (int i = 0; i < items_num; i++) {
    tabs.append(items[i].identifier[0] != '\0' ? items[i].value : int(BCONTEXT_SEPARATOR));
  }
  const Vector<TabsGridCell> cells = tabs_grid_cells(tabs, BCONTEXT_SEPARATOR);

  const auto tile_rect = [&](const int cell) {
    const TabsGridTile tile = tabs_grid_tile(grid, cell);
    return rcti{tile.left, tile.right, -tile.bottom, -tile.top};
  };
  const bool is_searching = ED_buttons_search_string_length(sbuts) > 0;
  Vector<ui::TabTile> tiles;
  for (const int i : cells.index_range()) {
    const EnumPropertyItem &item = items[cells[i].list_index];
    ui::TabTile tile;
    tile.value = item.value;
    tile.icon = item.icon;
    tile.name = tab_name(item.value, item.name);
    if (tile.name != item.name) {
      tile.full_name = item.name;
    }
    tile.rect = tile_rect(i);
    tile.dimmed = is_searching && !ED_buttons_tab_has_search_result(sbuts, cells[i].list_index);
    tiles.append(std::move(tile));
  }
  if (free_items) {
    MEM_delete(items);
  }
  /* Always there, so tabs can be shown again when all of them are hidden. */
  ui::TabTile visibility_tile;
  visibility_tile.icon = ICON_HIDE_OFF;
  visibility_tile.name = visibility_name();
  visibility_tile.rect = tile_rect(cells.size());

  /* No scroll-bars and no zoom, the tiles are scrolled by dragging. The scroll-bars have to be off
   * before setting up the view, it would leave room for them otherwise. */
  View2D *v2d = &region->v2d;
  v2d->scroll &= ~(V2D_SCROLL_VERTICAL | V2D_SCROLL_HORIZONTAL);
  view2d_region_reinit(v2d, ui::V2D_COMMONVIEW_PANELS_UI, region->winx, region->winy);
  v2d->keepzoom |= V2D_LOCKZOOM_X | V2D_LOCKZOOM_Y;

  int scroll = tabs_grid_scroll_clamp(grid, region->winy, int(-v2d->cur.ymax));
  const int selected = tabs_grid_cell_find(cells, sbuts->mainb).value_or(-1);
  if (state.shown_tab != sbuts->mainb || state.shown_cell != selected ||
      state.shown_height != region->winy)
  {
    if (selected != -1) {
      scroll = tabs_grid_scroll_to_cell(grid, region->winy, scroll, selected);
    }
    state.shown_tab = sbuts->mainb;
    state.shown_cell = selected;
    state.shown_height = region->winy;
  }
  tabs_view_set(region, grid, scroll);

  ui::view2d_view_ortho(v2d);
  ui::tab_tiles_block_ios(
      C, region, &ptr, prop, tiles, grid.text_scale, VISIBILITY_PANEL, visibility_tile);
  ui::view2d_view_restore(C);

  /* The same background as the settings below, not the one of the column of icons. */
  ui::theme::bThemeState theme_state;
  ui::theme::theme_store(&theme_state);
  ui::theme::theme_set(SPACE_PROPERTIES, RGN_TYPE_WINDOW);
  ED_region_clear(C, region, TH_BACK);
  ui::theme::theme_restore(&theme_state);

  ui::view2d_view_ortho(v2d);
  ui::blocklist_draw(C, &region->runtime->uiblocks);
  ui::view2d_view_restore(C);

  /* Shade the edge where there is more to scroll to. */
  ED_region_draw_overflow_indication(CTX_wm_area(C), region, nullptr);
  return true;
}

void buttons_tab_title_ios(const bContext *C, ui::Layout &above, ui::Layout &beside)
{
  SpaceProperties *sbuts = CTX_wm_space_properties(C);
  PointerRNA ptr;
  PropertyRNA *prop = tabs_property(sbuts, &ptr, &CTX_wm_screen(C)->id);
  const char *name = nullptr;
  if (RNA_property_enum_name_gettexted(
          const_cast<bContext *>(C), &ptr, prop, sbuts->mainb, &name))
  {
    ui::tab_title_ios(above, beside, name);
  }
}

}  // namespace blender

#endif /* OS_IOS */
