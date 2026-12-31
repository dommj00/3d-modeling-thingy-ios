/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * The default colors on the iPad. They are changes on top of Blender's own default theme, which
 * stays as it is for the "Blender Dark" and "Blender Light" presets and on other platforms.
 *
 * Nothing here depends on the platform, so it can be tested. The callers are iPad only.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "BLI_build_config.hh"

#include "DNA_theme_types.h"
#include "DNA_userdef_types.h"

namespace blender::bke::theme_ios {

/** Top bar, toolbar, headers, panel background, menus. */
constexpr uint32_t BACKGROUND = 0x1b1c1f;
/** Buttons, tiles, sub-panels, search and text fields, 3D view. */
constexpr uint32_t SURFACE = 0x2b2d31;
/** Number fields, pressed or raised controls. */
constexpr uint32_t RAISED = 0x44474f;
constexpr uint32_t GRID = 0x565a63;
/** Selected and active. */
constexpr uint32_t ACTIVE = 0x3563c9;
constexpr uint32_t TEXT = 0xf2f3f5;
constexpr uint32_t TEXT_ACTIVE = 0xffffff;
constexpr uint32_t TEXT_SECONDARY = 0xc4c7ce;
constexpr uint32_t OUTLINE = 0x3d4047;
/** Around pop-ups, and around buttons that can be on a #SURFACE background. */
constexpr uint32_t OUTLINE_STRONG = 0x5a5e68;

/** Selected rows of a list that aren't the active one. */
constexpr uint32_t SELECTED_ROW = 0x24365e;
/** Orange name of a selected object, lighter so it can be read on #SELECTED_ROW. */
constexpr uint32_t SELECTED_OBJECT = 0xf58a35;
/** Lights, cameras and empties. Blender's black is too dark for the darker 3D view. */
constexpr uint32_t OBJECT_LINES = 0x8b909b;

/** Fraction of the height of a button at the usual size, which is about 25 points. */
constexpr float ROUNDNESS_TILE = 0.4f;
constexpr float ROUNDNESS_FIELD = 0.28f;
/** About 12 points. */
constexpr float ROUNDNESS_MENU = 0.485f;

/** Set red, green and blue, alpha is kept. */
inline void set_rgb(unsigned char color[4], const uint32_t rgb)
{
  color[0] = (rgb >> 16) & 0xff;
  color[1] = (rgb >> 8) & 0xff;
  color[2] = rgb & 0xff;
}

inline void set_opaque(unsigned char color[4], const uint32_t rgb)
{
  set_rgb(color, rgb);
  color[3] = 0xff;
}

inline void set_widget(uiWidgetColors &wcol,
                       const uint32_t inner,
                       const uint32_t inner_sel,
                       const uint32_t outline,
                       const float roundness)
{
  set_rgb(wcol.inner, inner);
  set_rgb(wcol.inner_sel, inner_sel);
  set_rgb(wcol.outline, outline);
  set_rgb(wcol.outline_sel, outline);
  set_rgb(wcol.text, TEXT);
  set_rgb(wcol.text_sel, TEXT_ACTIVE);
  wcol.roundness = roundness;
}

inline void apply_widgets(ThemeUI &tui)
{
  set_widget(tui.wcol_regular, SURFACE, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);
  set_widget(tui.wcol_tool, SURFACE, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);
  set_widget(tui.wcol_radio, SURFACE, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);
  set_widget(tui.wcol_toggle, SURFACE, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);
  set_widget(tui.wcol_menu, SURFACE, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);
  tui.wcol_menu.inner_sel[3] = 0xff;
  set_widget(tui.wcol_text, SURFACE, BACKGROUND, OUTLINE_STRONG, ROUNDNESS_FIELD);
  set_widget(tui.wcol_option, RAISED, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);

  /* These are always on #BACKGROUND. */
  set_widget(tui.wcol_toolbar_item, SURFACE, ACTIVE, OUTLINE, ROUNDNESS_TILE);
  set_widget(tui.wcol_tab, SURFACE, ACTIVE, OUTLINE, ROUNDNESS_TILE);
  set_rgb(tui.wcol_tab.item, BACKGROUND);

  set_widget(tui.wcol_num, RAISED, BACKGROUND, OUTLINE, ROUNDNESS_FIELD);
  set_rgb(tui.wcol_num.item, ACTIVE);
  set_widget(tui.wcol_numslider, RAISED, BACKGROUND, OUTLINE, ROUNDNESS_FIELD);
  set_rgb(tui.wcol_numslider.item, ACTIVE);
  set_widget(tui.wcol_progress, RAISED, ACTIVE, OUTLINE, ROUNDNESS_FIELD);
  set_rgb(tui.wcol_progress.item, ACTIVE);

  /* The background and border of the first two are transparent. */
  set_widget(tui.wcol_pulldown, BACKGROUND, RAISED, OUTLINE, ROUNDNESS_FIELD);
  tui.wcol_pulldown.inner_sel[3] = 0xff;
  set_widget(tui.wcol_menu_item, BACKGROUND, ACTIVE, OUTLINE, ROUNDNESS_FIELD);
  set_widget(tui.wcol_menu_back, BACKGROUND, ACTIVE, OUTLINE_STRONG, ROUNDNESS_MENU);
  set_rgb(tui.wcol_menu_back.text, TEXT_SECONDARY);
  set_widget(tui.wcol_tooltip, BACKGROUND, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);
  set_widget(tui.wcol_pie_menu, BACKGROUND, ACTIVE, OUTLINE_STRONG, ROUNDNESS_FIELD);
  set_rgb(tui.wcol_pie_menu.item, RAISED);

  set_widget(tui.wcol_box, BACKGROUND, RAISED, OUTLINE, ROUNDNESS_FIELD);
  set_rgb(tui.wcol_box.item, BACKGROUND);
  set_rgb(tui.wcol_list_item.inner_sel, ACTIVE);
  set_rgb(tui.wcol_list_item.outline_sel, OUTLINE);
  set_rgb(tui.wcol_list_item.text, TEXT);
  tui.wcol_list_item.roundness = ROUNDNESS_FIELD;

  /* The curve and scroll-bar have a shape of their own, only their gray changes. */
  set_rgb(tui.wcol_curve.inner, RAISED);
  set_rgb(tui.wcol_curve.outline, OUTLINE_STRONG);
  set_rgb(tui.wcol_scroll.item, OUTLINE_STRONG);
  set_rgb(tui.wcol_scroll.outline, OUTLINE);
  set_rgb(tui.wcol_scroll.outline_sel, OUTLINE);
  set_rgb(tui.wcol_scroll.text, TEXT);
}

inline void apply_panels(ThemeUI &tui, ThemeRegions &regions)
{
  set_rgb(tui.editor_border, OUTLINE);
  set_rgb(tui.panel_header, SURFACE);
  set_rgb(tui.panel_back, SURFACE);
  set_opaque(tui.panel_outline, OUTLINE);
  set_rgb(tui.panel_title, TEXT);
  set_rgb(tui.panel_text, TEXT);
  set_rgb(tui.panel_active, ACTIVE);

  set_rgb(regions.asset_shelf.back, BACKGROUND);
  set_rgb(regions.asset_shelf.header_back, BACKGROUND);
  set_rgb(regions.channels.back, BACKGROUND);
  set_rgb(regions.channels.text, TEXT);
  set_rgb(regions.scrubbing.back, BACKGROUND);
  set_rgb(regions.scrubbing.text, TEXT_SECONDARY);
  /* The toolbar and side-panels are see-through in Blender's default. */
  set_opaque(regions.sidebars.back, BACKGROUND);
  set_opaque(regions.sidebars.tab_back, BACKGROUND);
}

inline void apply_editors(bTheme &btheme)
{
  ThemeSpace *spaces[] = {
      &btheme.space_properties,
      &btheme.space_view3d,
      &btheme.space_file,
      &btheme.space_graph,
      &btheme.space_info,
      &btheme.space_action,
      &btheme.space_nla,
      &btheme.space_sequencer,
      &btheme.space_image,
      &btheme.space_text,
      &btheme.space_outliner,
      &btheme.space_node,
      &btheme.space_preferences,
      &btheme.space_console,
      &btheme.space_clip,
      &btheme.space_topbar,
      &btheme.space_statusbar,
      &btheme.space_spreadsheet,
  };
  for (ThemeSpace *space : spaces) {
    set_rgb(space->back, BACKGROUND);
    set_rgb(space->header, BACKGROUND);
    set_rgb(space->text, TEXT);
  }
  set_rgb(btheme.space_statusbar.text, TEXT_SECONDARY);

  ThemeSpace &view3d = btheme.space_view3d;
  set_rgb(view3d.back, SURFACE);
  set_rgb(view3d.back_grad, BACKGROUND);
  set_rgb(view3d.grid, GRID);
  set_rgb(view3d.grid_major, GRID);
  set_rgb(view3d.clipping_border_3d, RAISED);
  for (unsigned char *color : {view3d.lamp, view3d.speaker, view3d.empty, view3d.camera}) {
    set_rgb(color, OBJECT_LINES);
  }

  /* Blender's lines are darker than its backgrounds, here they would disappear. */
  ThemeSpace *spaces_with_grid[] = {
      &btheme.space_graph,
      &btheme.space_action,
      &btheme.space_nla,
      &btheme.space_sequencer,
      &btheme.space_image,
      &btheme.space_node,
      &btheme.space_clip,
  };
  for (ThemeSpace *space : spaces_with_grid) {
    set_rgb(space->grid, OUTLINE);
  }

  /* Behind the line numbers. */
  set_rgb(btheme.space_text.grid, SURFACE);
  set_rgb(btheme.space_text.line_numbers, TEXT_SECONDARY);
  /* The body of a node. */
  set_rgb(btheme.space_node.syntaxl, SURFACE);

  for (ThemeSpace *space : {&btheme.space_outliner, &btheme.space_spreadsheet}) {
    set_rgb(space->active, ACTIVE);
    set_rgb(space->selected_highlight, SELECTED_ROW);
    set_rgb(space->selected_object, SELECTED_OBJECT);
  }
  set_rgb(btheme.space_info.info_selected, ACTIVE);
  set_rgb(btheme.space_properties.match, ACTIVE);
  set_rgb(btheme.space_preferences.match, ACTIVE);
  set_rgb(btheme.common.anim.playhead, ACTIVE);
}

/** Turn Blender's default theme into the iPad's. */
inline void apply(bTheme &btheme)
{
  apply_widgets(btheme.tui);
  apply_panels(btheme.tui, btheme.regions);
  apply_editors(btheme);
}

/** The first version of these colors. It can't be chosen, so a theme like that is an old default. */
inline void apply_first_version(bTheme &btheme)
{
  apply(btheme);
  set_rgb(btheme.tui.wcol_tab.text, TEXT_SECONDARY);
  btheme.tui.wcol_menu_back.roundness = ROUNDNESS_TILE;
}

/** Every color is the default, and no preset was chosen. */
inline bool is_default(const bTheme &btheme, const bTheme &default_theme)
{
  constexpr size_t start = offsetof(bTheme, tui);
  constexpr size_t end = offsetof(bTheme, active_theme_area);
  return btheme.filepath[0] == '\0' &&
         std::memcmp(reinterpret_cast<const char *>(&btheme) + start,
                     reinterpret_cast<const char *>(&default_theme) + start,
                     end - start) == 0;
}

/**
 * Give preferences that were saved with Blender's default colors the iPad's, once. The marker is
 * saved with the preferences, so choosing "Blender Dark" later stays.
 *
 * \param btheme: The theme in use, may be null.
 */
inline void apply_once(UserDef &userdef, bTheme *btheme, const bTheme &blender_default)
{
  if (userdef.flag & USER_FLAG_IOS_THEME) {
    if (btheme) {
      bTheme first_version = blender_default;
      apply_first_version(first_version);
      if (is_default(*btheme, first_version)) {
        apply(*btheme);
      }
    }
    return;
  }
  userdef.flag |= USER_FLAG_IOS_THEME;
  if (btheme && is_default(*btheme, blender_default)) {
    apply(*btheme);
  }
}

}  // namespace blender::bke::theme_ios
