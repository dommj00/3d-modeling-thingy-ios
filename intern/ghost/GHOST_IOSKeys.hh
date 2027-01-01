/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * iPad: what Blender tells the Keys button and panel, see `GHOST_IOSModifierBelt.hh`.
 */

#pragma once

/** The keys of the panel, row by row. */
enum { GHOST_IOS_KEYS_SHIFT, GHOST_IOS_KEYS_CONTROL, GHOST_IOS_KEYS_OPTION };
enum { GHOST_IOS_KEYS_UNDO = 3, GHOST_IOS_KEYS_CANCEL, GHOST_IOS_KEYS_DONE, GHOST_IOS_KEYS_NUM };

/** What Blender tells the button and the panel. */
struct GHOST_IOSKeysState {
  /** UTF-8. */
  const char *title = nullptr;
  /** What each key does now, or null to show only the name of the key. */
  const char *names[GHOST_IOS_KEYS_NUM] = {};
  bool undo_enabled = false;
  /** A running tool with an undo of its own takes Control Z, everything else Command Z. */
  bool undo_with_control = false;
  /** The bottom corner of the editor they are in, in window pixels from the bottom left. */
  int corner_x = 0;
  int bottom_y = 0;
  /** The toolbar is on the left, so they are too. */
  bool on_left = false;
  /** Width of the toolbar in window pixels, zero without one. */
  int width = 0;
  /** Changes with the mode and with every opened file, which releases every key. */
  unsigned long long context = 0;
  /** This window has no editor for the keys: no button, and every key is let go. */
  bool hidden = false;
};

/** What Blender has to keep free. In window pixels from the bottom of the editor. */
struct GHOST_IOSKeysShown {
  bool panel = false;
  int toolbar_reserve = 0;
  int sidebar_reserve = 0;
};

/**
 * Show the state in a window.
 * \param ghost_window: A #GHOST_IWindow.
 */
GHOST_IOSKeysShown GHOST_IOSKeys_update(void *ghost_window, const GHOST_IOSKeysState &state);
