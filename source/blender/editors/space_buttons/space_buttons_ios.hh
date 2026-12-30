/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spbuttons
 *
 * iPad properties tabs: room for a name below each icon.
 */

#pragma once

#include "BLI_build_config.hh"

namespace blender {

inline int buttons_navigation_bar_width_ios(const int width)
{
#if OS_IOS
  return width * 5 / 2;
#else
  return width;
#endif
}

}  // namespace blender
