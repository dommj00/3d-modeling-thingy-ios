/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Hooks for drawing and measuring the text of buttons on the iPad. The sizes are in
 * `interface_text_ios.hh`.
 */

#pragma once

#include "BLI_build_config.hh"

#include "DNA_vec_types.h"

#include "interface_text_ios.hh"

namespace blender::ui {

struct Block;
struct Button;

#if OS_IOS

/** Size relative to the normal text style, for finding the letter that was tapped. */
float button_text_scale_ios(const Button *but);
/** The same for all rows of a menu, for its width. */
float dropdown_text_scale_ios(const Block *block);

/** Size and weight. `fstyle` is the normal text style, already scaled for the zoom of the view. */
void button_text_style_ios(const Button *but, const rcti *rect, uiFontStyle *fstyle);
/** Make text that doesn't fit smaller, so it isn't cut off where it wasn't before. */
void button_text_fit_ios(const Button *but,
                         const rcti *button_rect,
                         int available,
                         int margin,
                         uiFontStyle *fstyle);
void button_text_color_ios(const Button *but, uchar color[4]);
void placeholder_color_ios(uchar color[4]);

void button_text_role_set_ios(Button *but, text_ios::Role role);

#else

inline float dropdown_text_scale_ios(const Block * /*block*/)
{
  return 1.0f;
}

#endif

}  // namespace blender::ui
