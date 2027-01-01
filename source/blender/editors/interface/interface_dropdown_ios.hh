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
/** The arrows at the ends of a long menu can be hit up to here, they are drawn smaller. */
constexpr float ARROW_HEIGHT = 30.0f;
/** Per second, while an arrow is held for longer than `ARROW_HOLD` seconds. */
constexpr float ARROW_SPEED = 500.0f;
constexpr double ARROW_HOLD = 0.4;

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
  /** Where the last drag ended, until the next touch or move. */
  bool has_ended = false;
  int end_xy[2] = {0, 0};
  /** Pressed on an arrow: 1 for the one at the bottom, -1 for the one at the top. */
  int arrow = 0;
  bool arrow_is_held = false;
};

/**
 * After a drag the pointer stays where the finger was lifted. What is there wasn't touched, so it
 * is not used, highlighted or opened.
 */
inline bool drag_ended_at(const Touch &touch, const int xy[2])
{
  return touch.has_ended && touch.end_xy[0] == xy[0] && touch.end_xy[1] == xy[1];
}

/**
 * Which arrow is at `y`, see #Touch.arrow. Next to the arrow only a row that is cut off by it
 * counts as the arrow, others can be used.
 *
 * \param arrow_height: How much the menu itself keeps free of rows for the arrow.
 * \param row: What is at `y`, null if nothing.
 */
inline int arrow_at(const rctf &menu,
                    const float y,
                    const bool has_top,
                    const bool has_bottom,
                    const float arrow_height,
                    const float touch_height,
                    const rctf *row)
{
  if (has_bottom) {
    const float end = menu.ymin + arrow_height;
    if (y < end || (y < menu.ymin + touch_height && row && row->ymin < end)) {
      return 1;
    }
  }
  if (has_top) {
    const float end = menu.ymax - arrow_height;
    if (y > end || (y > menu.ymax - touch_height && row && row->ymax > end)) {
      return -1;
    }
  }
  return 0;
}

inline void arrow_press(Touch &touch, const int xy[2], const int arrow)
{
  touch = {};
  touch.is_down = true;
  touch.start_xy[0] = xy[0];
  touch.start_xy[1] = touch.last_y = xy[1];
  touch.arrow = arrow;
}

/** For a tap: what is visible, with one row of it still there to go on from. */
inline int arrow_page(const rctf &menu, const float arrow_height, const float row_height)
{
  return int(std::max(menu.ymax - menu.ymin - 2.0f * arrow_height - row_height, row_height));
}

/** How far to scroll while the finger stays on the arrow. */
inline int arrow_hold(Touch &touch, const double duration, const double delta, const float speed)
{
  if (!touch.arrow || duration < ARROW_HOLD) {
    return 0;
  }
  touch.arrow_is_held = true;
  /* After a slow redraw it goes on from there, instead of skipping rows. */
  return touch.arrow * std::max(1, int(speed * float(std::min(delta, 0.05))));
}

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
        if (drag_ended_at(touch, xy)) {
          return TouchResult::Handled;
        }
        touch.has_ended = false;
        return TouchResult::Pass;
      }
      if (!touch.is_drag) {
        if (std::hypot(float(xy[0] - touch.start_xy[0]), float(xy[1] - touch.start_xy[1])) <=
            drag_distance)
        {
          return touch.arrow ? TouchResult::Handled : TouchResult::Pass;
        }
        /* Start from here, so the rows don't jump. */
        touch.is_drag = true;
        touch.arrow = 0;
        touch.last_y = xy[1];
      }
      *r_scroll = xy[1] - touch.last_y;
      touch.last_y = xy[1];
      return TouchResult::Handled;
    case TouchEvent::Release: {
      const Touch before = touch;
      touch = {};
      if (before.is_drag || before.arrow) {
        touch.has_ended = true;
        touch.end_xy[0] = xy[0];
        touch.end_xy[1] = xy[1];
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
