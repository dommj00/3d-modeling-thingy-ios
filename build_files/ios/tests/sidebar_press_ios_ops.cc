/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "screen_ops.cc"
namespace blender {
wmOperatorType *test_region_scale_type()
{
  static wmOperatorType *ot = [] {
    wmOperatorType *type = static_cast<wmOperatorType *>(calloc(1, sizeof(wmOperatorType)));
    SCREEN_OT_region_scale(type);
    return type;
  }();
  return ot;
}
wmOperatorStatus test_region_scale_invoke(bContext *C, wmOperator *op, ScrArea *area, AZone *az, int x, int y)
{
  sActionzoneData sad = {};
  sad.sa1 = area;
  sad.az = az;
  wmEvent event = {};
  event.type = EVT_ACTIONZONE_REGION;
  event.val = KM_NOTHING;
  event.customdata = &sad;
  event.xy[0] = event.prev_press_xy[0] = x;
  event.xy[1] = event.prev_press_xy[1] = y;
  return op->type->invoke(C, op, &event);
}
/** A press while a border of an editor is being moved. \return what the operator says. */
wmOperatorStatus test_area_move_press(bContext *C, short val)
{
  wmOperator op = {};
  op.customdata = MEM_new<sAreaMoveData>(__func__);
  wmEvent event = {};
  event.type = LEFTMOUSE;
  event.val = val;
  const wmOperatorStatus status = area_move_modal(C, &op, &event);
  if (!(status & OPERATOR_FINISHED)) {
    MEM_delete(static_cast<sAreaMoveData *>(op.customdata));
  }
  return status;
}
}  // namespace blender
