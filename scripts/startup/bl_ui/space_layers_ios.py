# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""
iPad "Layers" panel: the Outliner and Properties editors as one column on the
left of the 3D viewport, opened and closed with a button.

The panel is made of the real editors, so everything they do is unchanged. The
operator and the rules for its place and width are in
`source/blender/editors/screen/screen_layers_panel_ios.cc`. This file draws the
buttons.
"""

import sys

import bpy

IS_IOS = sys.platform == "ios"

_OPERATOR = "screen.ios_layers_panel"


def _panel_visible(screen):
    # Written by the operator's side every time the layout changes.
    state = screen.get("ios_layers_panel")
    return state is not None and bool(state.get("visible", 0))


def _draw_topbar_button(self, context):
    if context.region.alignment == 'RIGHT':
        return
    if context.screen.show_fullscreen:
        # An editor is maximized: the panel isn't there, this is the way back.
        self.layout.operator("screen.back_to_previous", icon='SCREEN_BACK', text="")
        return
    self.layout.operator(
        _OPERATOR,
        text="",
        icon='OUTLINER',
        depress=_panel_visible(context.screen),
    )


def _draw_outliner_close(self, context):
    # Other Outliners, such as the one on the right in Scripting, are not the panel.
    screen = context.screen
    if _panel_visible(screen) and context.area.x == min(area.x for area in screen.areas):
        self.layout.operator(_OPERATOR, text="", icon='TRIA_LEFT')


classes = ()


# `bl_ui` registers `classes`, then calls this to hook up the buttons.
def register():
    if not IS_IOS:
        return
    bpy.types.TOPBAR_HT_upper_bar.prepend(_draw_topbar_button)
    bpy.types.OUTLINER_HT_header.append(_draw_outliner_close)


def unregister():
    if not IS_IOS:
        return
    bpy.types.OUTLINER_HT_header.remove(_draw_outliner_close)
    bpy.types.TOPBAR_HT_upper_bar.remove(_draw_topbar_button)
