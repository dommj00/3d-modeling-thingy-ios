/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 *
 * The sidebar of the 3D view on the iPad: a small bar of tabs beside the toolbar, and beside it a
 * bar with the settings of the open tab. Both are one region, the space around them belongs to the
 * view. Hooks do nothing on other platforms.
 *
 * Whether only the tabs are shown is kept in the region's runtime data, never in the file. What is
 * saved in the region stays as it is until the user changes the width on the iPad.
 */

#pragma once

#include <algorithm>

#include "BLI_build_config.hh"

#include "DNA_vec_types.h"

#include "ED_toolbar_ios.hh"

namespace blender {

struct ARegion;
struct ScrArea;
struct bContext;
struct AZone;

namespace sidebar_ios {

/** Sizes in points on the screen. */
constexpr float TABS_WIDTH = 64.0f;
constexpr float TAB_WIDTH = 56.0f;
constexpr float TAB_HEIGHT = 52.0f;
constexpr float TAB_GAP = 2.0f;
constexpr float HIDE_HEIGHT = 36.0f;
constexpr float PADDING = 4.0f;
constexpr float PANEL_WIDTH = 288.0f;
/** The narrowest the bar with the settings can be made, and ever is laid out. */
constexpr float PANEL_MIN_WIDTH = 220.0f;
constexpr float BARS_GAP = 6.0f;
constexpr float TOOLBAR_GAP = 6.0f;
constexpr float TITLE_HEIGHT = 39.0f;
constexpr float BOTTOM_MARGIN = 8.0f;
constexpr float ARROW_WIDTH = 28.0f;
constexpr float ARROW_HEIGHT = 44.0f;
/** Below the headers, as far as in the design. */
constexpr float ARROW_TOP = 20.0f;

/** Pixels per point, from #UI_SCALE_FAC. */
constexpr float pixels_per_point(const float ui_scale)
{
  return ui_scale / toolbar_ios::SCREEN_POINTS;
}

inline int tabs_height(const int tabs_num, const float point)
{
  return int((2.0f * PADDING + float(tabs_num) * (TAB_HEIGHT + TAB_GAP) + HIDE_HEIGHT) * point);
}

inline int tabs_width(const float point)
{
  return int(TABS_WIDTH * point);
}

/** From the bar of tabs to the far side of the bar with the settings. */
inline int margin(const float point)
{
  return int((BARS_GAP + TABS_WIDTH) * point);
}

inline int open_width(const float point)
{
  return int(PANEL_WIDTH * point) + margin(point);
}

inline int open_min_width(const float point)
{
  return int(PANEL_MIN_WIDTH * point) + margin(point);
}

struct Bars {
  rcti tabs = {};
  rcti panel = {};
  bool has_panel = false;
};

/** The two bars in the region, from its bottom left. Both start at its top. */
inline Bars bars(const int winx,
                 const int winy,
                 const bool is_right,
                 const bool tabs_only,
                 const int tabs_h,
                 const int open_h,
                 const float point)
{
  Bars result;
  const int tabs_w = tabs_only ? winx : std::min(tabs_width(point), winx);
  result.tabs.xmin = is_right ? winx - tabs_w : 0;
  result.tabs.xmax = result.tabs.xmin + tabs_w - 1;
  result.tabs.ymax = winy - 1;
  result.tabs.ymin = std::max(winy - tabs_h, 0);
  result.has_panel = !tabs_only && winx > margin(point);
  if (result.has_panel) {
    result.panel.xmin = is_right ? 0 : margin(point);
    result.panel.xmax = result.panel.xmin + winx - margin(point) - 1;
    result.panel.ymax = winy - 1;
    result.panel.ymin = open_h > 0 ? std::max(winy - open_h, 0) : 0;
  }
  return result;
}

inline bool inside(const rcti &rect, const int x, const int y)
{
  return x >= rect.xmin && x <= rect.xmax && y >= rect.ymin && y <= rect.ymax;
}

/** Whether a point of the region is on one of the bars, and not beside or below them. */
inline bool contains(const Bars &bars, const int x, const int y)
{
  return inside(bars.tabs, x, y) || (bars.has_panel && inside(bars.panel, x, y));
}

}  // namespace sidebar_ios

#if OS_IOS

/** Whether this is the sidebar with two bars. Known once the region was placed. */
bool ED_sidebar_is_bars_ios(const ARegion *region);
bool ED_sidebar_tabs_only_ios(const ARegion *region);
/** Whether this region becomes the sidebar with two bars, also before it was placed. */
bool ED_sidebar_of_view_ios(const ScrArea *area, const ARegion *region);
void ED_sidebar_tabs_only_set_ios(ARegion *region, bool tabs_only);
/** In pixels, from what is saved. */
int ED_sidebar_width_ios(const ScrArea *area, const ARegion *region, int prefsizex);
/** Gives the space around the bars back, and keeps the gap to the toolbar. */
void ED_sidebar_place_ios(const ScrArea *area,
                          ARegion *region,
                          int alignment,
                          rcti *overlap_remainder,
                          bool is_hidden);
/**
 * Whether the arrow or edge of this region only shows it: the sidebar while hidden or with only
 * its tabs. The bar is only ever hidden, the tabs, or open, so there is nothing to size then.
 */
bool ED_sidebar_zone_only_shows_ios(const ScrArea *area, const ARegion *region);
/** Before the user drags its edge: start with the width that is shown, and keep the result. */
void ED_sidebar_resize_begin_ios(ARegion *region);
/** While the edge is dragged: open, and never too narrow for the sections. */
void ED_sidebar_resize_width_ios(ARegion *region);
/** The sidebar was shown again, by its arrow or the View menu: with only the tabs. */
void ED_sidebar_shown_ios(const ScrArea *area, ARegion *region);
/** What the sidebar covers for other things in the editor, up to the toolbar. */
void ED_sidebar_covered_rect_ios(const ARegion *region, rcti *rect);
/** Whether a point of the window is on one of the bars. */
bool ED_sidebar_contains_ios(const ARegion *region, const int xy[2]);
/** The bar of tabs, in window coordinates. */
rcti ED_sidebar_tabs_rect_ios(const ARegion *region);
/** Room for the tabs, taken from the width of the region when laying out the settings. */
int ED_sidebar_margin_ios(const ARegion *region, int margin);
/** Where the first section starts, below the name of the tab. */
int ED_sidebar_top_ios(const ARegion *region, int top);
/** After the layout: the heights of the bars. \param panels_y: Lowest point of the sections. */
void ED_sidebar_layout_done_ios(const bContext *C, ARegion *region, int panels_y);
/** \return false if this is not the sidebar with two bars. */
bool ED_sidebar_background_ios(const bContext *C, const ARegion *region);
bool ED_sidebar_tabs_draw_ios(const bContext *C, ARegion *region, const char *category_id_active);
/** Whether a point is on the tabs or the name of the open tab, which cover the sections. */
bool ED_sidebar_covers_sections_ios(const ARegion *region, const int xy[2]);
/** Whether a point of the window is on the bar of tabs. */
bool ED_sidebar_on_tabs_ios(const ARegion *region, const int xy[2]);
/** Whether the tabs don't all fit, so a finger on them scrolls. */
bool ED_sidebar_tabs_can_scroll_ios(const ARegion *region, const int xy[2]);
void ED_sidebar_tabs_scroll_ios(ARegion *region, int pixels);
/** The small arrow that shows the hidden sidebar. \return false if this is not the 3D view. */
bool ED_sidebar_arrow_ios(const ScrArea *area, const ARegion *region, AZone *az);
bool ED_sidebar_arrow_draw_ios(const ScrArea *area, const ARegion *region, const AZone *az);
/** How much the view gizmo moves left to stay clear of the arrow, in pixels. */
int ED_sidebar_gizmo_room_ios(const ScrArea *area);
/** The tab to show in place of one that is hidden, or null. */
const char *ED_sidebar_category_ios(const ARegion *region);
/** Whether a tab is hidden, for example Animation in Character Mode. */
bool ED_sidebar_category_hidden_ios(const char *category);

#endif

}  // namespace blender
