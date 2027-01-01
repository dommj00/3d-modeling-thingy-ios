/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 *
 * iPad: the top bar is a single bar of icons, that also has what is in the header of the 3D
 * viewport. The viewport it works on is chosen by the rules in `BKE_view_target_ios.hh`, what is
 * in the bar by `space_topbar_ios.py`.
 *
 * On other platforms the hooks do nothing.
 */

#pragma once

#include "BLI_build_config.hh"

#include "BKE_screen.hh"

#include "DNA_screen_types.h"

namespace blender {

struct bContext;
struct wmEvent;
struct wmWindow;

#if OS_IOS

/** False in windows without a top bar: there the viewport has its own header. */
bool ED_icon_bar_is_used_ios(const wmWindow *win);
/** Height of the bar, in the units of #ScrGlobalAreaData.cur_fixed_height. */
short ED_icon_bar_size_ios();
/** Height in pixels for placing a region of the bar, zero for regions of other areas. */
int ED_icon_bar_region_height_ios(const ScrArea *area);
void ED_icon_bar_region_layout_ios(const bContext *C, ARegion *region);
void ED_icon_bar_region_listener_ios(const wmRegionListenerParams *params);
/** The right part has messages and jobs, for when the status bar is hidden. */
bool ED_icon_bar_region_poll_ios(const RegionPollParams *params);
/** After an undo step was added: undo may have been dimmed. */
void ED_icon_bar_undo_pushed_ios();

/** The bar at the bottom: an app setting, hidden unless turned on. Files are not changed. */
bool ED_statusbar_shown_ios();
void ED_statusbar_set_shown_ios(bool shown);

/** Poll of the viewport's header: it isn't there when the bar has everything. */
bool ED_view3d_header_poll_ios(const RegionPollParams *params);
/** Poll success of the row below: buttons of the mode stay when the tool settings are hidden. */
void ED_view3d_tool_header_polled_ios(const bContext *C, ARegion *region);
/** #ARegion.flag, without #RGN_FLAG_HIDDEN for that row. */
inline int ED_region_flag_ios(const ARegion *region)
{
  return region->runtime->is_kept_ios ? region->flag & ~RGN_FLAG_HIDDEN : region->flag;
}

/** Call for events that no menu or tool used: touching a viewport makes the bar work on it. */
void ED_view_target_event_ios(bContext *C, wmWindow *win, const wmEvent *event);
/** With more than one viewport, a line around the one that the bar works on. */
void ED_view_target_outline_draw_ios(const bContext *C, const ARegion *region);

#else

inline int ED_region_flag_ios(const ARegion *region)
{
  return region->flag;
}
inline void ED_icon_bar_undo_pushed_ios() {}
inline void ED_view_target_event_ios(bContext * /*C*/,
                                     wmWindow * /*win*/,
                                     const wmEvent * /*event*/)
{
}
inline void ED_view_target_outline_draw_ios(const bContext * /*C*/, const ARegion * /*region*/) {}

#endif

}  // namespace blender
