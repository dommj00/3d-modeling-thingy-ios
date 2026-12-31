/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 * What a finger's first movement means, and how a list goes on after a quick swipe. The menu rule
 * (#touch_handle) does the following of the finger; nothing here depends on Blender.
 */

#pragma once

#include <cmath>

namespace blender::ui {

enum class SwipeUse {
  /** The list follows the finger. */
  Scroll,
  /** The button under the finger gets the press and follows the finger itself. */
  Button,
  /** Neither: the swipe must not press anything. */
  Nothing,
};

/** \param sideways_button: A number, a slider or a tool group, which use a sideways drag. */
inline SwipeUse swipe_use(const int dx,
                          const int dy,
                          const bool can_scroll,
                          const bool sideways_button)
{
  if (std::abs(dy) >= std::abs(dx)) {
    return can_scroll ? SwipeUse::Scroll : SwipeUse::Nothing;
  }
  return sideways_button ? SwipeUse::Button : SwipeUse::Nothing;
}

/** How fast the finger was moving at the end, from the last tenth of a second. */
struct SwipeSpeed {
  static constexpr int SIZE = 8;
  double time[SIZE] = {};
  int y[SIZE] = {};
  int count = 0;

  void add(const double now, const int position)
  {
    time[count % SIZE] = now;
    y[count % SIZE] = position;
    count++;
  }

  /** Pixels per second; zero if the finger rested before it was lifted. */
  float at(const double now) const
  {
    if (count < 2) {
      return 0.0f;
    }
    const int last = (count - 1) % SIZE;
    if (now - time[last] > 0.08) {
      return 0.0f;
    }
    int first = last;
    for (int i = 2; i <= (count < SIZE ? count : SIZE); i++) {
      const int index = (count - i) % SIZE;
      if (time[last] - time[index] > 0.1) {
        break;
      }
      first = index;
    }
    const double duration = time[last] - time[first];
    return duration > 0.004 ? float((y[last] - y[first]) / duration) : 0.0f;
  }
};

/**
 * One step of the scrolling that goes on by itself.
 * \return how far to move, and slows \a speed down. Zero speed means it has stopped.
 */
inline float swipe_glide_step(float &speed, const float duration, const float stop_speed)
{
  const float moved = speed * duration;
  speed *= std::exp(-4.0f * duration);
  if (std::abs(speed) < stop_speed) {
    speed = 0.0f;
  }
  return moved;
}

}  // namespace blender::ui
