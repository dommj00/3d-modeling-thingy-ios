/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * iPad: the sheet that saves one file. It is a native view over the whole window, so no touch on
 * it reaches Blender. Its buttons only note what was tapped, #GHOST_IOSSaveSheet_update hands that
 * to Blender's own loop.
 */

#pragma once

#include <string>
#include <vector>

/** A row of "Save in". */
struct GHOST_IOSSaveFolder {
  /** UTF-8, as all text here. */
  std::string path;
  std::string name;
  std::string detail;
  bool cloud = false;
  bool writable = true;
};

/** What the sheet says. Already translated. */
struct GHOST_IOSSaveLabels {
  std::string cancel = "Cancel";
  std::string save = "Save";
  std::string replace = "Replace";
  std::string name = "Name";
  std::string save_in = "Save in";
  std::string options = "Options";
  std::string smaller = "Make the file smaller";
  std::string more = "More options";
  std::string choose = "Choose another folder\xe2\x80\xa6";
  std::string choose_detail = "iPad, iCloud Drive, USB drive\xe2\x80\xa6";
  std::string exists = "This folder already has a file with this name.";
  std::string unreachable = "Not reachable";
  std::string read_only = "Can't save here";
};

struct GHOST_IOSSaveSheetState {
  std::string title;
  /** Without the extension. */
  std::string name;
  /** With its point. */
  std::string extension;
  std::vector<GHOST_IOSSaveFolder> folders;
  /** Path of the chosen one. */
  std::string folder;
  bool has_smaller = false;
  bool smaller = false;
  GHOST_IOSSaveLabels labels;
};

enum class GHOST_IOSSaveAction { None, Save, Cancel, More };

struct GHOST_IOSSaveResult {
  GHOST_IOSSaveAction action = GHOST_IOSSaveAction::None;
  std::string name;
  std::string folder;
  bool smaller = false;
  /** Folders that could not be written to when claimed, and can now. Told once, also with #None. */
  std::vector<std::string> writable_again;
};

/** Open the sheet in a window. \param ghost_window: A #GHOST_IWindow. */
bool GHOST_IOSSaveSheet_open(void *ghost_window, const GHOST_IOSSaveSheetState &state);
/**
 * Call on each pass of the main loop while the sheet is open.
 * \param folders: The rows as they are now, a granted folder appears once it is claimed.
 */
GHOST_IOSSaveResult GHOST_IOSSaveSheet_update(void *ghost_window,
                                              const std::vector<GHOST_IOSSaveFolder> &folders);
/** Change the name and the extension in the open sheet. */
void GHOST_IOSSaveSheet_setName(void *ghost_window,
                                const std::string &name,
                                const std::string &extension);
void GHOST_IOSSaveSheet_close(void *ghost_window);

/** The folder a file was last saved in, one for `.blend` files and one for exports. */
std::string GHOST_IOSSaveSheet_lastFolder(bool is_blend);
void GHOST_IOSSaveSheet_rememberFolder(bool is_blend, const std::string &folder);
