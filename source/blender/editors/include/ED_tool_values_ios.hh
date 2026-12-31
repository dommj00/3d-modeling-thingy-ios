/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 * iPad: the bar at the bottom is hidden, so a running tool names the choices that are on in the
 * header of the 3D view.
 */

#pragma once

#include <string>

namespace blender {

/** Add `name` to a comma separated list when `on`. */
inline void ED_tool_choice_add_ios(std::string &text, const char *name, const bool on)
{
  if (on) {
    if (!text.empty()) {
      text += ", ";
    }
    text += name;
  }
}

}  // namespace blender
