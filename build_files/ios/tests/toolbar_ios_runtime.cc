/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* The rules of the iPad's toolbar, see `test_toolbar_ios.py`. */

#include <CoreText/CoreText.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

#include "ED_toolbar_ios.hh"
#include "view3d_tool_wait_ios.hh"

#include "tool_rules.inc"

using namespace blender;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: line %d: %s\n", __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

static bool contains(const rcti &rect, const int x, const int y)
{
  return x >= rect.xmin && x <= rect.xmax && y >= rect.ymin && y <= rect.ymax;
}

/** In points: a 3D view with a toolbar of this many buttons, on both sides. */
static void bar(const int buttons, const int view_width, const int view_height)
{
  const int gap = 8, width = 72;
  /* Two units of space between buttons, and around them as in the bar. */
  const int content = buttons * 60 + (buttons - 1) * 3 + 8;
  for (const bool is_right : {false, true}) {
    const rcti strip = is_right ? rcti{view_width - width, view_width - 1, 0, view_height - 1} :
                                  rcti{0, width - 1, 0, view_height - 1};
    const rcti rect = toolbar_ios::bar_rect(strip, is_right, gap, content);
    const int height = rect.ymax - rect.ymin + 1;
    CHECK(rect.xmax - rect.xmin == strip.xmax - strip.xmin);
    CHECK(rect.ymax == view_height - 1 - gap);
    CHECK(is_right ? rect.xmax == view_width - 1 - gap : rect.xmin == gap);
    CHECK(height == std::min(content, view_height - 2 * gap));
    const int x = (rect.xmin + rect.xmax) / 2;
    /* Just inside, below, above and beside. */
    CHECK(contains(rect, x, rect.ymin) && contains(rect, x, rect.ymax));
    CHECK(!contains(rect, x, rect.ymin - 1) && !contains(rect, x, rect.ymax + 1));
    CHECK(!contains(rect, rect.xmin - 1, rect.ymax - 20) && !contains(rect, rect.xmax + 1, rect.ymax - 20));
    if (content <= view_height - 2 * gap) {
      CHECK(height == content);
    }
    else {
      CHECK(rect.ymin == gap && height < content);
    }
  }
  printf("%s\n", content <= view_height - 2 * gap ? "fits" : "scrolls");
}

static void rules()
{
  using namespace toolbar_ios;
  /* Nothing known about the buttons yet, or no space at all. */
  const rcti strip = {0, 71, 0, 999};
  CHECK(bar_rect(strip, false, 8, 0).ymin == 8);
  const rcti low = {0, 71, 0, 10};
  CHECK(bar_rect(low, false, 8, 500).ymin == 0 && bar_rect(low, false, 8, 500).xmin == 0);

  /* The width: a file from a computer is only shown narrow, a choice on the iPad is kept. */
  CHECK(WIDTH == 58);
  for (const short sizex : {30, 58, 72, 120, 300}) {
    for (const short sizey : {0, 20, 800, 2000}) {
      CHECK(shown_width(sizex, sizey) == WIDTH);
    }
    /* A chosen width is kept, unless the buttons don't fit in it. */
    CHECK(shown_width(sizex, WIDTH_IS_CHOSEN) == std::max<int>(sizex, WIDTH));
  }
  CHECK(WIDTH_IS_CHOSEN < 0);

  /* Icon and name are together in the middle. */
  for (const int lines : {1, 2}) {
    const auto stack = ui::tool_ios::stack(120.0f, lines, 2.0f);
    const float name_ymin = stack.name_ymax - float(lines) * ui::tool_ios::LINE_HEIGHT * 2.0f;
    const float icon_ymax = stack.icon_ymin + ui::tool_ios::ICON_SIZE * 2.0f;
    CHECK(name_ymin >= 0.0f && std::abs(name_ymin - (120.0f - icon_ymax)) < 0.01f);
    CHECK(stack.icon_ymin > stack.name_ymax);
  }
}

