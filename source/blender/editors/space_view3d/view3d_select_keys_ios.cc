/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spview3d
 */

#include "view3d_select_keys_ios.hh"

#if OS_IOS

#  include "BKE_context.hh"
#  include "BKE_editmesh.hh"
#  include "BKE_layer.hh"

#  include "BLI_listbase.hh"
#  include "BLI_vector.hh"

#  include "DNA_object_types.h"
#  include "DNA_scene_types.h"

#  include "ED_select_utils.hh"

#  include "RNA_access.hh"

#  include "WM_api.hh"

#  include "bmesh.hh"

extern "C" bool GHOST_IOS_HasHardwareKeyboard();

namespace blender {

/** #KM_SHIFT or #KM_CTRL when that one on-screen key is down where it has this meaning, or 0. */
static int key_of(const bContext *C, const wmEvent *event)
{
  const int modifier = event->modifier & (KM_SHIFT | KM_CTRL | KM_ALT | KM_OSKEY);
  if (!ELEM(modifier, KM_SHIFT, KM_CTRL) || GHOST_IOS_HasHardwareKeyboard()) {
    return 0;
  }
  if (!ELEM(CTX_data_mode_enum(C), CTX_MODE_OBJECT, CTX_MODE_EDIT_MESH)) {
    return 0;
  }
  return modifier;
}

/** Everything that adding or removing one item can change. */
static Vector<const void *> selection_state(bContext *C)
{
  const Main *bmain = CTX_data_main(C);
  Scene *scene = CTX_data_scene(C);
  ViewLayer *view_layer = CTX_data_view_layer(C);
  Vector<const void *> state;
  BKE_view_layer_synced_ensure(*bmain, scene, view_layer);
  state.append(BKE_view_layer_active_base_get(view_layer));
  for (const Base &base : *BKE_view_layer_object_bases_get(view_layer)) {
    if (base.flag & BASE_SELECTED) {
      state.append(&base);
    }
  }
  if (const Object *obedit = CTX_data_edit_object(C); obedit && obedit->type == OB_MESH) {
    for (const Base *base :
         BKE_view_layer_array_from_bases_in_edit_mode(*bmain, scene, view_layer, CTX_wm_view3d(C)))
    {
      const BMesh *bm = BKE_editmesh_from_object(base->object)->bm;
      state.append(reinterpret_cast<const void *>(intptr_t(bm->totvertsel)));
      state.append(reinterpret_cast<const void *>(intptr_t(bm->totedgesel)));
      state.append(reinterpret_cast<const void *>(intptr_t(bm->totfacesel)));
      const BMEditSelection *active = bm->selected.last();
      state.append(active ? active->ele : nullptr);
      state.append(bm->act_face);
    }
  }
  return state;
}

bool view3d_select_keys_tap_ios(bContext *C,
                                wmOperator *op,
                                const wmEvent *event,
                                wmOperatorStatus (*exec)(bContext *C, wmOperator *op),
                                wmOperatorStatus *r_status)
{
  const int key = key_of(C, event);
  /* In Edit Mode a tap with Control selects a path, which is what the key says there. */
  if (key == 0 || (key == KM_CTRL && CTX_data_mode_enum(C) != CTX_MODE_OBJECT)) {
    return false;
  }
  RNA_boolean_set(op->ptr, "extend", key == KM_SHIFT);
  RNA_boolean_set(op->ptr, "deselect", key == KM_CTRL);
  RNA_boolean_set(op->ptr, "toggle", false);
  RNA_boolean_set(op->ptr, "deselect_all", false);
  RNA_boolean_set(op->ptr, "select_passthrough", false);
  if (key == KM_CTRL) {
    /* Pick what is under the finger, not the closest center. */
    RNA_boolean_set(op->ptr, "center", false);
    RNA_boolean_set(op->ptr, "object", false);
  }
  const Vector<const void *> before = selection_state(C);
  *r_status = exec(C, op);
  if ((*r_status & OPERATOR_FINISHED) && selection_state(C).as_span() == before.as_span()) {
    *r_status = (*r_status & ~OPERATOR_FINISHED) | OPERATOR_CANCELLED;
  }
  return true;
}

void view3d_select_keys_area_ios(bContext *C, wmOperator *op, const wmEvent *event)
{
  const int key = key_of(C, event);
  if (key != 0) {
    RNA_enum_set(op->ptr, "mode", key == KM_SHIFT ? SEL_OP_ADD : SEL_OP_SUB);
  }
}

}  // namespace blender

#endif /* OS_IOS */
