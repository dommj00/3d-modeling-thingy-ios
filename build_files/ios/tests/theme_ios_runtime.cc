/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Applies the real iPad colors to Blender's real default theme. See `test_theme_ios_runtime.py`. */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "BKE_theme_ios.hh"
#include "BLO_userdef_default.h"

using namespace blender;
using namespace blender::bke;

static std::string current;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

using Color = const unsigned char *;

static uint32_t rgb(Color c)
{
  return (uint32_t(c[0]) << 16) | (uint32_t(c[1]) << 8) | c[2];
}

static double luminance(const uint32_t color)
{
  double result = 0.0;
  const double weights[3] = {0.2126, 0.7152, 0.0722};
  for (int i = 0; i < 3; i++) {
    const double v = ((color >> (16 - 8 * i)) & 0xff) / 255.0;
    result += weights[i] * (v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4));
  }
  return result;
}

static double contrast(const uint32_t a, const uint32_t b)
{
  const double la = luminance(a) + 0.05, lb = luminance(b) + 0.05;
  return std::max(la, lb) / std::min(la, lb);
}

static uint32_t mix(const uint32_t top, const uint32_t bottom, const double alpha)
{
  uint32_t result = 0;
  for (int shift = 0; shift < 24; shift += 8) {
    const double v = ((top >> shift) & 0xff) * alpha + ((bottom >> shift) & 0xff) * (1.0 - alpha);
    result |= uint32_t(std::lround(v)) << shift;
  }
  return result;
}

static bTheme ipad_theme()
{
  bTheme theme = U_theme_default;
  theme_ios::apply(theme);
  return theme;
}

/** The table of the design. */
static void case_table()
{
  const bTheme t = ipad_theme();
  const ThemeUI &ui = t.tui;
  const ThemeSpace *spaces = &t.space_properties;
  const int spaces_num = int(&t.space_spreadsheet - spaces) + 1;
  CHECK(spaces_num == 18);
  for (int i = 0; i < spaces_num; i++) {
    CHECK(rgb(spaces[i].header) == 0x1b1c1f);
    CHECK(rgb(spaces[i].back) == (&spaces[i] == &t.space_view3d ? 0x2b2d31 : 0x1b1c1f));
    CHECK(rgb(spaces[i].text) == (&spaces[i] == &t.space_statusbar ? 0xc4c7ce : 0xf2f3f5));
  }
  CHECK(rgb(t.regions.sidebars.back) == 0x1b1c1f && t.regions.sidebars.back[3] == 255);
  CHECK(rgb(ui.wcol_menu_back.inner) == 0x1b1c1f);
  for (const uiWidgetColors *wcol : {&ui.wcol_tool, &ui.wcol_regular, &ui.wcol_toolbar_item,
                                     &ui.wcol_tab, &ui.wcol_text, &ui.wcol_menu, &ui.wcol_toggle,
                                     &ui.wcol_radio})
  {
    CHECK(rgb(wcol->inner) == 0x2b2d31);
    CHECK(wcol == &ui.wcol_text || rgb(wcol->inner_sel) == 0x3563c9);
  }
  CHECK(rgb(ui.panel_back) == 0x2b2d31 && rgb(ui.panel_header) == 0x2b2d31);
  CHECK(rgb(ui.wcol_num.inner) == 0x44474f && rgb(ui.wcol_numslider.inner) == 0x44474f);
  CHECK(rgb(t.space_view3d.grid) == 0x565a63 && rgb(t.space_view3d.grid_major) == 0x565a63);
  CHECK(rgb(t.space_outliner.active) == 0x3563c9);
  CHECK(rgb(ui.wcol_menu_item.inner_sel) == 0x3563c9);
  CHECK(rgb(ui.wcol_menu_back.text) == 0xc4c7ce);
  CHECK(rgb(ui.wcol_tab.text) == 0xf2f3f5 && rgb(ui.wcol_radio.text) == 0xf2f3f5);
  CHECK(rgb(ui.wcol_tab.text_sel) == 0xffffff && rgb(ui.wcol_toolbar_item.text_sel) == 0xffffff);
  CHECK(rgb(ui.panel_outline) == 0x3d4047 && rgb(ui.editor_border) == 0x3d4047);
  CHECK(rgb(ui.wcol_menu_back.outline) == 0x5a5e68 && rgb(ui.wcol_tooltip.outline) == 0x5a5e68);
}

