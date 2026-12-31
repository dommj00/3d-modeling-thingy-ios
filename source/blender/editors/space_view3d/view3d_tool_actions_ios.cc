/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spview3d
 *
 * Duplicate, Mirror and Delete at the end of the iPad's toolbar. They do something at once and
 * leave the active tool as it is. Everything is done by Blender's own operators.
 */

#include "view3d_tool_actions_ios.hh"

#if OS_IOS

#  include <cmath>
#  include <cstring>

#  include "BLI_listbase.hh"
#  include "BLI_listbase_iterator.hh"
#  include "BLI_math_vector_c.hh"
#  include "BLI_rect.hh"

#  include "BLF_api.hh"

#  include "BLT_translation.hh"

#  include "BKE_armature.hh"
#  include "BKE_context.hh"
#  include "BKE_curve.hh"
#  include "BKE_curves.hh"
#  include "BKE_editmesh.hh"
#  include "BKE_grease_pencil.hh"
#  include "BKE_layer.hh"
#  include "BKE_library.hh"
#  include "BKE_object_types.hh"
#  include "BKE_pointcache.h"
#  include "BKE_screen.hh"
#  include "BKE_view_target_ios.hh"

#  include "DNA_armature_types.h"
#  include "DNA_curve_types.h"
#  include "DNA_curves_types.h"
#  include "DNA_grease_pencil_types.h"
#  include "DNA_lattice_types.h"
#  include "DNA_mesh_types.h"
#  include "DNA_meta_types.h"
#  include "DNA_object_types.h"
#  include "DNA_particle_types.h"
#  include "DNA_pointcloud_types.h"
#  include "DNA_scene_types.h"
#  include "DNA_userdef_types.h"
#  include "DNA_view3d_types.h"
#  include "DNA_windowmanager_types.h"

#  include "ED_armature.hh"
#  include "ED_curve.hh"
#  include "ED_curves.hh"
#  include "ED_grease_pencil.hh"
#  include "ED_particle.hh"
#  include "ED_pointcloud.hh"
#  include "ED_screen.hh"
#  include "ED_space_api.hh"
#  include "ED_undo.hh"

#  include "GPU_state.hh"

#  include "RNA_access.hh"
#  include "RNA_define.hh"

#  include "UI_interface.hh"
#  include "UI_interface_c.hh"
#  include "UI_resources.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"
#  include "wm_event_types.hh"

#  include "view3d_tool_wait_ios.hh"

