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

bool ED_file_screen_ios(const SpaceFile *sfile);
/** Whether an area is the file screen. Its edges have no arrows or scroll bars to grab. */
bool ED_file_screen_area_ios(const ScrArea *area);
/** Room for the rows. Blender's own header, side list and button rows get none. */
void ED_file_screen_region_size_ios(const ScrArea *area,
                                    const ARegion *region,
                                    int *r_prefsizex,
                                    int *r_prefsizey);
/** The operator's settings lie over the list instead of squeezing it. */
bool ED_file_screen_region_overlap_ios(const ScrArea *area, const ARegion *region);
/** Draws the regions under the native rows. \return true if this is the file screen. */
bool ED_file_screen_draw_covered_ios(const bContext *C);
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

/** Call on each pass of the main loop: shows the rows and runs what was tapped. */
void ED_file_screen_update_ios(bContext *C);

}  // namespace blender
