/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* The real iPad text sizes, on a real `uiStyle`. See `test_text_ios_runtime.py`. */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "interface_text_ios.hh"

using namespace blender;
using namespace blender::ui::text_ios;

static std::string current;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

static bool near(const float a, const float b)
{
  return std::abs(a - b) < 0.01f;
}

static uiStyle blender_style()
{
  uiStyle style = {};
  style.paneltitle.points = style.grouplabel.points = 11.0f;
  style.widget.points = style.tooltip.points = 11.0f;
  return style;
}

/** Points on the screen for every row of the design. */
static void case_table()
{
  uiStyle style = blender_style();
  style_apply(style);
  const auto on_screen = [&](const Role role) {
    return style.widget.points * role_scale(role) * SCREEN_POINTS;
  };
  CHECK(near(on_screen(Role::PanelTitle), 16.0f) && role_is_bold(Role::PanelTitle));
  CHECK(near(on_screen(Role::SectionTitle), 15.0f) && role_is_bold(Role::SectionTitle));
  CHECK(near(on_screen(Role::MenuRow), 16.0f) && !role_is_bold(Role::MenuRow));
  CHECK(near(on_screen(Role::MenuTitle), 13.0f) && role_is_secondary(Role::MenuTitle));
  CHECK(near(on_screen(Role::Normal), 14.0f) && !role_is_secondary(Role::Normal));
  CHECK(near(on_screen(Role::SettingName), 13.0f) && role_is_secondary(Role::SettingName));
  CHECK(near(on_screen(Role::Value), 13.0f) && !role_is_secondary(Role::Value));
  CHECK(near(on_screen(Role::Tool), 12.0f));
  CHECK(near(on_screen(Role::Tab), 11.0f));
  CHECK(near(on_screen(Role::StatusBar), 13.0f));
  /* Titles of the panels inside an editor, and tooltips. */
  CHECK(near(style.paneltitle.points * SCREEN_POINTS, 14.0f));
  CHECK(near(style.tooltip.points * SCREEN_POINTS, 13.0f));
}

/** Text gets smaller before it is cut off, but never smaller than it was. */
static void case_fit()
{
  const Role roles[] = {Role::Normal, Role::PanelTitle, Role::SectionTitle, Role::MenuRow,
                        Role::MenuTitle, Role::SettingName, Role::Value, Role::Tool,
                        Role::StatusBar};
  for (const Role role : roles) {
    for (int text = 1; text < 400; text += 7) {
      /* Widths grow with the size. */
      const float width = text * role_scale(role);
      const float former_width = text * former_scale(role);
      for (int available = -5; available < 500; available += 3) {
        const float factor = fit_factor(role, width, available);
        CHECK(factor > 0.0f && factor <= 1.0f);
        if (width <= available) {
          CHECK(factor == 1.0f);
        }
        /* Could be read in full before, so it still can. */
        if (former_width <= available * 0.994f) {
          CHECK(width * factor <= available + 0.001f);
        }
        CHECK(role_scale(role) * factor >=
              std::min(former_scale(role), role_scale(role)) - 0.0001f);
      }
    }
  }
  CHECK(fit_factor(Role::Normal, 0.0f, 0.0f) == 1.0f);
}

static void case_once()
{
  UserDef *user = static_cast<UserDef *>(calloc(1, sizeof(UserDef)));
  uiStyle style = blender_style();
  style_apply_once(*user, style);
  CHECK(near(style.widget.points, 11.3131f) && user->flag == USER_FLAG_IOS_TEXT);

  /* Blender's sizes chosen after that stay. */
  style = blender_style();
  style_apply_once(*user, style);
  CHECK(style.widget.points == 11.0f && style.paneltitle.points == 11.0f);

  /* Any size changed by the user. */
  for (int i = 0; i < 4; i++) {
    user->flag = eUserPref_Flag(0);
    style = blender_style();
    uiFontStyle *styles[] = {&style.paneltitle, &style.grouplabel, &style.widget, &style.tooltip};
    styles[i]->points = 12.0f;
    style_apply_once(*user, style);
    CHECK(styles[i]->points == 12.0f && styles[(i + 1) % 4]->points == 11.0f);
    CHECK(user->flag & USER_FLAG_IOS_TEXT);
  }
  free(user);
}

int main(int /*argc*/, char **argv)
{
  current = argv[1];
  if (current == "table") {
    case_table();
  }
  else if (current == "fit") {
    case_fit();
  }
  else if (current == "once") {
    case_once();
  }
  else {
    return 1;
  }
  printf("PASS: %s\n", current.c_str());
  return 0;
}
