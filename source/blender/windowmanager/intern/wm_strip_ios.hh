/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup wm
 */

#pragma once

#include "BLI_build_config.hh"

#if OS_IOS

namespace blender {

struct bContext;
struct bScreen;
struct ScrArea;

/** The 3D view, or without one the largest editor. */
ScrArea *strip_area_ios(bScreen *screen);

/** iPad: update the floating strip with Cancel, Done, messages and progress in every window. */
void wm_strip_update_ios(bContext *C);

}  // namespace blender

#endif
