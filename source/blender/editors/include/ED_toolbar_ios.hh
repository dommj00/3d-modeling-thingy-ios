/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 *
 * The toolbar on the iPad: a bar as high as its buttons, with rounded corners and a gap to the edge
 * of the editor. Hooks do nothing on other platforms.
 *
 * The bar is only shown with another size. What is saved in the region stays as it is until the
 * user changes the width on the iPad, so opening and saving a file changes nothing for others.
 */

#pragma once

#include <algorithm>
#include <climits>
#include <cmath>

#include "BLI_build_config.hh"

#include "DNA_screen_types.h"
#include "DNA_vec_types.h"

namespace blender {

struct ARegion;
struct ARegionType;
struct PanelType;
struct bContext;
struct ScrArea;

namespace toolbar_ios {

/** Sizes in points on the screen, at the default resolution scale. */
constexpr float SCREEN_POINTS = 1.2375f;
constexpr float BAR_WIDTH = 72.0f;
constexpr float BUTTON_WIDTH = 64.0f;
constexpr float GAP = 8.0f;
constexpr float CORNER_RADIUS = 14.0f;

/** From points to what is multiplied with #UI_SCALE_FAC. */
constexpr float points_to_units(const float points)
{
  return points / SCREEN_POINTS;
}

/** For #ARegion.sizex. */
constexpr int WIDTH = int(points_to_units(BAR_WIDTH));

/**
 * In #ARegion.sizey: the width was chosen on the iPad. The height of a toolbar is never read from
 * there, and other platforms write the real height over it when they show the file. So this is
 * gone after that and never changes anything for them.
 */
constexpr short WIDTH_IS_CHOSEN = -7272;

/**
 * Wide toolbars from before the smaller buttons, or from a computer, are shown narrow. Never
 * narrower than the normal width, which the buttons need.
 */
inline int shown_width(const short sizex, const short sizey)
{
  return sizey == WIDTH_IS_CHOSEN ? std::max(int(sizex), WIDTH) : WIDTH;
}

/**
 * Where the bar is.
 * \param strip: What Blender gave the toolbar: the width of the bar, over the full height.
 * \param content_height: Of the buttons, zero if not known yet.
 */
inline rcti bar_rect(const rcti &strip,
                     const bool is_right,
                     const int gap,
                     const int content_height)
{
  rcti rect = strip;
  rect.xmin += is_right ? -gap : gap;
  rect.xmax += is_right ? -gap : gap;
  rect.ymax -= gap;
  rect.ymin += gap;
  if (rect.ymin > rect.ymax) {
    return strip;
  }
  if (content_height > 0) {
    rect.ymin = std::max(rect.ymin, rect.ymax - content_height + 1);
  }
  return rect;
}

}  // namespace toolbar_ios

#if OS_IOS

/**
 * Room to keep free at the bottom of the editor that has the Keys button, in pixels: below the
 * toolbar, and below the sidebar while the keys are open. Zero for other editors.
 */
int ED_keys_reserve_toolbar_ios(const ScrArea *area);
int ED_keys_reserve_sidebar_ios(const ScrArea *area);
/** \return true if this changes something, the toolbar and sidebar are then to be placed again. */
bool ED_keys_reserve_set_ios(const void *window, const ScrArea *area, int toolbar, int sidebar);


/** After `draw` is set: the height of the buttons is needed before the toolbar is drawn. */
void ED_toolbar_regiontype_ios(ARegionType *art);

/** Whether a region is a toolbar that floats over the editor. */
bool ED_toolbar_is_bar_ios(const ARegion *region);
/** In pixels, from what is saved. */
int ED_toolbar_width_ios(const ScrArea *area, const ARegion *region, int prefsizex);
/** Before the user drags its edge: start with the width that is shown, and keep the result. */
void ED_toolbar_resize_begin_ios(ARegion *region);
/** Makes the space that the toolbar got smaller, and takes the gap from the space for others. */
void ED_toolbar_place_ios(const ScrArea *area,
                          ARegion *region,
                          int alignment,
                          rcti *overlap_remainder);
/** What the toolbar covers for other things in the editor, up to its edge. */
void ED_toolbar_covered_rect_ios(const ARegion *region, rcti *rect);
/** Draws the background. \return false if this is not a bar. */
bool ED_toolbar_background_ios(const bContext *C, const ARegion *region, int colorid);
/** Around the buttons, in place of `space`. */
int ED_toolbar_panel_space_ios(const PanelType *pt, int space);

#else

inline void ED_toolbar_regiontype_ios(ARegionType * /*art*/) {}
inline void ED_toolbar_resize_begin_ios(ARegion * /*region*/) {}
inline void ED_toolbar_covered_rect_ios(const ARegion * /*region*/, rcti * /*rect*/) {}
inline bool ED_toolbar_background_ios(const bContext * /*C*/,
                                      const ARegion * /*region*/,
                                      int /*colorid*/)
{
  return false;
}
inline int ED_toolbar_panel_space_ios(const PanelType * /*pt*/, const int space)
{
  return space;
}

#endif

}  // namespace blender
