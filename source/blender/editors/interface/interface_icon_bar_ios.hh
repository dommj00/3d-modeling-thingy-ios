/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Hooks for the icons in the iPad's top bar, see `UI_icon_bar_ios.hh`.
 */

#pragma once

#include "DNA_vec_types.h"

namespace blender::ui {

struct Button;

/** Only the icon, on blue while its menu is open. False for all other buttons. */
bool icon_bar_button_draw_ios(const Button *but, const rcti *rect);
/** In `interface_handlers.cc`, only that knows. */
bool button_has_open_menu_ios(const Button *but);

}  // namespace blender::ui
