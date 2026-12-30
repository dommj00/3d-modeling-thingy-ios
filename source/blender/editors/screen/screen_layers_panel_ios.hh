/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * Hooks for the iPad layers panel. They do nothing on other platforms.
 */

#pragma once

#include "BLI_build_config.hh"
#include "BLI_utildefines.hh"

#include "DNA_screen_types.h"
#include "DNA_space_types.h"

#if OS_IOS
#  include "BKE_layers_panel_ios.hh"
#  include "BKE_screen.hh"
#endif

namespace blender {

struct bContext;
struct wmWindow;

#if OS_IOS

/** Register `SCREEN_OT_ios_layers_panel`. */
void screen_layers_panel_operatortypes_ios();
/**
 * Call after areas were fitted to the window: keeps the panel's width through rotation, and makes
 * room when the panel and the sidebar meet in portrait.
 */
void screen_layers_panel_refresh_ios(bContext *C, wmWindow *win, bScreen *screen);
/** Call when a region was shown or hidden, before its area is initialized. */
void screen_layers_panel_region_shown_ios(bContext *C, const ScrArea *area, const ARegion *region);

/** Whether a stored editor belongs to the hidden panel, so its area must not use it. */
inline bool screen_layers_panel_is_hidden_space_ios(const SpaceLink *sl)
{
  return layers_panel_ios::is_hidden_space(*sl);
}

/** The next stored editor the area may go back to. */
inline SpaceLink *screen_layers_panel_next_space_ios(const SpaceLink *sl)
{
  return layers_panel_ios::next_own_space(*sl);
}

/** Call for a new copy of an area: the panel's hidden editors stay with the original. */
inline void screen_layers_panel_area_copied_ios(ScrArea *area)
{
  ListBaseT<SpaceLink> spaces = layers_panel_ios::detach_hidden_spaces(*area);
  BKE_spacedata_freelist(&spaces);
}

/** Call before an area is removed from its screen. */
inline void screen_layers_panel_area_remove_ios(bScreen *screen, ScrArea *area)
{
  layers_panel_ios::rescue_hidden_spaces(*screen, *area);
}

/** Keeps the panel's hidden editors out of an area while its stored editors are freed. */
class ScreenLayersPanelKeepSpacesIOS {
  ScrArea &area_;
  ListBaseT<SpaceLink> spaces_;

 public:
  explicit ScreenLayersPanelKeepSpacesIOS(ScrArea &area)
      : area_(area), spaces_(layers_panel_ios::detach_hidden_spaces(area))
  {
  }
  ~ScreenLayersPanelKeepSpacesIOS()
  {
    layers_panel_ios::attach_hidden_spaces(area_, spaces_);
  }
};

#else

inline void screen_layers_panel_operatortypes_ios() {}
inline void screen_layers_panel_refresh_ios(bContext * /*C*/,
                                            wmWindow * /*win*/,
                                            bScreen * /*screen*/)
{
}
inline void screen_layers_panel_region_shown_ios(bContext * /*C*/,
                                                 const ScrArea * /*area*/,
                                                 const ARegion * /*region*/)
{
}
inline bool screen_layers_panel_is_hidden_space_ios(const SpaceLink * /*sl*/)
{
  return false;
}
inline SpaceLink *screen_layers_panel_next_space_ios(const SpaceLink *sl)
{
  return sl->next;
}
inline void screen_layers_panel_area_copied_ios(ScrArea * /*area*/) {}
inline void screen_layers_panel_area_remove_ios(bScreen * /*screen*/, ScrArea * /*area*/) {}
class ScreenLayersPanelKeepSpacesIOS {
 public:
  explicit ScreenLayersPanelKeepSpacesIOS(ScrArea & /*area*/) {}
  ~ScreenLayersPanelKeepSpacesIOS() {}
};

#endif

}  // namespace blender
