/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup gpu
 *
 * The GPU of an iPad can stop work with an error: it took too long, there was no memory, or the
 * app is in the background. Nothing tells the code that asked for the work, so it has to look.
 */

#pragma once

namespace blender {

/**
 * How much work of the active context ended with an error since the start.
 * \param finish: First wait for all work, so nothing is missed.
 */
int GPU_failure_count_ios(bool finish);

/** The last render of this thread is not usable. Set by the render, read by who asked for it. */
void GPU_render_failed_set_ios(bool failed);
bool GPU_render_failed_ios();

}  // namespace blender
