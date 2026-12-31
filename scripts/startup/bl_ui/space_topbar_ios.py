# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""
iPad: one bar of icons, with everything of `TOPBAR_HT_upper_bar` and
`VIEW3D_HT_header`.

Everything that is a menu opens from the bar. The switches of the 3D viewport are
at the top of the pop-over with their options. Buttons that belong to a mode, such
as the choice between vertices, edges and faces, are at the start of the
viewport's second row, so they stay one tap away.

The bar works on one viewport, `context.ios_target_area`. Menus that get it with
`context_pointer_set` are drawn for that viewport, and what is chosen in them is
done there. That, the place of the icons and how they look is in
`source/blender/editors/screen/screen_icon_bar_ios.cc` and
`source/blender/editors/interface/interface_target_ios.cc`.

In a window without a bar, the viewport has the header of other platforms.
"""

import sys
from types import SimpleNamespace

import bpy
from bpy.props import BoolProperty
from bpy.types import Menu, Operator, Panel

IS_IOS = sys.platform == "ios"

# The same order as in `UI_icons_ios.hh`, icons have a number from `context.ios_icon_first`.
_ICONS = (
    'BLENDER', 'FILE', 'EDIT', 'UNDO', 'REDO', 'MODE', 'VIEW', 'SELECT', 'ADD', 'OBJECT', 'ORIENTATION',
    'SNAPPING', 'PROPORTIONAL', 'OVERLAYS', 'RENDER', 'WINDOW', 'WORKSPACE', 'OVERLAYS_OFF', 'SNAPPING_ON',
    'PROPORTIONAL_ON', 'SHADING_WIREFRAME', 'SHADING_WIREFRAME_XRAY', 'SHADING_SOLID', 'SHADING_SOLID_XRAY',
    'SHADING_MATERIAL', 'SHADING_MATERIAL_XRAY', 'SHADING_RENDERED', 'SHADING_RENDERED_XRAY',
)


def _icon(context, name):
    return context.ios_icon_first + _ICONS.index(name)


def _is_viewport_with_bar(context):
    """True for a viewport without its own header, see `ED_view3d_header_poll_ios`."""
    area = context.area
    return area is not None and area.type == 'VIEW_3D' and any(
        region.type == 'HEADER' and region.height <= 1 for region in area.regions)


# -----------------------------------------------------------------------------
# What a Mode Has

def _object_mode(context):
    ob = context.active_object
    return 'OBJECT' if ob is None else ob.mode


def _has_pose_mode(context):
    object_mode = _object_mode(context)
    return object_mode == 'POSE' or (object_mode == 'WEIGHT_PAINT' and context.pose_object is not None)


def _has_orientation(context):
    return _object_mode(context) in {'OBJECT', 'EDIT', 'POSE'}


def _snapping_panel(context):
    object_mode = _object_mode(context)
    if object_mode in {'OBJECT', 'EDIT', 'POSE', 'PARTICLE_EDIT'}:
        return "VIEW3D_PT_snapping"
    if object_mode in {'SCULPT', 'WEIGHT_PAINT'}:
        return "VIEW3D_PT_sculpt_snapping"
    if object_mode == 'SCULPT_CURVES':
        from .properties_paint_common import UnifiedPaintPanel
        paint = UnifiedPaintPanel.paint_settings_from_mode(context, 'SCULPT_CURVES')
        brush = paint.brush if paint else None
        if brush and hasattr(brush, "stroke_method") and brush.stroke_method == 'CURVE':
            return "VIEW3D_PT_snapping"
    return None


def _proportional_property(context):
    object_mode = _object_mode(context)
    if object_mode == 'OBJECT':
        return "use_proportional_edit_objects"
    if object_mode in {'EDIT', 'PARTICLE_EDIT'} and context.mode != 'EDIT_ARMATURE':
        return "use_proportional_edit"
    return None


def _is_xray(context, view):
    # As in `_toggle_xray_operator`.
    if _has_pose_mode(context):
        return view.overlay.show_xray_bone
    if view.shading.type == 'WIREFRAME':
        return view.shading.show_xray_wireframe
    return view.shading.show_xray


def _split_draw_functions(cls):
    """The draw function of Blender itself, and those that add-ons added."""
    funcs = getattr(cls.draw, "_draw_funcs", None) or [cls.draw]
    own = [func for func in funcs if getattr(func, "__qualname__", "") == cls.__name__ + ".draw"] or funcs[:1]
    return own[0], [func for func in funcs if func not in own]


class _MenuNames:
    """Stands in for a layout, to know which menus are in `VIEW3D_MT_editor_menus`."""

    def __init__(self):
        self.menus = []
        self.has_assets = False

    def menu(self, name, **kwargs):
        self.menus.append((name, kwargs))

    def template_node_operator_asset_root_items(self):
        self.has_assets = True


def _viewport_menus(context):
    """The menus for this mode, divided over the icons of the bar."""
    draw, added = _split_draw_functions(bpy.types.VIEW3D_MT_editor_menus)
    names = _MenuNames()
    draw(SimpleNamespace(layout=names), context)
    result = SimpleNamespace(select=[], add=[], object=[], has_assets=names.has_assets, added=added)
    for name, kwargs in names.menus:
        if name == "VIEW3D_MT_view":
            continue
        if name.startswith("VIEW3D_MT_select_"):
            result.select.append(name)
        elif name.endswith("_add"):
            result.add.append(name)
        else:
            result.object.append((name, kwargs))
    return result


# -----------------------------------------------------------------------------
# The Bar

def draw_bar(self, context):
    """In place of what `TOPBAR_HT_upper_bar` has on other platforms."""
    layout = self.layout

    if context.region.alignment == 'RIGHT':
        # Only there while the status bar is hidden.
        if not context.screen.show_statusbar:
            layout.template_reports_banner()
            layout.template_running_jobs()
        return

    def menu(layout, name, icon):
        layout.menu(name, text="", icon_value=_icon(context, icon))

    menu(layout, "TOPBAR_MT_blender", 'BLENDER')
    menu(layout, "TOPBAR_MT_file", 'FILE')
    menu(layout, "TOPBAR_MT_edit", 'EDIT')
    layout.operator("ed.undo", text="", icon_value=_icon(context, 'UNDO'))
    layout.operator("ed.redo", text="", icon_value=_icon(context, 'REDO'))

    layout.separator(type='LINE')
    _draw_viewport_icons(layout, context, menu)
    layout.separator(type='LINE')

    menu(layout, "TOPBAR_MT_render", 'RENDER')
    menu(layout, "TOPBAR_MT_ios_window", 'WINDOW')
    menu(layout, "TOPBAR_MT_ios_workspace_scene", 'WORKSPACE')


def _draw_viewport_icons(layout, context, menu):
    area = getattr(context, "ios_target_area", None)
    view = area.spaces.active if area is not None else None

    def item(enabled=True):
        # Icons that a mode doesn't have are dimmed, so the others stay in place.
        row = layout.row()
        row.enabled = view is not None and bool(enabled)
        if view is not None:
            row.context_pointer_set("ios_target_area", area)
        return row

    def popover(panel, icon, enabled=True):
        item(enabled).popover(panel=panel, text="", icon_value=_icon(context, icon))

    menus = _viewport_menus(context)
    tool_settings = context.tool_settings

    menu(item(), "VIEW3D_MT_ios_mode", 'MODE')
    menu(item(), "VIEW3D_MT_view", 'VIEW')
    menu(item(menus.select), menus.select[0] if menus.select else "VIEW3D_MT_view", 'SELECT')
    menu(item(menus.add), menus.add[0] if menus.add else "VIEW3D_MT_view", 'ADD')
    menu(item(menus.object or menus.has_assets or menus.added), "VIEW3D_MT_ios_object", 'OBJECT')

    layout.separator(type='LINE')

    popover("VIEW3D_PT_transform_orientations", 'ORIENTATION', _has_orientation(context))

    snapping_panel = _snapping_panel(context)
    is_snapping = snapping_panel == "VIEW3D_PT_snapping" and tool_settings.use_snap
    popover(snapping_panel or "VIEW3D_PT_snapping", 'SNAPPING_ON' if is_snapping else 'SNAPPING', snapping_panel)

    proportional = _proportional_property(context)
    is_proportional = proportional and getattr(tool_settings, proportional)
    popover("VIEW3D_PT_proportional_edit", 'PROPORTIONAL_ON' if is_proportional else 'PROPORTIONAL', proportional)

    popover("VIEW3D_PT_overlay", 'OVERLAYS' if view is None or view.overlay.show_overlays else 'OVERLAYS_OFF')

    shading = 'SHADING_SOLID'
    if view is not None:
        shading = 'SHADING_' + view.shading.type
        if _is_xray(context, view):
            shading += '_XRAY'
    popover("VIEW3D_PT_shading", shading)


# -----------------------------------------------------------------------------
# Menus of the Bar

class VIEW3D_MT_ios_mode(Menu):
    bl_label = "Mode"

    def draw(self, _context):
        self.layout.operator_enum("object.mode_set", "mode")


class VIEW3D_MT_ios_object(Menu):
    bl_label = "Object"

    def draw(self, context):
        layout = self.layout
        menus = _viewport_menus(context)
        if len(menus.object) == 1:
            layout.menu_contents(menus.object[0][0])
            layout.separator()
        else:
            for name, kwargs in menus.object:
                layout.menu(name, **kwargs)
        if menus.has_assets:
            layout.template_node_operator_asset_root_items()
        for func in menus.added:
            func(self, context)


USER_GUIDE_URL = "https://shlok-bhakta.github.io/3d-modeling-thingy-ios/"


def _check(value):
    return 'CHECKBOX_HLT' if value else 'CHECKBOX_DEHLT'


def _ios_setting(name):
    """An app setting; off where the iPad app's module isn't there, such as in tests on a computer."""
    try:
        import _ios_touch_mode
    except ImportError:
        return False
    return getattr(_ios_touch_mode, name)()


def draw_statusbar_toggle(layout):
    """"Show Status Bar" is an app setting on iPad, so that files aren't changed."""
    layout.operator(
        "wm.ios_status_bar_toggle",
        text="Show Status Bar",
        icon=_check(_ios_setting("status_bar_shown")),
    )