/** Colors with a meaning, and Blender's own theme. */
static void case_kept()
{
  const bTheme &d = U_theme_default;
  CHECK(rgb(d.tui.wcol_tool.inner) == 0x545454 && rgb(d.space_view3d.back) == 0x3d3d3d);
  CHECK(rgb(d.space_outliner.active) == 0x334d80 && rgb(d.tui.wcol_num.item) == 0x4772b3);

  const bTheme t = ipad_theme();
#define SAME(member) CHECK(memcmp(&t.member, &d.member, sizeof(d.member)) == 0)
  SAME(tui.xaxis);
  SAME(tui.yaxis);
  SAME(tui.zaxis);
  SAME(tui.icon_scene);
  SAME(tui.icon_collection);
  SAME(tui.icon_object);
  SAME(tui.icon_object_data);
  SAME(tui.icon_modifier);
  SAME(tui.icon_shading);
  SAME(tui.icon_folder);
  SAME(tui.wcol_state);
  SAME(space_view3d.select);
  SAME(space_view3d.active);
  SAME(space_view3d.vertex_select);
  SAME(space_view3d.edge_select);
  SAME(space_view3d.face_select);
  SAME(space_outliner.active_object);
  SAME(space_node.nodeclass_shader);
  SAME(space_node.nodeclass_texture);
  SAME(space_node.nodeclass_geometry);
  SAME(space_node.syntaxn);
  SAME(space_console.console_error);
  SAME(common.anim.keyframe);
  SAME(common.anim.keyframe_selected);
  SAME(common.curves);
  SAME(tarm);
  SAME(collection_color);
  SAME(strip_color);
#undef SAME
}

static void case_contrast()
{
  const bTheme t = ipad_theme();
  const ThemeUI &ui = t.tui;
  const auto readable = [](Color text, Color back) {
    return contrast(rgb(text), rgb(back)) >= 4.5;
  };
  for (const uiWidgetColors *wcol : {&ui.wcol_regular,
                                     &ui.wcol_tool,
                                     &ui.wcol_toolbar_item,
                                     &ui.wcol_text,
                                     &ui.wcol_radio,
                                     &ui.wcol_option,
                                     &ui.wcol_toggle,
                                     &ui.wcol_num,
                                     &ui.wcol_numslider,
                                     &ui.wcol_tab,
                                     &ui.wcol_menu,
                                     &ui.wcol_pulldown,
                                     &ui.wcol_menu_back,
                                     &ui.wcol_menu_item,
                                     &ui.wcol_tooltip,
                                     &ui.wcol_box,
                                     &ui.wcol_progress,
                                     &ui.wcol_pie_menu})
  {
    CHECK(readable(wcol->text, wcol->inner));
    CHECK(readable(wcol->text_sel, wcol->inner_sel));
  }
  /* Values on the filled part of a slider. */
  CHECK(readable(ui.wcol_numslider.text, ui.wcol_numslider.item));
  CHECK(readable(ui.wcol_progress.text, ui.wcol_progress.item));
  CHECK(readable(ui.wcol_list_item.text_sel, ui.wcol_list_item.inner_sel));
  CHECK(readable(ui.wcol_list_item.text, ui.wcol_box.inner));
  CHECK(readable(ui.panel_title, ui.panel_header) && readable(ui.panel_text, ui.panel_back));
  CHECK(readable(t.regions.channels.text, t.regions.channels.back));
  CHECK(readable(t.regions.scrubbing.text, t.regions.scrubbing.back));
  const ThemeSpace *spaces = &t.space_properties;
  for (int i = 0; i < 18; i++) {
    CHECK(readable(spaces[i].text, spaces[i].back) && readable(spaces[i].text, spaces[i].header));
  }
  CHECK(readable(t.space_text.line_numbers, t.space_text.grid));

  const ThemeSpace &list = t.space_outliner;
  for (Color back : {list.back, list.selected_highlight}) {
    CHECK(readable(list.text, back) && readable(list.selected_object, back) &&
          readable(list.active_object, back));
  }
  CHECK(contrast(rgb(list.active), rgb(list.selected_highlight)) > 1.5);
  CHECK(contrast(rgb(list.selected_highlight), rgb(list.back)) > 1.3);
  /* The active row has white text. Hidden items are dimmed by these factors. */
  CHECK(contrast(0xffffff, rgb(list.active)) >= 4.5);
  CHECK(contrast(mix(0xffffff, rgb(list.active), FADED_ACTIVE), rgb(list.active)) >= 4.5);
  CHECK(contrast(mix(rgb(list.text), rgb(list.back), 0.5), rgb(list.back)) >= 4.5);

  /* Controls on a surface of the same shade have an edge that can be seen. */
  for (const uiWidgetColors *wcol :
       {&ui.wcol_regular, &ui.wcol_tool, &ui.wcol_text, &ui.wcol_menu, &ui.wcol_toggle})
  {
    CHECK(contrast(rgb(wcol->outline), rgb(ui.panel_back)) >= 2.0);
  }
  for (const ThemeSpace *space : {&t.space_graph, &t.space_action, &t.space_nla, &t.space_clip}) {
    CHECK(contrast(rgb(space->grid), rgb(space->back)) >= 1.5);
  }
}

