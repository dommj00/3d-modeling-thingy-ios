/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 */

#pragma once

namespace blender {

/** Opening a Preview panel tries again what the GPU of the iPad could not render before. */
void ED_preview_panel_opened_ios(const char *panel_idname);

}  // namespace blender
