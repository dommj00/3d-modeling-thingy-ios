/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * The icons of `UI_icons_ios.hh` have numbers after those of all other icons.
 */

#pragma once

#include "UI_resources.hh"

namespace blender::ui {

inline bool icon_is_ios(const int icon_id)
{
#if OS_IOS
  return icon_id >= ICON_IOS_BAR_BLENDER && icon_id < BIFICONID_LAST_STATIC;
#else
  (void)icon_id;
  return false;
#endif
}

}  // namespace blender::ui