def _draw_finger_settings(layout):
    """What the round button with the wrench did that has no other place."""
    touch = _ios_setting("enabled")
    layout.label(text="Finger Control")
    for text, is_touch in (("Touch", True), ("Cursor", False)):
        layout.operator(
            "wm.ios_finger_control",
            text=text,
            icon='RADIOBUT_ON' if touch == is_touch else 'RADIOBUT_OFF',
        ).touch = is_touch
    layout.operator(
        "wm.ios_on_screen_keys_toggle",
        text="On-Screen Keys",
        icon=_check(_ios_setting("keys_shown")),
    )
    layout.operator("wm.url_open", text="User Guide", icon='URL').url = USER_GUIDE_URL


class WM_OT_ios_finger_control(Operator):
    bl_idname = "wm.ios_finger_control"
    bl_label = "Finger Control"
    bl_description = "Whether a finger acts where it lands, or moves the cursor"
    bl_options = {'INTERNAL'}

    touch: BoolProperty(name="Touch")

    def execute(self, _context):
        import _ios_touch_mode
        _ios_touch_mode.set_enabled(self.touch)
        return {'FINISHED'}


class WM_OT_ios_on_screen_keys_toggle(Operator):
    bl_idname = "wm.ios_on_screen_keys_toggle"
    bl_label = "On-Screen Keys"
    bl_description = "Show the round button with Shift, Ctrl, Alt, Cmd, Esc and Return"
    bl_options = {'INTERNAL'}

    def execute(self, _context):
        import _ios_touch_mode
        _ios_touch_mode.set_keys_shown(not _ios_touch_mode.keys_shown())
        return {'FINISHED'}


