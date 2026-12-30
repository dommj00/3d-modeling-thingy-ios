/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup blenloader
 *
 * iPad defaults applied on top of the built-in startup layouts.
 */

#pragma once

#include "BLI_build_config.hh"
#include "BLI_utildefines.hh"

#include "DNA_screen_types.h"
#include "DNA_space_types.h"

#include "UI_interface_c.hh"
#include "UI_interface_icons.hh"

#if OS_IOS
#  include "BKE_layers_panel_ios.hh"
#endif

namespace blender {

/** Tool bar on the right, wide enough to show tool names. No-op outside iOS. */
inline void blo_update_defaults_region_ios(const ScrArea &area, ARegion &region)
{
#if OS_IOS
  if (region.regiontype == RGN_TYPE_TOOLS &&
      ELEM(area.spacetype, SPACE_VIEW3D, SPACE_IMAGE, SPACE_NODE, SPACE_SEQ))
  {
    region.alignment = RGN_ALIGN_RIGHT;
    /* The middle tool bar snap step: room for an icon with its name below. */
    region.sizex = int(2.0f * UI_TOOLBAR_COLUMN + UI_TOOLBAR_MARGIN);
  }
#else
  UNUSED_VARS(area, region);
#endif
}

/** Outliner and Properties editor as the layers panel on the left. No-op outside iOS. */
inline void blo_update_defaults_layout_ios(bScreen *screen)
{
#if OS_IOS
  layers_panel_ios::move_right_column_to_left(*screen);
#else
  UNUSED_VARS(screen);
#endif
}

}  // namespace blender