/** Buttons are 25 points high, half of that would be a pill. */
static void case_corners()
{
  const bTheme t = ipad_theme();
  const float height = 25.0f;
  CHECK(std::abs(t.tui.wcol_tab.roundness * height - 10.0f) < 0.5f);
  CHECK(std::abs(t.tui.wcol_toolbar_item.roundness * height - 10.0f) < 0.5f);
  CHECK(std::abs(t.tui.wcol_menu_back.roundness * 24.75f - 12.0f) < 0.1f);
  for (const uiWidgetColors *wcol : {&t.tui.wcol_text, &t.tui.wcol_num, &t.tui.wcol_numslider}) {
    CHECK(wcol->roundness > U_theme_default.tui.wcol_text.roundness && wcol->roundness < 0.35f);
  }
}

static bool same_colors(const bTheme &a, const bTheme &b)
{
  return memcmp(&a.tui, &b.tui, offsetof(bTheme, active_theme_area) - offsetof(bTheme, tui)) == 0;
}

static void case_once()
{
  const bTheme ipad = ipad_theme();
  UserDef *user = static_cast<UserDef *>(calloc(1, sizeof(UserDef)));

  /* Saved with Blender's colors. The theme area that was open last doesn't matter. */
  bTheme theme = U_theme_default;
  theme.active_theme_area = 5;
  theme_ios::apply_once(*user, &theme, U_theme_default);
  CHECK(same_colors(theme, ipad) && theme.active_theme_area == 5);
  CHECK(user->flag == USER_FLAG_IOS_THEME);

  /* Blender's colors chosen after that stay. */
  theme = U_theme_default;
  theme_ios::apply_once(*user, &theme, U_theme_default);
  CHECK(same_colors(theme, U_theme_default));

  /* Any change by the user, in the first and in the last color. */
  for (int i = 0; i < 2; i++) {
    user->flag = eUserPref_Flag(0);
    theme = U_theme_default;
    (i ? theme.strip_color[8].color : theme.tui.wcol_regular.outline)[0] ^= 1;
    const bTheme before = theme;
    theme_ios::apply_once(*user, &theme, U_theme_default);
    CHECK(same_colors(theme, before) && (user->flag & USER_FLAG_IOS_THEME));
  }

  /* A preset that was chosen before the update. */
  user->flag = eUserPref_Flag(0);
  theme = U_theme_default;
  theme.filepath[0] = '/';
  theme_ios::apply_once(*user, &theme, U_theme_default);
  CHECK(same_colors(theme, U_theme_default));

  /* Saved with the first version of the iPad's colors: updated, unless something was changed. */
  user->flag = USER_FLAG_IOS_THEME;
  theme = U_theme_default;
  theme_ios::apply_first_version(theme);
  CHECK(!same_colors(theme, ipad));
  bTheme changed = theme;
  changed.tui.wcol_num.inner[0] ^= 1;
  const bTheme changed_before = changed;
  theme_ios::apply_once(*user, &theme, U_theme_default);
  CHECK(same_colors(theme, ipad));
  theme_ios::apply_once(*user, &changed, U_theme_default);
  CHECK(same_colors(changed, changed_before));

  user->flag = eUserPref_Flag(0);
  theme_ios::apply_once(*user, nullptr, U_theme_default);
  CHECK(user->flag & USER_FLAG_IOS_THEME);
  free(user);
}

int main(int /*argc*/, char **argv)
{
  current = argv[1];
  if (current == "table") {
    case_table();
  }
  else if (current == "kept") {
    case_kept();
  }
  else if (current == "contrast") {
    case_contrast();
  }
  else if (current == "corners") {
    case_corners();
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
