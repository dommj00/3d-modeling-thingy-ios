/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup sptopbar
 *
 * Only call these from code inside `#if OS_IOS`.
 */

#pragma once

namespace blender {

void topbar_workspaces_operatortypes_ios();
/** Adds `TOPBAR_MT_ios_workspaces`. */
void topbar_workspaces_menu_register_ios();

}  // namespace blender
