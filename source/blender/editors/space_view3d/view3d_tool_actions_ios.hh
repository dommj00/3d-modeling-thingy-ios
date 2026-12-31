/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spview3d
 *
 * Duplicate, Mirror and Delete at the end of the iPad's toolbar.
 */

#pragma once

#include "BLI_build_config.hh"

namespace blender {

#if OS_IOS
/** Register the operators of these buttons. Which mode has which button is in Python. */
void view3d_tool_actions_operatortypes_ios();
#else
inline void view3d_tool_actions_operatortypes_ios() {}
#endif

}  // namespace blender
