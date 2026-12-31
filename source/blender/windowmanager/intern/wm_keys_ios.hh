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
struct wmWindow;

/** iPad: tell the Keys button and panel of every window where they go and what the keys do. */
void wm_keys_update_ios(bContext *C);
bool wm_keys_panel_is_open_ios(const wmWindow *win);
/** A file was opened: every key is to be let go. */
void wm_keys_file_read_ios();

}  // namespace blender

#endif
