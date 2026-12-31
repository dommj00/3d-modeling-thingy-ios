/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * On the iPad a material has a plain dot if the GPU could not render its thumbnail. Files must not
 * keep that dot as if it was the thumbnail. Only for code inside `#if OS_IOS`.
 */

#pragma once

#include "DNA_ID.h"

#include "BKE_preview_image.hh"

namespace blender {

/** In #PreviewImageRuntime.tag, far from the values of #ePreviewImage_Tag. */
constexpr int16_t PRV_TAG_DOT_IOS = 1 << 14;

inline void BKE_previewimg_dot_set_ios(PreviewImage *prv, const int size, const bool is_dot)
{
  int16_t &tag = prv->runtime->tag[size];
  tag = is_dot ? (tag | PRV_TAG_DOT_IOS) : (tag & ~PRV_TAG_DOT_IOS);
}

/**
 * What is written is rendered when the file is opened again.
 * \param written: The copy for the file, that still has the runtime data of the original.
 */
inline void BKE_previewimg_write_ios(PreviewImage &written)
{
  for (int i = 0; i < NUM_ICON_SIZES; i++) {
    if (written.runtime->tag[i] & PRV_TAG_DOT_IOS) {
      written.flag[i] |= PRV_CHANGED;
    }
  }
}

}  // namespace blender
