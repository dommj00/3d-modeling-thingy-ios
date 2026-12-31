/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Text sizes on the iPad. Blender has one size for the text of all buttons, here it depends on what
 * the text is for. Every size is relative to that one size, so changing it in the preferences, or
 * changing the resolution scale, still changes everything together.
 *
 * Only plain numbers, so the rules can be tested without a window or a font.
 */

#pragma once

#include <algorithm>

#include "DNA_userdef_types.h"

namespace blender::ui::text_ios {

/** Points on the iPad's screen for one point of a text style, at the default resolution scale. */
constexpr float SCREEN_POINTS = 1.2375f;

/** What a text is for. The numbers are points on the screen at the default resolution scale. */
enum class Role {
  /** Buttons, rows of lists, titles of panels inside an editor. */
  Normal,
  /** The name of a whole panel, such as "Layers". */
  PanelTitle,
  /** The name of the open tab above its settings. */
  SectionTitle,
  MenuRow,
  /** The title of a menu and headings inside of it. */
  MenuTitle,
  /** The name of a setting beside its field. */
  SettingName,
  /** Text and numbers in a field, also the hint in an empty one. */
  Value,
  Tool,
  Tab,
  StatusBar,
};

constexpr float NORMAL_POINTS = 14.0f;

constexpr float role_points(const Role role)
{
  switch (role) {
    case Role::PanelTitle:
    case Role::MenuRow:
      return 16.0f;
    case Role::SectionTitle:
      return 15.0f;
    case Role::MenuTitle:
    case Role::SettingName:
    case Role::Value:
    case Role::StatusBar:
      return 13.0f;
    case Role::Tool:
      return 12.0f;
    case Role::Tab:
      return 11.0f;
    case Role::Normal:
      break;
  }
  return NORMAL_POINTS;
}

/** Size relative to the normal text style. */
constexpr float role_scale(const Role role)
{
  return role_points(role) / NORMAL_POINTS;
}

constexpr bool role_is_bold(const Role role)
{
  return role == Role::PanelTitle || role == Role::SectionTitle;
}

/** Shown in the lighter gray of menu titles. */
constexpr bool role_is_secondary(const Role role)
{
  return role == Role::SettingName || role == Role::MenuTitle;
}

/** The size before there were roles, relative to #Role::Normal. Only tools had their own. */
constexpr float former_scale(const Role role)
{
  return (role == Role::Tool ? 0.85f : 1.0f) * 11.0f * SCREEN_POINTS / NORMAL_POINTS;
}

/**
 * What to multiply the size of a role by, so that text which could be read in full before isn't cut off now: when
 * it doesn't fit it gets smaller, but not smaller than it was before there were roles.
 *
 * \param width: The width of the text at the size of the role.
 */
inline float fit_factor(const Role role, const float width, const float available)
{
  const float smallest = std::min(former_scale(role) / role_scale(role), 1.0f);
  if (width <= available || !(width > 0.0f)) {
    return 1.0f;
  }
  /* A bit less than what fits exactly, since the width of letters is rounded. */
  return std::max(std::max(available, 0.0f) / width * 0.995f, smallest);
}

/* -------------------------------------------------------------------- */
/** \name Text Style
 * \{ */

inline bool style_is_blender_default(const uiStyle &style)
{
  return style.paneltitle.points == 11.0f && style.grouplabel.points == 11.0f &&
         style.widget.points == 11.0f && style.tooltip.points == 11.0f;
}

inline void style_apply(uiStyle &style)
{
  style.widget.points = NORMAL_POINTS / SCREEN_POINTS;
  style.paneltitle.points = NORMAL_POINTS / SCREEN_POINTS;
  style.grouplabel.points = role_points(Role::MenuTitle) / SCREEN_POINTS;
  style.tooltip.points = 13.0f / SCREEN_POINTS;
}

/**
 * Give preferences that were saved with Blender's text sizes the iPad's, once. The marker is saved
 * with the preferences, so choosing Blender's sizes later stays.
 */
inline void style_apply_once(UserDef &userdef, uiStyle &style)
{
  if (userdef.flag & USER_FLAG_IOS_TEXT) {
    return;
  }
  userdef.flag |= USER_FLAG_IOS_TEXT;
  if (style_is_blender_default(style)) {
    style_apply(style);
  }
}

/** \} */

}  // namespace blender::ui::text_ios