class WM_OT_ios_status_bar_toggle(Operator):
    bl_idname = "wm.ios_status_bar_toggle"
    bl_label = "Show Status Bar"
    bl_description = "Show the bar at the bottom of the screen"
    bl_options = {'INTERNAL'}

    def execute(self, _context):
        import _ios_touch_mode
        _ios_touch_mode.set_status_bar_shown(not _ios_touch_mode.status_bar_shown())
        return {'FINISHED'}


class TOPBAR_MT_ios_window(Menu):
    bl_label = "Window and Help"

    def draw(self, _context):
        layout = self.layout
        layout.menu_contents("TOPBAR_MT_window")
        layout.separator()
        _draw_finger_settings(layout)
        layout.separator()
        layout.menu("TOPBAR_MT_help")


class TOPBAR_MT_ios_workspace_scene(Menu):
    bl_label = "Workspace and Scene"

    def draw(self, context):
        layout = self.layout
        # The switch at its end is drawn by `dropdown_switch_draw_ios`.
        layout.operator("screen.ios_character_mode")
        layout.separator()
        # A maximized editor has to go back first, as on other platforms.
        if not context.screen.show_fullscreen:
            layout.menu_contents("TOPBAR_MT_ios_workspaces")
            layout.separator()
            layout.operator("workspace.add", text="Add Workspace", icon='ADD')
            layout.menu("TOPBAR_MT_workspace_menu", text="Edit Workspace")
            layout.separator()
        layout.popover(panel="TOPBAR_PT_ios_scene")


