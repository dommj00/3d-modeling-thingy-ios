/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * The rules of menus on the iPad: how high rows are, what a finger does, and where a submenu goes.
 * Only plain numbers, so they can be tested without a window. Hooks are in
 * `interface_dropdown_button_ios.hh`.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "DNA_vec_types.h"

#include "interface_popup_fit_ios.hh"

namespace blender::ui::dropdown_ios {

/** In points on the screen. */
constexpr float ROW_HEIGHT = 44.0f;
constexpr float MENU_WIDTH = 260.0f;
constexpr float POPOVER_WIDTH = 300.0f;
constexpr float TITLE_HEIGHT = 30.0f;
/** A finger that moves further than this scrolls, and doesn't pick what is below it. */
constexpr float DRAG_DISTANCE = 12.0f;

struct Range {
  float ymin, ymax;
  /** Zero for what can keep its height. */
  float min_height;
};

/**
 * Makes rows higher without moving anything over something else: everything that is at the same
 * height gets the same change, so columns stay lined up. The top stays where it is.
 */
class RowStretch {
  struct Step {
    /** Going down from `top`. */
    float top, bottom, new_top, new_bottom;
  };
  std::vector<Step> steps_;

 public:
  explicit RowStretch(const std::vector<Range> &ranges)
  {
    std::vector<float> edges;
    for (const Range &range : ranges) {
      edges.push_back(range.ymin);
      edges.push_back(range.ymax);
    }
    std::sort(edges.begin(), edges.end(), std::greater<float>());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    for (size_t i = 1; i < edges.size(); i++) {
      const float top = edges[i - 1], bottom = edges[i];
      float factor = 1.0f;
      for (const Range &range : ranges) {
        if (range.ymin <= bottom && range.ymax >= top && range.ymax > range.ymin) {
          factor = std::max(factor, range.min_height / (range.ymax - range.ymin));
        }
      }
      const float new_top = steps_.empty() ? top : steps_.back().new_bottom;
      const float height = factor > 1.0f ? std::ceil((top - bottom) * factor) : top - bottom;
      steps_.push_back({top, bottom, new_top, new_top - height});
    }
  }

  float operator()(const float y) const
  {
    if (steps_.empty() || y >= steps_.front().top) {
      return y;
    }
    for (const Step &step : steps_) {
      if (y >= step.bottom) {
        const float factor = (step.top - y) / (step.top - step.bottom);
        return step.new_top + (step.new_bottom - step.new_top) * factor;
      }
    }
    return y + steps_.back().new_bottom - steps_.back().bottom;
  }
};

/** A finger, Pencil or mouse button that is down in a menu. */
struct Touch {
  bool is_down = false;
  bool is_drag = false;
  int start_xy[2] = {0, 0};
  int last_y = 0;
};

enum class TouchEvent { Press, Move, Release };
enum class TouchResult {
  /** The menu and its rows handle it as always. */
  Pass,
  Handled,
  /** Close this menu and all menus it was opened from. */
  Close,
};

/**
 * \param is_submenu: Drawn over the menu it was opened from.
 * \param can_drag: False if something that uses drags itself is below the finger.
 * \param r_scroll: How far to move the rows.
 */
inline TouchResult touch_handle(Touch &touch,
                                const TouchEvent event,
                                const int xy[2],
                                const bool inside,
                                const bool is_submenu,
                                const bool is_popover,
                                const bool can_drag,
                                const float drag_distance,
                                int *r_scroll)
{
  *r_scroll = 0;
  switch (event) {
    case TouchEvent::Press:
      touch = {};
      if (!inside) {
        return is_submenu ? TouchResult::Close : TouchResult::Pass;
      }
      touch.is_down = !is_popover || can_drag;
      touch.start_xy[0] = xy[0];
      touch.start_xy[1] = touch.last_y = xy[1];
      return TouchResult::Pass;
    case TouchEvent::Move:
      if (!touch.is_down) {
        return TouchResult::Pass;
      }
      if (!touch.is_drag) {
        if (std::hypot(float(xy[0] - touch.start_xy[0]), float(xy[1] - touch.start_xy[1])) <=
            drag_distance)
        {
          return TouchResult::Pass;
        }
        /* Start from here, so the rows don't jump. */
        touch.is_drag = true;
        touch.last_y = xy[1];
      }
      *r_scroll = xy[1] - touch.last_y;
      touch.last_y = xy[1];
      return TouchResult::Handled;
    case TouchEvent::Release: {
      const Touch before = touch;
      touch = {};
      if (before.is_drag) {
        return TouchResult::Handled;
      }
      /* The finger that opened the menu, now over one of its rows. */
      return (inside && !before.is_down && !is_popover) ? TouchResult::Handled : TouchResult::Pass;
    }
  }
  return TouchResult::Pass;
}

/**
 * How far to move a submenu so it covers the menu it was opened from: the top left corners are at
 * the same place, unless that is outside of `low..high`.
 */
inline void submenu_offset(const rctf &parent,
                           const rctf &menu,
                           const float low[2],
                           const float high[2],
                           float r_offset[2])
{
  const float x = parent.xmin - menu.xmin;
  const float y = parent.ymax - menu.ymax;
  r_offset[0] = std::max(std::min(x, high[0] - menu.xmax), low[0] - menu.xmin);
  r_offset[1] = y + popup_fit_offset_ios(menu.ymin + y, menu.ymax + y, low[1], high[1]);
}

}  // namespace blender::ui::dropdown_ios
