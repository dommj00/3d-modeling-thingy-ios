/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spview3d
 *
 * What the Duplicate button of the iPad's toolbar does with touches while the new copy waits to be
 * dragged. Only the rules, so they can be tested without a window.
 */

#pragma once

namespace blender::tool_wait_ios {

enum class Input {
  /** One finger, Pencil or the left mouse button. */
  Press,
  Move,
  Release,
  /** Other buttons and all keys, also the ones that a gesture for undo sends. */
  Other,
  /** Two fingers that navigate, pointing without touching, timers. */
  Ignored,
};

enum class Result {
  /** Goes on to whatever is there. */
  Pass,
  /** Not decided yet, so nothing else gets it. */
  Hold,
  /** The waiting is over, and the event goes on as always. */
  EndAndPass,
  /** The waiting is over. It was a tap: send the press that was held and this release again. */
  EndAndReplay,
  /** The waiting is over. Move the copy with this finger, starting where it was put down. */
  EndAndMove,
};

class Wait {
  bool is_down_ = false;

 public:
  bool is_down() const
  {
    return is_down_;
  }

  /**
   * \param is_valid: The mode is the same, the file wasn't saved and the viewport is still there.
   * \param in_view: On the scene in the viewport of the toolbar, not on a button or gizmo.
   * \param is_drag: Moved far enough since the press.
   */
  Result handle(const Input input, const bool is_valid, const bool in_view, const bool is_drag)
  {
    if (!is_valid) {
      /* What was held is a tap that is not lost, if it ends now. */
      return is_down_ && input == Input::Release ? Result::EndAndReplay : Result::EndAndPass;
    }
    switch (input) {
      case Input::Press:
        if (!in_view) {
          return Result::EndAndPass;
        }
        is_down_ = true;
        return Result::Hold;
      case Input::Move:
        if (!is_down_) {
          return Result::Pass;
        }
        return is_drag ? Result::EndAndMove : Result::Hold;
      case Input::Release:
        return is_down_ ? Result::EndAndReplay : Result::Pass;
      case Input::Other:
        return Result::EndAndPass;
      case Input::Ignored:
        break;
    }
    return Result::Pass;
  }
};

}  // namespace blender::tool_wait_ios
