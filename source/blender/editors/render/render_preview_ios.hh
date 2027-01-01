/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edrend
 *
 * Hooks for `render_preview.cc`, see `render_preview_failed_ios.hh`. Only for code inside
 * `#if OS_IOS`.
 */

#pragma once

#include "DNA_ID.h"

struct rcti;

namespace blender {

struct Main;
struct PreviewImage;
struct uiPreview;

/**
 * Draws the dot of a material that failed before. The GPU is not used.
 * \return True if there is nothing left to do.
 */
bool preview_dot_ios(const Main *bmain,
                     const ID *id,
                     const PreviewImage *prv_img,
                     eIconSizes icon_size);
/** The thumbnail that was just rendered is not usable. */
void preview_thumbnail_failed_ios(const Main *bmain,
                                  const ID *id,
                                  const PreviewImage *prv_img,
                                  eIconSizes icon_size);

void preview_large_failed_ios(const ID *id);
/** \return True if the message is shown instead of the preview. */
bool preview_large_message_ios(const ID *id, uiPreview *ui_preview, const rcti *rect);

}  // namespace blender
