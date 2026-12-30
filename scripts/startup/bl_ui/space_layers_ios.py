# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""
iPad "Layers" panel: the Outliner and Properties editors as one column on the
left of the 3D viewport, opened and closed with a button.

The panel is made of the real editors, so everything they do is unchanged.
"""

import sys

import bpy
from bpy.app.handlers import persistent
from bpy.types import Operator

IS_IOS = sys.platform == "ios"

# Width of the panel in points, and the most of the view it may take.
PANEL_WIDTH = 320
PANEL_FACTOR_MAX = 0.45
# Share of the panel height used by the settings, below the object list.
PROPERTIES_FACTOR = 0.65

_PANEL_TYPES = ('PROPERTIES', 'OUTLINER')


def _panel_areas(screen):
    # Properties first, so the Outliner absorbs it before closing itself.
    return sorted(
        (area for area in screen.areas if area.type in _PANEL_TYPES),
        key=lambda area: _PANEL_TYPES.index(area.type),
    )


def _view_area(screen):
    views = [area for area in screen.areas if area.type == 'VIEW_3D']
    return max(views, key=lambda area: area.width * area.height, default=None)


def panel_close(window):
    screen = window.screen
    # One area at a time: closing changes the list of areas.
    for _ in range(len(screen.areas)):
        areas = _panel_areas(screen)
        if not areas:
            break
        with bpy.context.temp_override(window=window, screen=screen, area=areas[0]):
            if 'FINISHED' not in bpy.ops.screen.area_close():
                break


def _split(window, area, direction, factor):
    """Split an area and return (old area, new area)."""
    screen = window.screen
    before = {item.as_pointer() for item in screen.areas}
    with bpy.context.temp_override(window=window, screen=screen, area=area):
        bpy.ops.screen.area_split(direction=direction, factor=factor)
    new = next((item for item in screen.areas if item.as_pointer() not in before), None)
    return area, new


def panel_open(window):
    screen = window.screen
    view = _view_area(screen)
    if view is None:
        return False

    ui_scale = bpy.context.preferences.system.ui_scale
    factor = min(PANEL_WIDTH * ui_scale / max(view.width, 1), PANEL_FACTOR_MAX)

    # A new area has no size until the next redraw, so tell the halves apart by
    # how `screen.area_split` makes them: the new one is on the left (or at the
    # bottom) for a factor up to a half, and on the right (or top) above that.
    _view, panel = _split(window, view, 'VERTICAL', factor)
    if panel is None:
        return False
    panel.ui_type = 'OUTLINER'

    lower, upper = _split(window, panel, 'HORIZONTAL', PROPERTIES_FACTOR)
    if upper is None:
        return True
    upper.ui_type = 'OUTLINER'
    lower.ui_type = 'PROPERTIES'
    return True


class SCREEN_OT_ios_layers_panel(Operator):
    """Show or hide the object list and its settings"""
    bl_idname = "screen.ios_layers_panel"
    bl_label = "Layers Panel"

    @classmethod
    def poll(cls, context):
        screen = context.screen
        return screen is not None and not screen.show_fullscreen and (
            _view_area(screen) is not None
        )

    def execute(self, context):
        window = context.window
        if _panel_areas(window.screen):
            panel_close(window)
        elif not panel_open(window):
            return {'CANCELLED'}
        return {'FINISHED'}


def _draw_topbar_button(self, context):
    if context.region.alignment == 'RIGHT':
        return
    screen = context.screen
    self.layout.operator(
        SCREEN_OT_ios_layers_panel.bl_idname,
        text="",
        icon='OUTLINER',
        depress=bool(_panel_areas(screen)),
    )


def _draw_outliner_close(self, _context):
    self.layout.operator(SCREEN_OT_ios_layers_panel.bl_idname, text="", icon='TRIA_LEFT')


def _move_panel_left():
    """Factory layouts have the panel on the right: move it to the left."""
    window_manager = bpy.context.window_manager
    for window in window_manager.windows:
        view = _view_area(window.screen)
        areas = _panel_areas(window.screen)
        if view and areas and all(area.x > view.x for area in areas):
            panel_close(window)
            # Open on a later tick, once the viewport has its new width.
            bpy.app.timers.register(_open_pending, first_interval=0.1)
    return None


def _open_pending():
    for window in bpy.context.window_manager.windows:
        if not _panel_areas(window.screen):
            panel_open(window)
    return None


@persistent
def _on_factory_startup(_filepath):
    bpy.app.timers.register(_move_panel_left, first_interval=0.1)


classes = (
    SCREEN_OT_ios_layers_panel,
)


# `bl_ui` registers `classes`, then calls this to hook up the button.
def register():
    if not IS_IOS:
        return
    bpy.types.TOPBAR_HT_upper_bar.prepend(_draw_topbar_button)
    bpy.types.OUTLINER_HT_header.append(_draw_outliner_close)
    bpy.app.handlers.load_factory_startup_post.append(_on_factory_startup)


def unregister():
    if not IS_IOS:
        return
    bpy.app.handlers.load_factory_startup_post.remove(_on_factory_startup)
    bpy.types.OUTLINER_HT_header.remove(_draw_outliner_close)
    bpy.types.TOPBAR_HT_upper_bar.remove(_draw_topbar_button)
