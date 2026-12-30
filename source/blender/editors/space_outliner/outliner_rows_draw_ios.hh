/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spoutliner
 *
 * Hooks for the iPad look of the rows: the solid active row and the three dots that open its menu.
 */

#pragma once

#include "BLI_build_config.hh"
#include "BLI_sys_types.hh"

#include "DNA_windowmanager_enums.h"

#include "outliner_rows_ios.hh"

namespace blender {

struct ARegion;
struct SpaceOutliner;
struct TreeStoreElem;
struct bContext;

namespace ui {
struct Block;
struct Layout;
}  // namespace ui

namespace ed::outliner {

struct TreeElement;

/** A hidden item stays readable on the solid background of the active row. */
constexpr float ROW_HIGHLIGHT_FADED_ALPHA_IOS = 0.85f;

#if OS_IOS

/** Color for the name and icon of the active row, null for all other rows. */
const uchar *row_highlight_color_ios(const TreeStoreElem *tselem);

int outliner_column_width_ios(const SpaceOutliner *space_outliner);

/** Zero for rows without the button. */
int row_menu_button_width_ios(const TreeElement *te);
/** Limit drawing to what is left of the button. */
void row_menu_button_clip_ios(const ARegion *region, const SpaceOutliner *space_outliner);
void row_menu_button_draw_ios(ui::Block *block,
                              const ARegion *region,
                              SpaceOutliner *space_outliner);

/* `outliner_tools.cc` */

bool outliner_item_has_menu_ios(const TreeElement *te);
/** Select `te` and open its menu, the same as the context menu operator. */
wmOperatorStatus outliner_item_menu_ios(bContext *C,
                                        ARegion *region,
                                        SpaceOutliner *space_outliner,
                                        TreeElement *te);

/** The first entry of the item menus that are made in C++. The others are in Python. */
void outliner_item_menu_rename_ios(ui::Layout &layout);

/* `outliner_header_ios.cc` */

void outliner_header_region_layout_ios(const bContext *C, ARegion *region);
void outliner_header_region_draw_ios(const bContext *C, ARegion *region);

#else

inline const uchar *row_highlight_color_ios(const TreeStoreElem * /*tselem*/)
{
  return nullptr;
}

#endif

}  // namespace ed::outliner
}  // namespace blender
