/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * iPad: the rows around the file list of the file screen. Three rows at the top, one at the bottom
 * and the menus are native views, the list between them is Blender's. A tap only notes what was
 * tapped, #GHOST_IOSFileScreen_update hands that to Blender's own loop.
 */

#pragma once

#include <string>
#include <vector>

/** Heights in points, Blender keeps this much of the area free. */
constexpr int GHOST_IOS_FILE_SCREEN_TOP = 173;
constexpr int GHOST_IOS_FILE_SCREEN_BOTTOM = 72;

/** A line of a menu. */
struct GHOST_IOSFileScreenItem {
  /** What is sent back when tapped. A path for folders. */
  std::string id;
  std::string label;
  bool checked = false;
  /** A title between the lines, not tapped. */
  bool header = false;
  /** For folders. */
  bool cloud = false;
  bool local = false;
  bool operator==(const GHOST_IOSFileScreenItem &) const = default;
};

struct GHOST_IOSFileScreenState {
  /** The part of the window, in its pixels, from the bottom left: x, y, width, height. */
  int rect[4] = {0, 0, 0, 0};
  std::string title;
  /** The operator has settings. */
  bool has_settings = false;
  bool settings_open = false;
  bool can_back = false;
  bool can_up = false;
  bool can_new = false;
  std::string folder;
  bool folder_cloud = false;
  std::vector<GHOST_IOSFileScreenItem> folders;
  std::vector<GHOST_IOSFileScreenItem> recent;
  std::vector<GHOST_IOSFileScreenItem> view;
  std::string search;
  /** At the bottom left. A text field when saving. */
  std::string file_name;
  bool name_editable = false;
  /** Saving over a file that is there. */
  bool exists = false;
  std::string execute;
  /** Dimmed while there is nothing to open. */
  bool execute_enabled = true;
  /* Words, already translated. */
  std::string cancel = "Cancel";
  std::string replace = "Replace";
  std::string search_label = "Search";
  std::string view_label = "View and sort";
  std::string recent_label = "Recent folders";
  std::string add_label = "Add a folder\xe2\x80\xa6";
  bool operator==(const GHOST_IOSFileScreenState &) const;
};

inline bool GHOST_IOSFileScreenState::operator==(const GHOST_IOSFileScreenState &other) const = default;

enum class GHOST_IOSFileScreenAction {
  None,
  Cancel,
  Execute,
  Settings,
  Back,
  Up,
  NewFolder,
  Folder,
  Search,
  View,
  Name,
  /** A folder was picked with "Add a folder", its path. */
  Added,
  /** Return or Done in the name field: save, but never over a file. */
  Return,
};

struct GHOST_IOSFileScreenResult {
  GHOST_IOSFileScreenAction action = GHOST_IOSFileScreenAction::None;
  std::string value;
};

/**
 * Show, change or (with no state) remove the rows of a window. Call on each pass of the main loop.
 * \param ghost_window: A #GHOST_IWindow.
 * \return what was tapped since the last call, in order.
 */
std::vector<GHOST_IOSFileScreenResult> GHOST_IOSFileScreen_update(
    void *ghost_window, const GHOST_IOSFileScreenState *state);
/** Pixels per point. */
float GHOST_IOSFileScreen_scale();
/** Whether the list was last shown as thumbnails. */
bool GHOST_IOSFileScreen_thumbnails();
void GHOST_IOSFileScreen_setThumbnails(bool thumbnails);

#ifdef __OBJC__
@class UIView;
/** Touches on the rows and menus are not Blender's. */
bool GHOST_IOSFileScreen_containsView(UIView *canvas, UIView *view);
#endif
