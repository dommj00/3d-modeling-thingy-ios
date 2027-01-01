/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Menus of the iPad's icon bar, see `interface_target_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <limits>

#  include "BLI_math_vector_c.hh"

#  include "BKE_context.hh"

#  include "RNA_types.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "interface_intern.hh"
#  include "interface_target_ios.hh"

namespace blender::ui {

ViewTargetIOS view_target_of_block_ios(const Block *block)
{
  return block && block->handle ? block->handle->target_ios : ViewTargetIOS{};
}

ViewTargetIOS view_target_for_popup_ios(const bContext *C, const Button *but)
{
  if (but == nullptr) {
    return view_target_ios::running_target();
  }
  if (but->block->handle) {
    return but->block->handle->target_ios;
  }
  const PointerRNA *ptr = but->context ?
                              CTX_store_ptr_lookup(but->context, "ios_target_area", nullptr) :
                              nullptr;
  if (ptr == nullptr) {
    return {};
  }
  /* The bar may still show another viewport than the one it would work on now. Then the menu is
   * empty and closes, instead of doing something in a viewport that wasn't shown. */
  const bScreen *screen = CTX_wm_screen(C);
  const ViewTargetIOS target = view_target_ios::current(screen);
  if (view_target_ios::find(screen, target).area == ptr->data) {
    return target;
  }
  constexpr uint64_t none = std::numeric_limits<uint64_t>::max();
  return {none, none};
}

bool menu_has_handler_ios(const Block *block)
{
  return bool(view_target_of_block_ios(block));
}

bool view_target_is_gone_ios(const bContext *C, const PopupBlockHandle *menu)
{
  return menu->target_ios && !view_target_ios::find(CTX_wm_screen(C), menu->target_ios);
}

StartInViewIOS::StartInViewIOS(bContext *C, const ViewTargetIOS &target) : C_(C)
{
  wmWindow *window = CTX_wm_window(C);
  const view_target_ios::Place place = view_target_ios::find(window ? CTX_wm_screen(C) : nullptr,
                                                             target);
  if (!place || window->runtime->eventstate == nullptr) {
    return;
  }
  window_id_ = window->winid;
  xy_ = window->runtime->eventstate->xy;
  copy_v2_v2_int(xy_before_, xy_);
  view_target_ios::clamp_to_view(*place.region, int(8.0f * UI_SCALE_FAC), xy_);
}

StartInViewIOS::~StartInViewIOS()
{
  if (xy_ == nullptr) {
    return;
  }
  /* The action may have closed the window. */
  if (const wmWindowManager *wm = CTX_wm_manager(C_)) {
    for (const wmWindow &window : wm->windows) {
      if (window.winid == window_id_ && window.runtime->eventstate &&
          window.runtime->eventstate->xy == xy_)
      {
        copy_v2_v2_int(xy_, xy_before_);
      }
    }
  }
}

}  // namespace blender::ui

#endif /* OS_IOS */
