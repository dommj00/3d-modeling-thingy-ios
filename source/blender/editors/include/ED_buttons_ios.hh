/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 *
 * iPad: the tabs of the Properties editor as a grid of tiles above the settings.
 */

#pragma once

namespace blender {

struct ARegion;
struct ScrArea;

/**
 * The height in pixels for placing the tabs as a grid at the top of the editor. Zero when `region`
 * isn't the tab region of a Properties editor, or when there is no room for the grid.
 */
int ED_buttons_tabs_grid_height_ios(const ScrArea *area, const ARegion *region);

}  // namespace blender
