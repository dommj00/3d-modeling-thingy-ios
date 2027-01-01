/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * iPad: folders are compared as text. Also used outside GHOST.
 */

#pragma once

#include <string>

/** The same folder, however it was written: `/var` is a link to `/private/var`. */
inline std::string GHOST_IOS_plainPath(std::string path)
{
  if (path.compare(0, 13, "/private/var/") == 0) {
    path.erase(0, 8);
  }
  while (path.size() > 1 && path.back() == '/') {
    path.pop_back();
  }
  return path;
}