class TOPBAR_PT_ios_scene(Panel):
    bl_space_type = 'TOPBAR'
    bl_region_type = 'HEADER'
    bl_label = "Scene and View Layer"
    bl_ui_units_x = 14

    def draw(self, context):
        layout = self.layout
        window = context.window
        scene = window.scene

        if not context.screen.show_fullscreen:
            layout.label(text="Workspace Name")
            layout.prop(window.workspace, "name", text="")

        layout.label(text="Scene")
        layout.template_ID(window, "scene", new="scene.new", unlink="scene.delete")

        layout.label(text="View Layer")
        layout.template_search(
            window, "view_layer",
            scene, "view_layers",
            new="scene.view_layer_add",
            unlink="scene.view_layer_remove",
        )


# -----------------------------------------------------------------------------
# Added to Blender's Own Menus and Pop-overs

def _draw_change_editor(self, context):
    if _is_viewport_with_bar(context):
        self.layout.separator()
        self.layout.prop_menu_enum(context.area, "ui_type", text="Change Editor")


def _draw_project(self, _context):
    if bpy.data.project:
        self.layout.separator()
        self.layout.menu("TOPBAR_MT_project", text="Project Settings")


def _draw_added_topbar_menus(self, context):
    _own, added = _split_draw_functions(bpy.types.TOPBAR_MT_editor_menus)
    if added:
        self.layout.separator()
    for func in added:
        func(self, context)


def _draw_pivot(self, context):
    if _is_viewport_with_bar(context):
        layout = self.layout
        layout.separator()
        layout.label(text="Pivot Point")
        layout.column().prop(context.tool_settings, "transform_pivot_point", expand=True)


def _draw_snapping_switch(self, context):
    if _is_viewport_with_bar(context):
        self.layout.prop(context.tool_settings, "use_snap", text="Snapping")


def _draw_proportional_switch(self, context):
    if _is_viewport_with_bar(context):
        name = _proportional_property(context)
        if name:
            self.layout.prop(context.tool_settings, name, text="Proportional Editing")


_MODE_OVERLAYS = {
    'EDIT_MESH': ("VIEW3D_PT_overlay_edit_mesh", 'EDITMODE_HLT'),
    'EDIT_CURVE': ("VIEW3D_PT_overlay_edit_curve", 'EDITMODE_HLT'),
    'EDIT_CURVES': ("VIEW3D_PT_overlay_edit_curves", 'EDITMODE_HLT'),
    'SCULPT': ("VIEW3D_PT_overlay_sculpt", 'SCULPTMODE_HLT'),
    'SCULPT_CURVES': ("VIEW3D_PT_overlay_sculpt_curves", 'SCULPTMODE_HLT'),
    'PAINT_WEIGHT': ("VIEW3D_PT_overlay_weight_paint", 'WPAINT_HLT'),
    'PAINT_TEXTURE': ("VIEW3D_PT_overlay_texture_paint", 'TPAINT_HLT'),
    'PAINT_VERTEX': ("VIEW3D_PT_overlay_vertex_paint", 'VPAINT_HLT'),
}


def _draw_overlay_switches(self, context):
    if not _is_viewport_with_bar(context):
        return
    from .space_view3d import VIEW3D_PT_overlay_bones

    layout = self.layout
    view = context.space_data
    ob = context.active_object

    layout.prop(view.overlay, "show_overlays", text="Overlays")

    panel, icon = _MODE_OVERLAYS.get(context.mode, (None, None))
    if panel is None and ob is not None and ob.type == 'GREASEPENCIL':
        panel, icon = "VIEW3D_PT_overlay_grease_pencil_options", 'OUTLINER_DATA_GREASEPENCIL'
    col = layout.column()
    col.active = view.overlay.show_overlays
    if panel is not None:
        col.popover(panel=panel, icon=icon)
    if _has_pose_mode(context) or (
            _object_mode(context) in {'EDIT_ARMATURE', 'OBJECT'} and
            VIEW3D_PT_overlay_bones.is_using_wireframe(context)
    ):
        col.popover(panel="VIEW3D_PT_overlay_bones", icon='POSE_HLT')

    layout.separator()
    layout.prop(view, "show_gizmo", text="Gizmos")
    row = layout.row()
    row.active = view.show_gizmo
    row.popover(panel="VIEW3D_PT_gizmo_display", text="Gizmo Options", icon='GIZMO')
    layout.popover(panel="VIEW3D_PT_object_type_visibility", icon_value=view.icon_from_show_object_viewport)
    layout.separator()