/** Reads names, writes their lines. With the font of the interface. */
static void names(const char *font_path)
{
  CFStringRef path = CFStringCreateWithCString(nullptr, font_path, kCFStringEncodingUTF8);
  CFURLRef url = CFURLCreateWithFileSystemPath(nullptr, path, kCFURLPOSIXPathStyle, false);
  CFArrayRef fonts = CTFontManagerCreateFontDescriptorsFromURL(url);
  CHECK(fonts && CFArrayGetCount(fonts) > 0);
  CTFontRef font = CTFontCreateWithFontDescriptor(
      CTFontDescriptorRef(CFArrayGetValueAtIndex(fonts, 0)), 11.0, nullptr);
  const auto width_of = [&](const std::string &text) {
    CFStringRef string = CFStringCreateWithCString(nullptr, text.c_str(), kCFStringEncodingUTF8);
    CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(
        nullptr, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(attributes, kCTFontAttributeName, font);
    CTLineRef line = CTLineCreateWithAttributedString(
        CFAttributedStringCreate(nullptr, string, attributes));
    return float(CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr));
  };
  const float available = toolbar_ios::BUTTON_WIDTH - 2.0f * ui::tool_ios::NAME_MARGIN;
  for (std::string name; std::getline(std::cin, name);) {
    const auto fit = ui::tool_ios::fit_name(name, available, width_of);
    CHECK(fit.lines_num == 1 || fit.lines_num == 2);
    std::string all;
    for (int i = 0; i < fit.lines_num; i++) {
      CHECK(!fit.lines[i].empty() && width_of(fit.lines[i]) * fit.scale <= available);
      all += (i ? "|" : "") + fit.lines[i];
    }
    printf("%.2f %s\n", fit.scale, all.c_str());
  }
}

static void waiting()
{
  using namespace tool_wait_ios;
  const auto events = [](std::initializer_list<std::tuple<Input, bool, bool>> list, Result expected) {
    Wait wait;
    size_t i = 0;
    for (const auto &[input, in_view, is_drag] : list) {
      const Result result = wait.handle(input, true, in_view, is_drag);
      const bool is_end = result != Result::Pass && result != Result::Hold;
      CHECK(is_end == (++i == list.size() && expected != Result::Pass));
      if (is_end) {
        CHECK(result == expected);
      }
    }
  };
  using I = Input;
  /* A drag moves the copy, also after navigating with two fingers and pointing. */
  events({{I::Press, true, false}, {I::Move, false, false}, {I::Move, false, true}}, Result::EndAndMove);
  events({{I::Ignored, false, false}, {I::Move, false, true}, {I::Ignored, false, false},
          {I::Press, true, false}, {I::Ignored, false, false}, {I::Move, false, true}},
         Result::EndAndMove);
  /* A tap in the view selects as always, and nothing of it is lost. */
  events({{I::Press, true, false}, {I::Release, false, false}}, Result::EndAndReplay);
  events({{I::Press, true, false}, {I::Move, false, false}, {I::Release, false, false}},
         Result::EndAndReplay);
  /* On a button, another editor or a gizmo, and keys, also those for undo. */
  events({{I::Press, false, false}}, Result::EndAndPass);
  events({{I::Other, false, false}}, Result::EndAndPass);
  events({{I::Press, true, false}, {I::Other, false, false}}, Result::EndAndPass);
  /* The finger that tapped on Duplicate is lifted. */
  events({{I::Release, false, false}, {I::Ignored, false, false}}, Result::Pass);

  /* Saved, in another mode, or the viewport was closed: nothing is moved any more. */
  for (const I input : {I::Press, I::Move, I::Release, I::Other, I::Ignored}) {
    Wait wait;
    CHECK(wait.handle(input, false, true, true) == Result::EndAndPass);
    Wait down;
    CHECK(down.handle(I::Press, true, true, false) == Result::Hold);
    const Result result = down.handle(input, false, true, true);
    CHECK(result == (input == I::Release ? Result::EndAndReplay : Result::EndAndPass));
  }
}

int main(int argc, char **argv)
{
  const std::string name = argc > 1 ? argv[1] : "";
  if (name == "bar") {
    for (int i = 2; i + 2 < argc; i += 3) {
      bar(atoi(argv[i]), atoi(argv[i + 1]), atoi(argv[i + 2]));
    }
  }
  else if (name == "rules") {
    rules();
  }
  else if (name == "names") {
    names(argv[2]);
  }
  else if (name == "waiting") {
    waiting();
  }
  else {
    return 1;
  }
  return 0;
}
