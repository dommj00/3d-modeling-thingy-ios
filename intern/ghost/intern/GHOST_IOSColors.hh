/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * The app's colors for the native views on the iPad. GHOST cannot use `BKE_theme_ios.hh`, a test
 * keeps the values the same.
 */

#pragma once

#import <UIKit/UIKit.h>

#include <cstdint>

namespace ghost_ios_colors {

/** Bars behind controls. */
constexpr uint32_t BACKGROUND = 0x1b1c1f;
/** Keys and buttons on a bar. */
constexpr uint32_t SURFACE = 0x2b2d31;
/** Open, held or staying on. */
constexpr uint32_t ACTIVE = 0x3563c9;
/** Around a key that is on for the next touch. */
constexpr uint32_t ACTIVE_OUTLINE = 0x6ea8fe;
constexpr uint32_t TEXT = 0xf2f3f5;
/** On #ACTIVE. */
constexpr uint32_t TEXT_ACTIVE = 0xffffff;
constexpr uint32_t TEXT_SECONDARY = 0xc4c7ce;

inline UIColor *color(const uint32_t rgb)
{
  return [UIColor colorWithRed:((rgb >> 16) & 0xff) / 255.0
                         green:((rgb >> 8) & 0xff) / 255.0
                          blue:(rgb & 0xff) / 255.0
                         alpha:1.0];
}

}  // namespace ghost_ios_colors
