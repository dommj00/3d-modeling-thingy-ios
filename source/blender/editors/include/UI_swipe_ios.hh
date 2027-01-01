/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 * iPad: one finger scrolls the object list, the setting tabs, the settings and the toolbar.
 */

#pragma once

#include "BLI_build_config.hh"

#if OS_IOS

namespace blender {
struct bContext;
struct ARegion;
struct wmEvent;
struct wmWindow;
}  // namespace blender

namespace blender::ui {

/**
 * Sees every event of a window before anything else does.
 * \return true if the event was used up here.
 */
bool swipe_event_ios(bContext *C, wmWindow *win, wmEvent *event);

/** The line showing where a scroll is, and the outline of what a resting finger picked up. */
void swipe_region_draw_ios(const ARegion *region);

}  // namespace blender::ui

#endif /* OS_IOS */
