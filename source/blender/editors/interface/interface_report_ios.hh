/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * iPad: the pop-up of an error wraps its text, so it stays on the screen, and the floating strip
 * does not show the same message a second time.
 */

#pragma once

#include <string>

namespace blender {

struct bContext;

namespace ui {

/** The message with line breaks, narrow enough for the window. */
std::string report_wrap_ios(const bContext *C, const char *message);
void report_popup_shown_ios(const char *message);

}  // namespace ui

}  // namespace blender