namespace blender {

/* -------------------------------------------------------------------- */
/** \name What Each Mode Uses
 * \{ */

struct ModeActions {
  eContextObjectMode mode;
  const char *duplicate;
  const char *delete_op;
  /** Instead of deleting at once, where Blender asks what to delete. */
  const char *delete_menu;
};

static const ModeActions MODE_ACTIONS[] = {
    {CTX_MODE_OBJECT, "OBJECT_OT_duplicate", "OBJECT_OT_delete", nullptr},
    {CTX_MODE_EDIT_MESH, "MESH_OT_duplicate", nullptr, "VIEW3D_MT_edit_mesh_delete"},
    {CTX_MODE_EDIT_CURVE, "CURVE_OT_duplicate", nullptr, "VIEW3D_MT_edit_curve_delete"},
    {CTX_MODE_EDIT_SURFACE, "CURVE_OT_duplicate", nullptr, "VIEW3D_MT_edit_curve_delete"},
    {CTX_MODE_EDIT_ARMATURE, "ARMATURE_OT_duplicate", nullptr, "VIEW3D_MT_edit_armature_delete"},
    {CTX_MODE_EDIT_GREASE_PENCIL,
     "GREASE_PENCIL_OT_duplicate",
     nullptr,
     "VIEW3D_MT_edit_greasepencil_delete"},
    {CTX_MODE_EDIT_METABALL, "MBALL_OT_duplicate_metaelems", "MBALL_OT_delete_metaelems", nullptr},
    {CTX_MODE_EDIT_CURVES, "CURVES_OT_duplicate", "CURVES_OT_delete", nullptr},
    {CTX_MODE_EDIT_POINTCLOUD, "POINTCLOUD_OT_duplicate", "POINTCLOUD_OT_delete", nullptr},
    {CTX_MODE_EDIT_LATTICE, nullptr, nullptr, nullptr},
    {CTX_MODE_EDIT_TEXT, nullptr, nullptr, "VIEW3D_MT_edit_font_delete"},
    {CTX_MODE_PARTICLE, nullptr, "PARTICLE_OT_delete", nullptr},
};

static const ModeActions *mode_actions(const bContext *C)
{
  const eContextObjectMode mode = CTX_data_mode_enum(C);
  for (const ModeActions &actions : MODE_ACTIONS) {
    if (actions.mode == mode) {
      return &actions;
    }
  }
  return nullptr;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Selection
 * \{ */

static bool object_has_selection(const bContext *C, const View3D *v3d, Object *ob)
{
  switch (ob->type) {
    case OB_MESH: {
      const BMEditMesh *em = BKE_editmesh_from_object(ob);
      return em && em->bm->totvertsel > 0;
    }
    case OB_CURVES_LEGACY:
    case OB_SURF: {
      const EditNurb *editnurb = id_cast<const Curve *>(ob->data)->editnurb;
      return editnurb && ED_curve_select_check(v3d, editnurb);
    }
    case OB_ARMATURE: {
      const bArmature *arm = id_cast<const bArmature *>(ob->data);
      if (arm->edbo) {
        for (const EditBone &bone : *arm->edbo) {
          if (bone.flag & (BONE_SELECTED | BONE_ROOTSEL | BONE_TIPSEL)) {
            return true;
          }
        }
      }
      return false;
    }
    case OB_MBALL: {
      const MetaBall *mb = id_cast<const MetaBall *>(ob->data);
      if (mb->editelems) {
        for (const MetaElem &element : *mb->editelems) {
          if (element.flag & SELECT) {
            return true;
          }
        }
      }
      return false;
    }
    case OB_LATTICE: {
      const Lattice *lattice = id_cast<const Lattice *>(ob->data);
      if (lattice->editlatt) {
        const Lattice *edit = lattice->editlatt->latt;
        const int points_num = edit->pntsu * edit->pntsv * edit->pntsw;
        for (int i = 0; i < points_num; i++) {
          if (edit->def[i].f1 & SELECT) {
            return true;
          }
        }
      }
      return false;
    }
    case OB_CURVES:
      return ed::curves::has_anything_selected(id_cast<Curves *>(ob->data)->geometry.wrap());
    case OB_POINTCLOUD:
      return ed::pointcloud::has_anything_selected(*id_cast<PointCloud *>(ob->data));
    case OB_GREASE_PENCIL: {
      GreasePencil &grease_pencil = *id_cast<GreasePencil *>(ob->data);
      for (const ed::greasepencil::MutableDrawingInfo &info :
           ed::greasepencil::retrieve_editable_drawings(*CTX_data_scene(C), grease_pencil))
      {
        if (ed::curves::has_anything_selected(info.drawing.strokes())) {
          return true;
        }
      }
      return false;
    }
    default:
      return false;
  }
}

static bool particles_have_selection(const bContext *C)
{
  Object *ob = CTX_data_active_object(C);
  Depsgraph *depsgraph = CTX_data_depsgraph_pointer(C);
  const PTCacheEdit *edit = ob ? PE_get_current(depsgraph, CTX_data_scene(C), ob) : nullptr;
  if (!edit) {
    return false;
  }
  for (int i = 0; i < edit->totpoint; i++) {
    const PTCacheEditPoint &point = edit->points[i];
    if (point.flag & PEP_HIDE) {
      continue;
    }
    for (int k = 0; k < point.totkey; k++) {
      if (point.keys[k].flag & PEK_SELECT) {
        return true;
      }
    }
  }
  return false;
}

static bool has_selection(const bContext *C)
{
  const Scene *scene = CTX_data_scene(C);
  ViewLayer *view_layer = CTX_data_view_layer(C);
  const View3D *v3d = CTX_wm_view3d(C);
  if (!v3d) {
    return false;
  }
  const eContextObjectMode mode = CTX_data_mode_enum(C);
  if (mode == CTX_MODE_OBJECT) {
    BKE_view_layer_synced_ensure(*CTX_data_main(C), scene, view_layer);
    for (const Base &base : *BKE_view_layer_object_bases_get(view_layer)) {
      if (BASE_SELECTED_EDITABLE(v3d, &base)) {
        return true;
      }
    }
    return false;
  }
  if (mode == CTX_MODE_PARTICLE) {
    return particles_have_selection(C);
  }
  for (Object *ob : BKE_view_layer_array_from_objects_in_edit_mode_unique_data(
           *CTX_data_main(C), scene, view_layer, v3d))
  {
    if (object_has_selection(C, v3d, ob)) {
      return true;
    }
  }
  return false;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Waiting for the Drag
 * \{ */

using tool_wait_ios::Input;
using tool_wait_ios::Result;

/** There is only one finger that can drag, so only one copy waits. */
struct CopyWait {
  tool_wait_ios::Wait rules;
  /** Safe to use while this exists: it is removed together with the window. */
  wmWindow *win = nullptr;
  uint64_t area_id = 0;
  eContextObjectMode mode = CTX_MODE_OBJECT;
  bool was_unsaved = false;
  wmEvent press;
  ARegionType *region_type = nullptr;
  void *draw_handle = nullptr;
};
static CopyWait *copy_wait = nullptr;

static ScrArea *wait_area()
{
  const bScreen *screen = WM_window_get_active_screen(copy_wait->win);
  if (!screen) {
    return nullptr;
  }
  for (ScrArea &area : screen->areabase) {
    if (view_target_ios::area_id(area) == copy_wait->area_id) {
      return &area;
    }
  }
  return nullptr;
}

static void copy_wait_draw(const bContext *C, ARegion *region, void * /*customdata*/)
{
  const ScrArea *area = CTX_wm_area(C);
  if (!copy_wait || !area || CTX_data_mode_enum(C) != copy_wait->mode || view_target_ios::area_id(*area) != copy_wait->area_id ||
      region != view_target_ios::active_view(*area))
  {
    return;
  }
  const char *text = IFACE_("Drag to move the copy");
  const uiFontStyle style = ui::style_get()->widget;
  const float unit = UI_SCALE_FAC;
  const int width = ui::fontstyle_string_width(&style, text) + int(24.0f * unit);
  const int height = int(26.0f * unit);
  const rcti *visible = ED_region_visible_rect(region);
  rcti rect;
  rect.xmin = BLI_rcti_cent_x(visible) - width / 2;
  rect.xmax = rect.xmin + width;
  rect.ymin = visible->ymin + int(16.0f * unit);
  rect.ymax = rect.ymin + height;

  float back[4];
  ui::theme::get_color_4fv(TH_BACK, back);
  back[3] = 0.9f;
  uchar color[4];
  ui::theme::get_color_4ubv(TH_TEXT, color);
  color[3] = 255;
  rctf box;
  BLI_rctf_rcti_copy(&box, &rect);
  ui::draw_roundbox_corner_set(ui::CNR_ALL);
  ui::draw_roundbox_4fv(&box, true, float(height) / 2.0f, back);
  ui::FontStyleDrawParams params{};
  params.align = ui::UI_STYLE_TEXT_CENTER;
  ui::fontstyle_draw(&style, &rect, text, strlen(text) + 1, color, &params);
  GPU_blend(GPU_BLEND_NONE);
}

static int copy_wait_handler(bContext *C, const wmEvent *event, void *user_data);

static void copy_wait_free()
{
  if (copy_wait) {
    ED_region_draw_cb_exit(copy_wait->region_type, copy_wait->draw_handle);
    MEM_delete(copy_wait);
    copy_wait = nullptr;
  }
}

/** Also called when a file is opened or a window is closed. */
static void copy_wait_removed(bContext * /*C*/, void * /*user_data*/)
{
  copy_wait_free();
}

/** The handlers of other windows remove themselves when there is nothing to wait for. */
static void copy_wait_end()
{
  if (ScrArea *area = wait_area()) {
    ED_area_tag_redraw(area);
  }
  copy_wait_free();
}

static void handler_remove(wmWindow *win)
{
  WM_event_remove_ui_handler(
      &win->runtime->modalhandlers, copy_wait_handler, copy_wait_removed, nullptr, true);
}

static bool is_on_navigation_gizmo(const ARegion *region, const int mval[2])
{
  if (!region->runtime->gizmo_map) {
    return false;
  }
  const wmGizmoGroup *group = WM_gizmomap_group_find(region->runtime->gizmo_map,
                                                     "VIEW3D_GGT_navigate");
  if (!group) {
    return false;
  }
  for (const wmGizmo &gizmo : group->gizmos) {
    if (gizmo.flag & WM_GIZMO_HIDDEN) {
      continue;
    }
    const float radius = gizmo.scale_basis * UI_SCALE_FAC * 1.1f;
    if (std::hypot(gizmo.matrix_basis[3][0] - float(mval[0]),
                   gizmo.matrix_basis[3][1] - float(mval[1])) <= radius)
    {
      return true;
    }
  }
  return false;
}

/** The view under the finger, unless something else is there. */
static ARegion *view_at(ScrArea *area, const int xy[2])
{
  if (!area || !BLI_rcti_isect_pt(&area->totrct, xy[0], xy[1])) {
    return nullptr;
  }
  ARegion *region = ED_area_find_region_xy_visual(area, RGN_TYPE_ANY, xy);
  if (!region || region->regiontype != RGN_TYPE_WINDOW) {
    return nullptr;
  }
  const int mval[2] = {xy[0] - region->winrct.xmin, xy[1] - region->winrct.ymin};
  return is_on_navigation_gizmo(region, mval) ? nullptr : region;
}

/** To be handled right after the current event, before anything that is already waiting. */
static wmEvent *send_again(wmWindow *win, const wmEvent &event, wmEvent *after)
{
  ListBaseT<wmEvent> &queue = win->runtime->event_queue;
  wmEvent *current = queue.first();
  wmEvent *added = WM_event_add(win, &event);
  added->customdata = nullptr;
  added->customdata_free = false;
  if (!after) {
    after = current;
  }
  if (after && after != added) {
    BLI_remlink(&queue, added);
    BLI_insertlinkafter(&queue, after, added);
  }
  return added;
}

static void copy_move_start(bContext *C, ScrArea *area, wmEvent press, const wmEvent *event)
{
  wmWindow *win = CTX_wm_window(C);
  ARegion *region = view_at(area, press.xy);
  if (!region) {
    return;
  }
  ScrArea *prev_area = CTX_wm_area(C);
  ARegion *prev_region = CTX_wm_region(C);
  CTX_wm_area_set(C, area);
  CTX_wm_region_set(C, region);

  press.mval[0] = press.xy[0] - region->winrct.xmin;
  press.mval[1] = press.xy[1] - region->winrct.ymin;
  wmOperatorType *ot = WM_operatortype_find("TRANSFORM_OT_translate", true);
  PointerRNA ptr = WM_operator_properties_create_ptr(ot);
  RNA_boolean_set(&ptr, "release_confirm", true);
  RNA_boolean_set(&ptr, "use_proportional_edit", false);
  RNA_boolean_set(&ptr, "mirror", false);
  WM_operator_name_call_ptr(C, ot, wm::OpCallContext::InvokeRegionWin, &ptr, &press);
  WM_operator_properties_free(&ptr);

  CTX_wm_area_set(C, prev_area);
  CTX_wm_region_set(C, prev_region);
  /* The finger is already further than where it was put down. */
  send_again(win, *event, nullptr);
}

static Input input_from_event(const wmEvent *event)
{
  if (event->type == LEFTMOUSE) {
    return event->val == KM_RELEASE ? Input::Release : Input::Press;
  }
  if (ELEM(event->type, MOUSEMOVE, INBETWEEN_MOUSEMOVE)) {
    return Input::Move;
  }
  if ((ISMOUSE_BUTTON(event->type) || ISKEYBOARD(event->type)) && event->val != KM_RELEASE) {
    return Input::Other;
  }
  return Input::Ignored;
}

static int copy_wait_handler(bContext *C, const wmEvent *event, void * /*user_data*/)
{
  wmWindow *win = CTX_wm_window(C);
  if (!copy_wait) {
    handler_remove(win);
    return WM_UI_HANDLER_CONTINUE;
  }
  /* A touch in another window ends the waiting, that window may be in another mode. */
  const bool is_window = win == copy_wait->win;
  ScrArea *area = wait_area();
  const bool file_saved = CTX_wm_manager(C)->file_saved != 0;
  copy_wait->was_unsaved |= !file_saved;
  const bool is_valid = area && (!is_window || CTX_data_mode_enum(C) == copy_wait->mode) &&
                        !(copy_wait->was_unsaved && file_saved);

  const Input input = input_from_event(event);
  const bool in_view = is_window && input == Input::Press && view_at(area, event->xy) != nullptr;
  const bool is_drag = copy_wait->rules.is_down() &&
                       WM_event_drag_test(event, copy_wait->press.xy);
  switch (copy_wait->rules.handle(input, is_valid, in_view, is_drag)) {
    case Result::Pass:
      return WM_UI_HANDLER_CONTINUE;
    case Result::Hold:
      if (input == Input::Press) {
        copy_wait->press = *event;
      }
      return WM_UI_HANDLER_BREAK;
    case Result::EndAndPass:
      copy_wait_end();
      handler_remove(win);
      return WM_UI_HANDLER_CONTINUE;
    case Result::EndAndReplay: {
      const wmEvent press = copy_wait->press;
      copy_wait_end();
      handler_remove(win);
      wmEvent *added = send_again(win, press, nullptr);
      send_again(win, *event, added);
      return WM_UI_HANDLER_BREAK;
    }
    case Result::EndAndMove: {
      const wmEvent press = copy_wait->press;
      copy_wait_end();
      handler_remove(win);
      copy_move_start(C, area, press, event);
      return WM_UI_HANDLER_BREAK;
    }
  }
  return WM_UI_HANDLER_CONTINUE;
}

static void copy_wait_begin(bContext *C)
{
  ScrArea *area = CTX_wm_area(C);
  if (copy_wait) {
    copy_wait_end();
  }
  copy_wait = MEM_new<CopyWait>(__func__);
  copy_wait->win = CTX_wm_window(C);
  copy_wait->area_id = view_target_ios::area_id(*area);
  copy_wait->mode = CTX_data_mode_enum(C);
  copy_wait->region_type = BKE_regiontype_from_id(area->type, RGN_TYPE_WINDOW);
  copy_wait->draw_handle = ED_region_draw_cb_activate(
      copy_wait->region_type, copy_wait_draw, nullptr, REGION_DRAW_POST_PIXEL);

  /* Not a modal operator, since the file is not saved automatically while one is running. The
   * handlers aren't for an area or region, so that they can outlive them. */
  ARegion *region = CTX_wm_region(C);
  CTX_wm_area_set(C, nullptr);
  for (wmWindow &win : CTX_wm_manager(C)->windows) {
    handler_remove(&win);
    WM_event_add_ui_handler(C,
                            &win.runtime->modalhandlers,
                            copy_wait_handler,
                            copy_wait_removed,
                            nullptr,
                            eWM_EventHandlerFlag(0));
  }
  CTX_wm_area_set(C, area);
  CTX_wm_region_set(C, region);
  ED_area_tag_redraw(area);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Operators
 *
 * Without undo steps of their own, those are from what they call. Only for the copy of a mesh there
 * is none, so that is added.
 * \{ */

static bool view_poll(bContext *C)
{
  return CTX_wm_window(C) && CTX_wm_view3d(C);
}

static wmOperatorStatus call_in_view(bContext *C, const char *idname)
{
  wmOperatorType *ot = WM_operatortype_find(idname, true);
  if (!ot) {
    return OPERATOR_CANCELLED;
  }
  PointerRNA ptr = WM_operator_properties_create_ptr(ot);
  const wmOperatorStatus status = WM_operator_name_call_ptr(
      C, ot, wm::OpCallContext::ExecRegionWin, &ptr, nullptr);
  WM_operator_properties_free(&ptr);
  return status;
}

static bool duplicate_poll(bContext *C)
{
  const ModeActions *actions = view_poll(C) ? mode_actions(C) : nullptr;
  return actions && actions->duplicate && has_selection(C);
}

static wmOperatorStatus duplicate_exec(bContext *C, wmOperator *op)
{
  const char *idname = mode_actions(C)->duplicate;
  if (!(call_in_view(C, idname) & OPERATOR_FINISHED)) {
    return OPERATOR_CANCELLED;
  }
  if (!(WM_operatortype_find(idname, true)->flag & OPTYPE_UNDO)) {
    /* For meshes Blender leaves that to the move after it. Here the copy is a step of its own. */
    ED_undo_push(C, op->type->name);
  }
  copy_wait_begin(C);
  return OPERATOR_FINISHED;
}

static void VIEW3D_OT_ios_tool_duplicate(wmOperatorType *ot)
{
  ot->name = "Duplicate";
  ot->description = "Copy what is selected. The next drag in the view moves the copy";
  ot->idname = "VIEW3D_OT_ios_tool_duplicate";
  ot->exec = duplicate_exec;
  ot->poll = duplicate_poll;
  ot->flag = OPTYPE_INTERNAL;
}

static bool mirror_poll(bContext *C)
{
  return view_poll(C) && mode_actions(C) && has_selection(C);
}

/** The button only has a list, see `tool_group_corner_hit_ios`. */
static wmOperatorStatus mirror_exec(bContext * /*C*/, wmOperator * /*op*/)
{
  return OPERATOR_CANCELLED;
}

static void VIEW3D_OT_ios_tool_mirror(wmOperatorType *ot)
{
  ot->name = "Mirror";
  ot->description = "Mirror what is selected along an axis of the scene";
  ot->idname = "VIEW3D_OT_ios_tool_mirror";
  ot->exec = mirror_exec;
  ot->poll = mirror_poll;
  ot->flag = OPTYPE_INTERNAL;
}

static wmOperatorStatus mirror_axis_exec(bContext *C, wmOperator *op)
{
  wmOperatorType *ot = WM_operatortype_find("TRANSFORM_OT_mirror", true);
  PointerRNA ptr = WM_operator_properties_create_ptr(ot);
  bool axis[3] = {false, false, false};
  axis[RNA_enum_get(op->ptr, "axis")] = true;
  RNA_boolean_set_array(&ptr, "constraint_axis", axis);
  RNA_enum_set_identifier(C, &ptr, "orient_type", "GLOBAL");
  const wmOperatorStatus status = WM_operator_name_call_ptr(
      C, ot, wm::OpCallContext::ExecRegionWin, &ptr, nullptr);
  WM_operator_properties_free(&ptr);
  return status & OPERATOR_FINISHED ? OPERATOR_FINISHED : OPERATOR_CANCELLED;
}

static void VIEW3D_OT_ios_tool_mirror_axis(wmOperatorType *ot)
{
  static const EnumPropertyItem axis_items[] = {
      {0, "X", 0, "X", ""},
      {1, "Y", 0, "Y", ""},
      {2, "Z", 0, "Z", ""},
      {0, nullptr, 0, nullptr, nullptr},
  };
  ot->name = "Mirror";
  ot->description = "Mirror what is selected along this axis of the scene";
  ot->idname = "VIEW3D_OT_ios_tool_mirror_axis";
  ot->exec = mirror_axis_exec;
  ot->poll = mirror_poll;
  ot->flag = OPTYPE_INTERNAL;
  RNA_def_enum(ot->srna, "axis", axis_items, 0, "Axis", "");
}

static bool delete_poll(bContext *C)
{
  const ModeActions *actions = view_poll(C) ? mode_actions(C) : nullptr;
  if (!actions || (!actions->delete_op && !actions->delete_menu)) {
    return false;
  }
  /* In text, letters before the cursor can be deleted without a selection. */
  return actions->mode == CTX_MODE_EDIT_TEXT || has_selection(C);
}

static wmOperatorStatus delete_exec(bContext *C, wmOperator * /*op*/)
{
  const ModeActions *actions = mode_actions(C);
  if (actions->delete_menu) {
    WM_menu_name_call(C, actions->delete_menu, wm::OpCallContext::InvokeRegionWin);
    return OPERATOR_FINISHED;
  }
  return call_in_view(C, actions->delete_op) & OPERATOR_FINISHED ? OPERATOR_FINISHED :
                                                                   OPERATOR_CANCELLED;
}

static void VIEW3D_OT_ios_tool_delete(wmOperatorType *ot)
{
  ot->name = "Delete";
  ot->description = "Delete what is selected";
  ot->idname = "VIEW3D_OT_ios_tool_delete";
  ot->exec = delete_exec;
  ot->poll = delete_poll;
  ot->flag = OPTYPE_INTERNAL;
}

void view3d_tool_actions_operatortypes_ios()
{
  WM_operatortype_append(VIEW3D_OT_ios_tool_duplicate);
  WM_operatortype_append(VIEW3D_OT_ios_tool_mirror);
  WM_operatortype_append(VIEW3D_OT_ios_tool_mirror_axis);
  WM_operatortype_append(VIEW3D_OT_ios_tool_delete);
}

/** \} */

}  // namespace blender

#endif /* OS_IOS */
