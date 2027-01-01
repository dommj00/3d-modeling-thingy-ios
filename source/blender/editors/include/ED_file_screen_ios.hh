/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 *
 * iPad: the file screen, the File Browser an operator opened. Native rows sit above and below the
 * file list (`GHOST_IOSFileScreen.hh`), the list is drawn in rows a finger can tap, and the
 * operator's settings open over it. The Asset Browser and a File Browser used as an editor keep
 * what they have.
 */

#pragma once

#include <string>

namespace blender {

struct ARegion;
struct bContext;
struct FileDirEntry;
struct FileLayout;
struct FileList;
struct FileSelectParams;
struct rcti;
struct ScrArea;
struct SpaceFile;
struct wmOperator;
struct wmWindow;

bool ED_file_screen_ios(const SpaceFile *sfile);
/** Whether an area is the file screen. Its edges have no arrows or scroll bars to grab. */
bool ED_file_screen_area_ios(const ScrArea *area);
/** The operator's settings are what was asked for, as with "More options": they start open. */
void ED_file_screen_settings_next_ios(const wmOperator *op);
/** Otherwise they start closed. */
bool ED_file_screen_settings_start_closed_ios(const SpaceFile *sfile);
/** True if running the file screen now would write over a file, without "Replace". */
bool ED_file_screen_keeps_file_ios(const SpaceFile *sfile);
/** Menus and lists stay out from under the native rows, which are drawn over the window. */
void ED_file_screen_popup_room_ios(const wmWindow *window, float *r_low, float *r_high);
/** Messages go below the top rows, not over the title. `r_top` is in the window's pixels. */
void ED_file_screen_message_top_ios(const ScrArea *area, int *r_top);
/** Room for the rows. Blender's own header, side list and button rows get none. */
void ED_file_screen_region_size_ios(const ScrArea *area,
                                    const ARegion *region,
                                    int *r_prefsizex,
                                    int *r_prefsizey);
/** The operator's settings lie over the list instead of squeezing it. */
bool ED_file_screen_region_overlap_ios(const ScrArea *area, const ARegion *region);
/** Draws the regions under the native rows. \return true if this is the file screen. */
bool ED_file_screen_draw_covered_ios(const bContext *C);
/**
 * Draws the operator's settings with rows a finger can tap, as the approved picture has them.
 * \return true if this is the file screen.
 */
bool ED_file_screen_draw_settings_ios(const bContext *C, ARegion *region);
/** The list starts as rows, or as thumbnails if that was chosen last. */
void ED_file_screen_display_ios(const SpaceFile *sfile, FileSelectParams *params);
/** Rows of 60 points. \return true if the layout was set. */
bool ED_file_screen_layout_ios(const SpaceFile *sfile,
                               const FileSelectParams *params,
                               const ARegion *region,
                               int numfiles,
                               FileLayout *layout);
/** \return true if the row was drawn. */
bool ED_file_screen_draw_row_ios(const SpaceFile *sfile,
                                 const FileSelectParams *params,
                                 FileList *files,
                                 int index,
                                 FileDirEntry *file,
                                 const rcti *rect,
                                 bool selected);
/** The background of the list. \return true if it was drawn. */
bool ED_file_screen_draw_background_ios(const SpaceFile *sfile,
                                        const FileSelectParams *params,
                                        const ARegion *region);

/**
 * What is under a point of the list: the folder and the file, and whether the screen saves.
 *
 * \return false if the point isn't on the list of a file screen.
 */
bool ED_file_screen_row_ios(const wmWindow *win,
                            const int xy[2],
                            std::string &r_row,
                            bool &r_saves);

/** Call on each pass of the main loop: shows the rows and runs what was tapped. */
void ED_file_screen_update_ios(bContext *C);

}  // namespace blender