def _draw_shading_switches(self, context):
    if not _is_viewport_with_bar(context):
        return
    from .space_view3d import _toggle_xray_operator

    layout = self.layout
    view = context.space_data
    shading = view.shading

    layout.row(align=True).prop(shading, "type", text="", expand=True)

    row = layout.row()
    row.active = _object_mode(context) == 'EDIT' or shading.type in {'WIREFRAME', 'SOLID'}
    _toggle_xray_operator(row, context, text="X-Ray")

    if shading.type == 'RENDERED':
        rv3d = view.region_3d
        if rv3d.support_pause_render:
            layout.prop(
                rv3d, "pause_render",
                icon='PLAY' if rv3d.pause_render else 'PAUSE',
                text="Pause Render",
            )


# -----------------------------------------------------------------------------
# Second Row of the Viewport

def draw_second_row(self, context):
    """
    The buttons of `VIEW3D_HT_header` that aren't in the bar.

    :return: True if the tool settings that come after it are hidden.
    :rtype: bool
    """
    if not _is_viewport_with_bar(context):
        return False
    layout = self.layout
    _draw_mode_buttons(layout, context)
    for func in _split_draw_functions(bpy.types.VIEW3D_HT_header)[1]:
        func(self, context)
    if not context.space_data.show_region_tool_header:
        return True
    layout.separator()
    return False


def _draw_mode_buttons(layout, context):
    # The same buttons, in the same order as in `VIEW3D_HT_header.draw`.
    from .space_view3d import VIEW3D_HT_header, VIEW3D_PT_shading, draw_topbar_grease_pencil_layer_panel
    from .properties_paint_common import UnifiedPaintPanel

    ob = context.active_object
    object_mode = _object_mode(context)
    tool_settings = context.tool_settings

    layout.template_header_3D_mode()
    if ob is None:
        return

    def selection_buttons(operator, prop, active, items):
        row = layout.row(align=True)
        for value, icon in items:
            props = row.operator(operator, text="", icon=icon, depress=active == value)
            setattr(props, prop, value)

    if object_mode == 'PARTICLE_EDIT':
        layout.row().prop(tool_settings.particle_edit, "select_mode", text="", expand=True)
    elif object_mode in {'EDIT', 'SCULPT_CURVES'} and ob.type == 'CURVES':
        selection_buttons(
            "curves.set_selection_domain", "domain", ob.data.selection_domain,
            (('POINT', 'CURVE_BEZCIRCLE'), ('CURVE', 'CURVE_PATH')),
        )

    if ob.type == 'GREASEPENCIL':
        if object_mode == 'EDIT':
            selection_buttons(
                "grease_pencil.set_selection_mode", "mode", tool_settings.gpencil_selectmode_edit,
                (('POINT', 'GP_SELECT_POINTS'), ('STROKE', 'GP_SELECT_STROKES'),
                 ('SEGMENT', 'GP_SELECT_BETWEEN_STROKES')),
            )
        prefix = {
            'SCULPT_GREASE_PENCIL': "use_gpencil_select_mask_",
            'VERTEX_GREASE_PENCIL': "use_gpencil_vertex_select_mask_",
        }.get(object_mode)
        if prefix:
            row = layout.row(align=True)
            for name in ("point", "stroke", "segment"):
                row.prop(tool_settings, prefix + name, text="")

    def color_attributes(active=True):
        row = layout.row()
        row.active = active
        row.popover(panel="VIEW3D_PT_slots_color_attributes", icon='GROUP_VCOL')

    def automasking(mode):
        paint = UnifiedPaintPanel.paint_settings_from_mode(context, mode)
        layout.popover(
            panel="VIEW3D_PT_mesh_paint_automasking",
            text="",
            icon=VIEW3D_HT_header._mesh_paint_automasking_icon(paint),
        )

    if object_mode in {'PAINT_GREASE_PENCIL', 'SCULPT_GREASE_PENCIL'}:
        if object_mode == 'PAINT_GREASE_PENCIL':
            layout.row(align=True).prop_with_popover(
                tool_settings,
                "gpencil_stroke_placement_view3d",
                text="",
                panel="VIEW3D_PT_grease_pencil_origin",
            )
        sub = layout.row(align=True)
        sub.active = tool_settings.gpencil_stroke_placement_view3d != 'SURFACE'
        sub.prop_with_popover(
            tool_settings.gpencil_sculpt,
            "lock_axis",
            text="",
            panel="VIEW3D_PT_grease_pencil_lock",
        )
        draw_topbar_grease_pencil_layer_panel(context, layout)

        if object_mode == 'PAINT_GREASE_PENCIL':
            tool = context.workspace.tools.from_space_view3d_mode(object_mode)
            if tool and tool.idname == "builtin_brush.Draw":
                settings = tool_settings.gpencil_sculpt.guide
                row = layout.row(align=True)
                row.prop(settings, "use_guide", text="", icon='GRID')
                sub = row.row(align=True)
                sub.active = settings.use_guide
                sub.popover(panel="VIEW3D_PT_grease_pencil_guide", text="Guides")
        else:
            layout.popover(
                panel="VIEW3D_PT_grease_pencil_sculpt_automasking",
                text="",
                icon=VIEW3D_HT_header._grease_pencil_sculpt_automasking_icon(tool_settings.gpencil_sculpt),
            )

    elif object_mode == 'SCULPT':
        from .space_toolsystem_common import ToolSelectPanelHelper
        tool = ToolSelectPanelHelper.tool_active_from_context(context)
        paint = UnifiedPaintPanel.paint_settings_from_mode(context, 'SCULPT')
        is_paint_tool = False
        if tool and tool.use_brushes:
            is_paint_tool = bool(paint.brush) and paint.brush.sculpt_brush_type in {'PAINT', 'SMEAR'}
        elif tool:
            is_paint_tool = tool.use_paint_canvas
        color_attributes(is_paint_tool and VIEW3D_PT_shading.get_shading(context).color_type == 'VERTEX')
        automasking('SCULPT')

    elif object_mode == 'VERTEX_PAINT':
        color_attributes()
        automasking('PAINT_VERTEX')

    elif object_mode == 'WEIGHT_PAINT':
        layout.row().popover(panel="VIEW3D_PT_slots_vertex_groups", icon='GROUP_VERTEX')
        automasking('PAINT_WEIGHT')

    elif object_mode == 'WEIGHT_GREASE_PENCIL':
        row = layout.row()
        row.popover(panel="VIEW3D_PT_slots_vertex_groups", icon='GROUP_VERTEX')
        draw_topbar_grease_pencil_layer_panel(context, row)

    elif object_mode == 'VERTEX_GREASE_PENCIL' or (object_mode == 'EDIT' and ob.type == 'GREASEPENCIL'):
        draw_topbar_grease_pencil_layer_panel(context, layout)

    elif object_mode == 'TEXTURE_PAINT':
        row = layout.row()
        row.popover(
            panel="VIEW3D_PT_slots_projectpaint",
            icon='MATERIAL' if tool_settings.image_paint.mode == 'MATERIAL' else 'IMAGE_DATA',
        )
        row.popover(
            panel="VIEW3D_PT_mask",
            icon=VIEW3D_HT_header._texture_mask_icon(tool_settings.image_paint),
            text="",
        )


