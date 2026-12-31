/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * Numbers for regions, see `BKE_view_target_ios.hh`. In its own file since `BKE_screen.hh` needs it.
 */

#pragma once

#include <atomic>
#include <cstdint>

namespace blender::bke {

/** Starts at one, and never returns the same number twice. */
inline uint64_t region_id_new_ios()
{
  static std::atomic<uint64_t> last = 0;
  return ++last;
}

}  // namespace blender::bke
