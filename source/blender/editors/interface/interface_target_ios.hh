/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Menus of the iPad's icon bar work on a 3D viewport: they are drawn for it, and what is chosen is
 * done there or not at all. The rules are in `BKE_view_target_ios.hh`.
 *
 * On other platforms this does nothing.
 */

#pragma once

#include "BLI_build_config.hh"

#if OS_IOS
#  include "BKE_view_target_ios.hh"
#endif

namespace blender {
struct bContext;
}

namespace blender::ui {

struct Block;
struct Button;
struct PopupBlockHandle;

#if OS_IOS

using ViewTargetIOS = view_target_ios::Target;
using ViewTargetScopeIOS = view_target_ios::Scope;

/** The target of the menu that this block is in. */
ViewTargetIOS view_target_of_block_ios(const Block *block);
/** The target for a new menu. \param but: What opens it, null for menus opened by an action. */
ViewTargetIOS view_target_for_popup_ios(const bContext *C, const Button *but);
/**
 * True for everything in the menus of the icon bar. The handler of the icon already gets all events
 * for them. One more would look for its button in the viewport that the menu works on, never find
 * it, and block all events: the whole app would be stuck.
 */
bool menu_has_handler_ios(const Block *block);
/** The viewport of an open menu was closed: the menu can only close as well. */
bool view_target_is_gone_ios(const bContext *C, const PopupBlockHandle *menu);
/** See #view_target_ios::clamp_to_view. */
class StartInViewIOS {
  int *xy_ = nullptr;
  int xy_before_[2] = {0, 0};
  int window_id_ = 0;
  bContext *C_;

 public:
  StartInViewIOS(bContext *C, const ViewTargetIOS &target);
  ~StartInViewIOS();
};

#else

struct ViewTargetIOS {};

struct ViewTargetScopeIOS {
  ViewTargetScopeIOS(bContext * /*C*/, const ViewTargetIOS & /*target*/) {}
  bool enter()
  {
    return true;
  }
};

struct StartInViewIOS {
  StartInViewIOS(bContext * /*C*/, const ViewTargetIOS & /*target*/) {}
};

inline ViewTargetIOS view_target_of_block_ios(const Block * /*block*/)
{
  return {};
}

#endif

}  // namespace blender::ui
