/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * Native iOS file-location picker controls.
 */

#pragma once

#ifdef __OBJC__

#import <Foundation/Foundation.h>

@class NSObject;
@class UIButton;
@class UIDocumentPickerViewController;
@protocol UIDocumentPickerDelegate;
@class UIView;
@class UIViewController;

NSObject *GHOST_IOSFileAccess_createControls(UIView *input_view,
                                             UIViewController *view_controller,
                                             UIButton *close_button,
                                             const char *window_title);
void GHOST_IOSFileAccess_destroyControls(NSObject *controls);
bool GHOST_IOSFileAccess_containsView(NSObject *controls, UIView *view);

/** Apple's picker for one folder, for the caller to present. Also used by the save sheet. */
UIDocumentPickerViewController *GHOST_IOSFileAccess_newFolderPicker(
    id<UIDocumentPickerDelegate> delegate);
/** Hand the picked folder to the bookmarks. \return how many were granted. */
unsigned long GHOST_IOSFileAccess_grant(NSArray<NSURL *> *urls);

#endif
