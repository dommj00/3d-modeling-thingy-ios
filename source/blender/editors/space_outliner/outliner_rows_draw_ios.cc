/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spoutliner
 *
 * iPad look of the rows, see `outliner_rows_draw_ios.hh`. The sizes are in `outliner_rows_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>

#  include "BLI_rect.hh"

#  include "BKE_context.hh"

#  include "BLT_translation.hh"

#  include "DNA_outliner_types.h"
#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"

#  include "GPU_state.hh"

#  include "RNA_access.hh"

#  include "UI_interface.hh"
#  include "UI_interface_c.hh"
#  include "UI_interface_icons.hh"
#  include "UI_interface_layout.hh"
#  include "UI_view2d.hh"

#  include "WM_types.hh"

#  include "outliner_intern.hh"
#  include "outliner_rows_draw_ios.hh"
#  include "tree/tree_iterator.hh"

namespace blender::ed::outliner {

const uchar *row_highlight_color_ios(const TreeStoreElem *tselem)
{
  static const uchar white[4] = {255, 255, 255, 255};
  return ((tselem->flag & TSE_ACTIVE) && (tselem->flag & TSE_SELECTED)) ? white : nullptr;
}

int outliner_column_width_ios(const SpaceOutliner *space_outliner)
{
  /* These modes keep a fixed place for their single column. */
  const bool is_single = ELEM(space_outliner->outlinevis, SO_ID_ORPHANS, SO_LIBRARIES);
  return column_width_ios(space_outliner->runtime->region_width_ios,
                          is_single ? 1 : outliner_right_columns_num(space_outliner),
                          int(OUTLINER_SCROLLBAR_SPACE),
                          UI_UNIT_X,
                          UI_SCALE_FAC);
}

/** Distance from the right edge of the list to the right edge of the button. */
static int row_menu_button_offset(const SpaceOutliner *space_outliner)
{
  if (space_outliner->outlinevis == SO_LIBRARIES) {
    return int(OL_TOG_USER_BUTS_USERS(outliner_column_width(space_outliner)));
  }
  return int(std::max(outliner_right_columns_width(space_outliner), float(OUTLINER_SCROLLBAR_SPACE)));
}

int row_menu_button_width_ios(const TreeElement *te)
{
  const TreeStoreElem *tselem = TREESTORE(te);
  if (!row_highlight_color_ios(tselem) || (tselem->flag & TSE_TEXTBUT) ||
      !outliner_item_has_menu_ios(te))
  {
    return 0;
  }
  return units_to_pixels_ios(MENU_BUTTON_WIDTH_UNITS_IOS, UI_SCALE_FAC);
}

void row_menu_button_clip_ios(const ARegion *region, const SpaceOutliner *space_outliner)
{
  const int width = BLI_rcti_size_x(&region->v2d.mask) + 1 -
                    row_menu_button_offset(space_outliner) -
                    units_to_pixels_ios(MENU_BUTTON_WIDTH_UNITS_IOS, UI_SCALE_FAC);
  GPU_scissor(0, 0, std::max(width, 0), region->winy);
}

/** Acts on the row that has the button, wherever the finger is. */
static void row_menu_button_fn(bContext *C, void *tselem_v, void * /*arg2*/)
{
  SpaceOutliner *space_outliner = CTX_wm_space_outliner(C);
  ARegion *region = CTX_wm_region(C);
  if (space_outliner == nullptr || region == nullptr) {
    return;
  }
  if (TreeElement *te = outliner_find_tree_element(&space_outliner->runtime->tree,
                                                   static_cast<TreeStoreElem *>(tselem_v)))
  {
    outliner_item_menu_ios(C, region, space_outliner, te);
  }
}

void row_menu_button_draw_ios(ui::Block *block,
                              const ARegion *region,
                              SpaceOutliner *space_outliner)
{
  const int right = int(region->v2d.cur.xmax) - row_menu_button_offset(space_outliner);
  tree_iterator::all_open(*space_outliner, [&](TreeElement *te) {
    if (!outliner_is_element_in_view(te, &region->v2d)) {
      return;
    }
    const int width = row_menu_button_width_ios(te);
    if (width == 0) {
      return;
    }
    TreeStoreElem *tselem = TREESTORE(te);
    ui::Button *but = uiDefIconBut(block,
                                   ui::ButtonType::But,
                                   ICON_THREE_DOTS,
                                   right - width,
                                   te->ys,
                                   width,
                                   OL_ROW_HEIGHT,
                                   nullptr,
                                   0.0,
                                   0.0,
                                   TIP_("Open the menu of this item"));
    button_func_set(but, row_menu_button_fn, tselem, nullptr);
    button_color_set(but, row_highlight_color_ios(tselem));
    /* Opening a menu changes nothing, its entries handle their own undo. */
    button_flag_disable(but, ui::BUT_UNDO);
  });
}

void outliner_item_menu_rename_ios(ui::Layout &layout)
{
  PointerRNA ptr = layout.op("OUTLINER_OT_item_rename", IFACE_("Rename"), ICON_NONE);
  RNA_boolean_set(&ptr, "use_active", true);
  layout.separator();
}

}  // namespace blender::ed::outliner

#endif /* OS_IOS */
