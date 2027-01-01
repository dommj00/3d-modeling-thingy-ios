/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editorui
 *
 * iPad header titles.
 */

#pragma once

namespace blender::ui {

struct Block;

/** Show the button that opens `menu_idname` as the header's title: bold, with an arrow. */
void header_title_button_ios(Block *block, const char *menu_idname);

}  // namespace blender::ui