# -----------------------------------------------------------------------------
# Registration

classes = (
    VIEW3D_MT_ios_mode,
    VIEW3D_MT_ios_object,
    TOPBAR_MT_ios_window,
    TOPBAR_MT_ios_workspace_scene,
    TOPBAR_PT_ios_scene,
    WM_OT_ios_finger_control,
    WM_OT_ios_on_screen_keys_toggle,
    WM_OT_ios_status_bar_toggle,
) if IS_IOS else ()

_BEFORE = (
    ("VIEW3D_PT_snapping", _draw_snapping_switch),
    ("VIEW3D_PT_proportional_edit", _draw_proportional_switch),
    ("VIEW3D_PT_overlay", _draw_overlay_switches),
    ("VIEW3D_PT_shading", _draw_shading_switches),
)
_AFTER = (
    ("VIEW3D_PT_transform_orientations", _draw_pivot),
    ("VIEW3D_MT_view", _draw_change_editor),
    ("TOPBAR_MT_file", _draw_project),
    ("TOPBAR_MT_blender", _draw_added_topbar_menus),
)


# `bl_ui` registers `classes`, then calls this.
def register():
    if not IS_IOS:
        return
    for name, func in _BEFORE:
        getattr(bpy.types, name).prepend(func)
    for name, func in _AFTER:
        getattr(bpy.types, name).append(func)


def unregister():
    if not IS_IOS:
        return
    for name, func in _BEFORE + _AFTER:
        getattr(bpy.types, name).remove(func)
