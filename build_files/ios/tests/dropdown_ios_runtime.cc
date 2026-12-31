/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* The real rules of iPad menus. See `test_dropdown_ios_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <string>

#include "interface_dropdown_ios.hh"

using namespace blender;
using namespace blender::ui::dropdown_ios;

static std::string current;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

/* Two pixels are one point. */
constexpr float ROW = 49.5f, HIGH = 88.0f, LINE = 17.0f;

static void case_rows()
{
  /* Title, rows with separators at other places in the second column, a big preview below. */
  std::vector<Range> ranges;
  float y = 0.0f;
  ranges.push_back({y - 60, y, 0});
  y -= 60;
  for (int i = 0; i < 30; i++) {
    ranges.push_back({y - ROW, y, HIGH});
    y -= ROW;
    if (i % 4 == 3) {
      ranges.push_back({y - LINE, y, 0});
      y -= LINE;
    }
  }
  const float bottom_left = y;
  y = -60;
  for (int i = 0; i < 25; i++) {
    ranges.push_back({y - ROW, y, HIGH});
    y -= ROW;
  }
  ranges.push_back({bottom_left - 200, bottom_left, HIGH});
  const RowStretch stretch(ranges);
  CHECK(stretch(0) == 0 && stretch(10) == 10);
  for (const Range &a : ranges) {
    const float height = stretch(a.ymax) - stretch(a.ymin);
    CHECK(height >= a.min_height - 0.01f && height >= a.ymax - a.ymin - 0.01f);
    for (const Range &b : ranges) {
      /* What was below something still is. */
      if (b.ymax <= a.ymin) {
        CHECK(stretch(b.ymax) <= stretch(a.ymin) + 0.01f);
      }
      /* What was next to something still is. */
      if (b.ymax == a.ymax) {
        CHECK(stretch(b.ymax) == stretch(a.ymax));
      }
    }
  }
  const Range preview = ranges.back();
  CHECK(std::abs(stretch(preview.ymax) - stretch(preview.ymin) - 200) < 0.01f);

  /* A plain menu: the rows are as high as asked for, and doing it again changes nothing. */
  std::vector<Range> plain, again;
  for (int i = 0; i < 12; i++) {
    plain.push_back({-ROW * (i + 1), -ROW * i, HIGH});
  }
  const RowStretch once(plain);
  for (const Range &range : plain) {
    again.push_back({once(range.ymin), once(range.ymax), HIGH});
    CHECK(again.back().ymax - again.back().ymin == HIGH);
  }
  const RowStretch twice(again);
  for (const Range &range : again) {
    CHECK(twice(range.ymin) == range.ymin && twice(range.ymax) == range.ymax);
  }
  CHECK(RowStretch({})(-5.0f) == -5.0f);
  CHECK(RowStretch({{-5, -5, HIGH}})(-9.0f) == -9.0f);
}

static TouchResult send(Touch &touch,
                        const TouchEvent event,
                        const int x,
                        const int y,
                        int *scroll,
                        const bool inside = true,
                        const bool submenu = false,
                        const bool popover = false,
                        const bool can_drag = true)
{
  const int xy[2] = {x, y};
  return touch_handle(touch, event, xy, inside, submenu, popover, can_drag, 24.0f, scroll);
}

static void case_touch()
{
  int scroll;
  /* A tap, with a finger that isn't perfectly still. */
  Touch touch;
  CHECK(send(touch, TouchEvent::Press, 100, 100, &scroll) == TouchResult::Pass);
  CHECK(send(touch, TouchEvent::Move, 110, 115, &scroll) == TouchResult::Pass && scroll == 0);
  CHECK(send(touch, TouchEvent::Release, 110, 115, &scroll) == TouchResult::Pass);

  /* A drag scrolls by what the finger moves, and never picks, wherever it ends. */
  for (const int end : {100, 130, 400, -300}) {
    CHECK(send(touch, TouchEvent::Press, 100, 100, &scroll) == TouchResult::Pass);
    CHECK(send(touch, TouchEvent::Move, 100, 130, &scroll) == TouchResult::Handled);
    CHECK(scroll == 0);
    CHECK(send(touch, TouchEvent::Move, 100, 140, &scroll) == TouchResult::Handled);
    CHECK(scroll == 10);
    CHECK(send(touch, TouchEvent::Move, 100, end, &scroll) == TouchResult::Handled);
    CHECK(scroll == end - 140);
    CHECK(send(touch, TouchEvent::Release, 100, end, &scroll) == TouchResult::Handled);
    CHECK(!touch.is_down && !touch.is_drag);
  }
  /* Sideways too. */
  send(touch, TouchEvent::Press, 100, 100, &scroll);
  CHECK(send(touch, TouchEvent::Move, 140, 100, &scroll) == TouchResult::Handled && scroll == 0);
  CHECK(send(touch, TouchEvent::Release, 140, 100, &scroll) == TouchResult::Handled);

  /* The finger that opened the menu is lifted over a row. */
  CHECK(send(touch, TouchEvent::Release, 5, 5, &scroll) == TouchResult::Handled);
  CHECK(send(touch, TouchEvent::Release, 5, 5, &scroll, false) == TouchResult::Pass);
  /* A mouse that only points. */
  CHECK(send(touch, TouchEvent::Move, 900, 900, &scroll) == TouchResult::Pass);

  /* Outside: Blender closes the first menu, submenus close with everything below them. */
  CHECK(send(touch, TouchEvent::Press, 5, 5, &scroll, false) == TouchResult::Pass);
  CHECK(send(touch, TouchEvent::Press, 5, 5, &scroll, false, true) == TouchResult::Close);

  /* Pop-overs: a slider keeps its drag, between controls it scrolls. */
  send(touch, TouchEvent::Press, 0, 0, &scroll, true, false, true, false);
  CHECK(send(touch, TouchEvent::Move, 0, 90, &scroll, true, false, true, false) ==
        TouchResult::Pass);
  CHECK(send(touch, TouchEvent::Release, 0, 90, &scroll, true, false, true, false) ==
        TouchResult::Pass);
  send(touch, TouchEvent::Press, 0, 0, &scroll, true, false, true, true);
  CHECK(send(touch, TouchEvent::Move, 0, 90, &scroll, true, false, true, true) ==
        TouchResult::Handled);
}

static void check_covers(rctf parent, const float width, const float height)
{
  const float low[2] = {10, 10}, high[2] = {1630, 2300};
  /* Three levels deep. */
  for (int level = 0; level < 3; level++) {
    /* Where Blender would put it, beside the row. */
    const rctf menu = {parent.xmax, parent.xmax + width + level * 40, 100 - height, 100};
    float offset[2];
    submenu_offset(parent, menu, low, high, offset);
    const rctf placed = {menu.xmin + offset[0],
                         menu.xmax + offset[0],
                         menu.ymin + offset[1],
                         menu.ymax + offset[1]};
    CHECK(placed.xmin >= low[0] && placed.xmax <= high[0] && placed.ymax <= high[1]);
    if (height <= high[1] - low[1]) {
      CHECK(placed.ymin >= low[1]);
    }
    if (parent.xmin + width + level * 40 <= high[0]) {
      CHECK(placed.xmin == parent.xmin);
    }
    if (parent.ymax - height >= low[1]) {
      CHECK(placed.ymax == parent.ymax);
    }
    parent = placed;
  }
}

static void case_place()
{
  check_covers({200, 720, 1000, 2200}, 520, 900);
  /* At the right edge, at the bottom, and higher than the screen. */
  check_covers({1100, 1620, 1000, 2200}, 520, 900);
  check_covers({200, 720, 20, 400}, 520, 900);
  check_covers({200, 720, 1000, 2200}, 520, 5000);
}

int main(int /*argc*/, char **argv)
{
  current = argv[1];
  if (current == "rows") {
    case_rows();
  }
  else if (current == "touch") {
    case_touch();
  }
  else if (current == "place") {
    case_place();
  }
  else {
    return 1;
  }
  printf("PASS: %s\n", current.c_str());
  return 0;
}
