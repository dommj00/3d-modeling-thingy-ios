/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 *
 * iPad: the header of the Outliner has more than one row when there is room.
 */

#pragma once

namespace blender {

struct ARegion;
struct ScrArea;

/**
 * The height in pixels for placing the header. Zero when `region` isn't the header of an Outliner,
 * or when it has the usual single row.
 */
int ED_outliner_header_height_ios(const ScrArea *area, const ARegion *region);

}  // namespace blender
