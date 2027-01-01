/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup draw
 *
 * A render that the GPU of the iPad stopped with an error looks finished, but is black or not
 * complete. Only for code inside `#if OS_IOS`.
 */

#pragma once

#include "BLT_translation.hh"

#include "BKE_global.hh"

#include "GPU_failure_ios.hh"

#include "RE_engine.h"

namespace blender::draw {

/**
 * \param failures_before: #GPU_failure_count_ios when the render started.
 * \param is_preview: Of a material or the like. Whoever asked for it shows that it failed.
 */
inline void render_check_ios(RenderEngine *engine, const int failures_before, const bool is_preview)
{
  if (GPU_failure_count_ios(true) == failures_before) {
    return;
  }
  GPU_render_failed_set_ios(true);
  if (!is_preview) {
    RE_engine_set_error_message(engine, RPT_("The GPU stopped with an error, not finished"));
    /* So no image is saved, and an animation stops here. */
    G.is_break = true;
  }
}

}  // namespace blender::draw
