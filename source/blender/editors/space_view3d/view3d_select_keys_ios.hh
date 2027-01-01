/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spview3d
 *
 * iPad: with the on-screen keys, Shift only adds to the selection and Control only removes from it,
 * as the keys are named. This holds in Object Mode and, for Shift and dragged areas, in mesh Edit
 * Mode. A hardware keyboard keeps the behavior of the desktop.
 */

#pragma once

#include "BLI_build_config.hh"

#if OS_IOS

#  include "WM_types.hh"

namespace blender {

/**
 * For a tap. \return false to carry on as without the keys, otherwise the tap was handled and
 * \a r_status is cancelled if it changed nothing, so that there is no undo step.
 */
bool view3d_select_keys_tap_ios(bContext *C,
                                wmOperator *op,
                                const wmEvent *event,
                                wmOperatorStatus (*exec)(bContext *C, wmOperator *op),
                                wmOperatorStatus *r_status);
/** Before a box, circle or lasso is dragged. */
void view3d_select_keys_area_ios(bContext *C, wmOperator *op, const wmEvent *event);

}  // namespace blender

#endif
