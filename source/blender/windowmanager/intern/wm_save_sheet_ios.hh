/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup wm
 *
 * iPad: saving and exporting. An operator that saves one file gets a sheet, not the file screen.
 */

#pragma once

#include "BLI_build_config.hh"

#if OS_IOS

namespace blender {

struct bContext;
struct wmEventHandler_Op;
struct wmGenericCallback;
struct wmOperator;

/**
 * An operator asks for a file screen. \return true if the sheet takes it, no window is opened.
 */
bool wm_save_sheet_take_ios(bContext *C, wmEventHandler_Op *handler);
/** Whether the sheet stands in for the file screen of this operator. */
bool wm_save_sheet_owns_ios(const wmOperator *op);
/** The operator ran or was cancelled, it is about to be freed. */
void wm_save_sheet_done_ios(const wmOperator *op, bool finished);
/** Call on each pass of the main loop. */
void wm_save_sheet_update_ios(bContext *C);
/** What waits for the file to be saved, such as quitting. Takes ownership. */
void wm_save_sheet_wait_for_save_ios(wmGenericCallback *callback);

/** Whether Save can write the file where it is, else the sheet is to be opened. */
bool wm_save_place_ok_ios(const char *filepath);
/**
 * Right after the app started, a granted folder may not be claimed yet.
 * \return true if Save is to wait, it runs again by itself.
 */
bool wm_save_wait_for_folders_ios(const char *filepath);

/**
 * After an operator that saves ran: when it could not write in its folder, say that in plain
 * words. The technical message, with the path of the container, stays in the log.
 */
void wm_save_reports_ios(wmOperator *op);

}  // namespace blender

#endif
