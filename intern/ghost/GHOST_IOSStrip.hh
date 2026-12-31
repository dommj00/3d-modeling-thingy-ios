/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * iPad: the small strip that floats over an editor, with the Cancel and Done buttons of a running
 * tool, the last message and the progress of a running job. It is a native view, so a tap on it
 * never reaches Blender's event handlers, and it is only there while it has something to show.
 */

#pragma once

struct GHOST_IOSStripState {
  /** UTF-8, or null. */
  const char *message = nullptr;
  bool message_is_error = false;
  /** Name of a running job, or null. */
  const char *job = nullptr;
  float progress = 0.0f;
  bool job_can_stop = false;
  /** Cancel is Esc and Done is Return. Neither is shown while a keyboard is connected. */
  bool show_cancel = false;
  bool show_done = false;
  const char *cancel_label = nullptr;
  const char *done_label = nullptr;
  /** Where the strip goes, in window pixels from the bottom left: middle, top and widest. */
  int center_x = 0;
  int top_y = 0;
  int max_width = 0;
};

/**
 * Show this in a window, or take the strip away if there is nothing to show.
 * \param ghost_window: A #GHOST_IWindow.
 * \return true if the button to stop the job was tapped since the last call.
 */
bool GHOST_IOSStrip_update(void *ghost_window, const GHOST_IOSStripState &state);

#ifdef __OBJC__
@class UIView;

/** Whether a view is the strip of this canvas, or in it. Touches there are not for Blender. */
bool GHOST_IOSStrip_containsView(UIView *canvas, UIView *view);
#endif
