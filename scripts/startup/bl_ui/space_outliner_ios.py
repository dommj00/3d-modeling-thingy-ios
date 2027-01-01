# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""
iPad header and menus of the Outliner. Every option and command of
`space_outliner.py` is here or in the menus this file opens, with larger buttons
and plainer names.

The header has up to three rows: `OUTLINER_HT_header`, the search field, and the
controls that only some display modes have. A short editor has a single row with
all of it. The number of rows and their place are decided in
`source/blender/editors/space_outliner/outliner_header_ios.cc`.
"""

import sys

import bpy
from bpy.types import Header, Menu

IS_IOS = sys.platform == "ios"

_MODE_DESCRIPTIONS = {
    'VIEW_LAYER': "Your objects and collections",
    'SCENES': "All scenes and what is in them",
    'SEQUENCE': "Video, image and sound strips",
    'LIBRARIES': "Everything stored in this file",
    'DATA_API': "Low-level data, for scripting",
    'LIBRARY_OVERRIDES': "Changes to linked files",
    'ORPHAN_DATA': "Items not used anywhere",
}


# -----------------------------------------------------------------------------
# Header

def _is_panel(context):
    from .space_layers_ios import _panel_visible

    screen = context.screen
    return _panel_visible(screen) and context.area.x == min(area.x for area in screen.areas)


def _is_single_row(context):
    # A header with more rows is at least 64 units high, a single row is 26.
    return context.region.height < 45.0 * context.preferences.system.ui_scale


def _has_search(space):
    # The same exception as in `OUTLINER_HT_header`.
    return not (space.display_mode == 'LIBRARY_OVERRIDES' and space.lib_override_view_mode == 'HIERARCHIES')


def _has_mode_controls(space):
    # Keep in sync with `has_mode_controls` in `outliner_header_ios.cc`.
    return space.display_mode in {'SEQUENCE', 'LIBRARIES', 'DATA_API', 'ORPHAN_DATA', 'LIBRARY_OVERRIDES'}


def _draw_search(layout, space):
    layout.prop(space, "filter_text", icon='VIEWZOOM', text="")


def _draw_mode_controls(layout, context):
    space = context.space_data
    display_mode = space.display_mode

    if display_mode == 'LIBRARY_OVERRIDES':
        layout.prop(space, "lib_override_view_mode", text="")

    elif display_mode == 'SEQUENCE':
        layout.prop(space, "use_sync_select", icon='UV_SYNC_SELECT', text="Sync Selection")

    elif display_mode in {'LIBRARIES', 'ORPHAN_DATA'}:
        row = layout.row(align=True)
        row.prop(space, "use_filter_id_type", text="", icon=(
            'FILTER_FILLED' if space.use_filter_id_type else 'FILTER'))
        sub = row.row(align=True)
        sub.active = space.use_filter_id_type
        sub.prop(space, "filter_id_type", text="", icon_only=True)
        if display_mode == 'ORPHAN_DATA':
            layout.operator("outliner.orphans_purge", text="Purge")

    elif display_mode == 'DATA_API':
        scene = context.scene
        bpy.types.OUTLINER_MT_editor_menus.draw_collapsible(context, layout)

        row = layout.row(align=True)
        row.operator("outliner.keyingset_add_selected", icon='ADD', text="")
        row.operator("outliner.keyingset_remove_selected", icon='REMOVE', text="")

        if scene.keying_sets.active:
            row = layout.row()
            row.prop_search(scene.keying_sets, "active", scene, "keying_sets", text="")

            row = layout.row(align=True)
            row.operator("anim.keyframe_insert", text="", icon='KEY_HLT')
            row.operator("anim.keyframe_delete", text="", icon='KEY_DEHLT')
        else:
            row = layout.row()
            row.label(text="No Keying Set Active")


def draw_header(self, context):
    layout = self.layout
    space = context.space_data
    display_mode = space.display_mode

    if not _is_panel(context):
        layout.template_header()

    # Blender's name for this display mode is "View Layer".
    title = "Layers"
    if display_mode != 'VIEW_LAYER':
        title = space.bl_rna.properties["display_mode"].enum_items[display_mode].name
    layout.menu("OUTLINER_MT_ios_display_mode", text=title)

    layout.separator_spacer()

    if _is_single_row(context):
        if _has_search(space):
            _draw_search(layout, space)
        if _has_mode_controls(space):
            _draw_mode_controls(layout, context)

    if display_mode == 'VIEW_LAYER':
        layout.operator("outliner.collection_new", text="", icon='COLLECTION_NEW')
    if display_mode in {'SCENES', 'VIEW_LAYER', 'LIBRARY_OVERRIDES'}:
        layout.popover(panel="OUTLINER_PT_filter", text="", icon='FILTER')
    layout.menu("OUTLINER_MT_ios_more", text="", icon='THREE_DOTS')


class OUTLINER_HT_ios_search(Header):
    bl_space_type = 'OUTLINER'

    def draw(self, context):
        _draw_search(self.layout, context.space_data)


class OUTLINER_HT_ios_mode_controls(Header):
    bl_space_type = 'OUTLINER'

    def draw(self, context):
        _draw_mode_controls(self.layout, context)


# -----------------------------------------------------------------------------
# Menus

class OUTLINER_MT_ios_display_mode(Menu):
    bl_label = "Display Mode"
    bl_description = "Choose what the list shows"

    def draw(self, context):
        layout = self.layout
        space = context.space_data

        for item in space.bl_rna.properties["display_mode"].enum_items:
            col = layout.column(align=True)
            col.prop_enum(space, "display_mode", item.identifier)
            description = _MODE_DESCRIPTIONS.get(item.identifier)
            if description:
                row = col.row()
                row.active = False
                row.label(text=description, icon='BLANK1')


class OUTLINER_MT_ios_more(Menu):
    bl_label = "More"
    bl_description = "Commands for the list and the selected items"

    def draw(self, context):
        layout = self.layout
        space = context.space_data
        display_mode = space.display_mode

        if display_mode == 'VIEW_LAYER':
            bpy.types.OUTLINER_MT_collection_new.draw_without_context_menu(context, layout)
            layout.separator()

        layout.label(text="List")
        layout.menu_contents("OUTLINER_MT_context_menu_view")
        layout.separator()

        # The entries of `OUTLINER_MT_context_menu.draw_common_operators`, on the same conditions.
        layout.label(text="Selected Item")
        if display_mode not in {'SEQUENCE', 'LIBRARY_OVERRIDES'}:
            layout.menu_contents("OUTLINER_MT_asset")
        if display_mode == 'LIBRARY_OVERRIDES':
            layout.operator("outliner.liboverride_property_remove", text="Remove")
        layout.menu("OUTLINER_MT_liboverride", icon='LIBRARY_DATA_OVERRIDE')
        layout.separator()

        if _is_panel(context):
            layout.label(text="This Panel")
            layout.prop_menu_enum(context.area, "ui_type", text="Change Editor")
        layout.menu("INFO_MT_area")


def draw_rename(layout):
    """The first entry of the menu of an item. Other item menus get it in C++."""
    if not IS_IOS:
        return
    layout.operator("outliner.item_rename", text="Rename").use_active = True
    layout.separator()


# -----------------------------------------------------------------------------
# Filter

def _heading(layout, text):
    layout.separator()
    layout.label(text=text)


def _grid(layout):
    return layout.grid_flow(row_major=True, columns=2, even_columns=True, align=False)


def _check(layout, space, prop, text, icon='BLANK1'):
    row = layout.row()
    row.label(icon=icon)
    row.prop(space, prop, text=text)


def _draw_filter_buttons(layout, space):
    # The property names of these start with `show_restrict_column_`.
    columns = (
        ("enable", "Include in This View Layer"),
        ("select", "Can Be Selected"),
        ("hide", "Show in the 3D View"),
        ("viewport", "Enable in All Viewports"),
        ("render", "Show in Renders"),
        ("holdout", "Holdout"),
        ("indirect_only", "Indirect Only"),
    )
    layout.label(text="Buttons Beside Each Item")
    grid = _grid(layout)
    for name, text in columns:
        if space.display_mode == 'SCENES' and name in {"enable", "holdout", "indirect_only"}:
            continue
        # These have an icon of their own.
        grid.prop(space, "show_restrict_column_" + name, text=text)


def _draw_filter_list(layout, space):
    data = bpy.data

    _heading(layout, "Show in the List")
    grid = _grid(layout)
    _check(grid, space, "use_filter_view_layers", "All View Layers", 'RENDERLAYERS')
    _check(grid, space, "use_filter_collection", "Collections", 'GROUP')
    _check(grid, space, "use_filter_object", "Objects", 'OBJECT_DATAMODE')

    row = layout.row()
    row.label(text="Only Objects That Are")
    row.prop(space, "filter_state", text="")
    row = layout.row()
    row.enabled = space.filter_state != 'ALL'
    row.prop(space, "filter_invert", text="Reverse That Choice", icon='ARROW_LEFTRIGHT')

    col = layout.column()
    col.active = space.use_filter_object
    grid = _grid(col)
    if data.meshes:
        _check(grid, space, "use_filter_object_mesh", "Meshes", 'MESH_DATA')
    if data.lights:
        _check(grid, space, "use_filter_object_light", "Lights", 'LIGHT_DATA')
    if data.cameras:
        _check(grid, space, "use_filter_object_camera", "Cameras", 'CAMERA_DATA')
    if data.armatures:
        _check(grid, space, "use_filter_object_armature", "Armatures", 'ARMATURE_DATA')
    if data.grease_pencils:
        _check(grid, space, "use_filter_object_grease_pencil", "Grease Pencil", 'STROKE')
    _check(grid, space, "use_filter_object_empty", "Empties", 'EMPTY_DATA')
    if (
            data.curves or
            data.metaballs or
            (hasattr(data, "hair_curves") and data.hair_curves) or
            (hasattr(data, "pointclouds") and data.pointclouds) or
            data.volumes or
            data.lightprobes or
            data.lattices or
            data.fonts or
            data.speakers
    ):
        _check(grid, space, "use_filter_object_others", "Others")
    _check(grid, space, "use_filter_children", "Object Children")
    _check(grid, space, "use_filter_object_content", "Object Contents")

    col = layout.column()
    col.active = space.use_filter_object and space.use_filter_object_content
    grid = _grid(col)
    _check(grid, space, "use_filter_object_data", "Object Data", 'OBJECT_DATA')
    _check(grid, space, "use_filter_object_vertex_groups", "Vertex Groups", 'GROUP_VERTEX')
    _check(grid, space, "use_filter_object_shape_keys", "Shape Keys", 'SHAPEKEY_DATA')
    _check(grid, space, "use_filter_object_animation", "Animation Data", 'ANIM_DATA')
    _check(grid, space, "use_filter_object_constraints", "Constraints", 'CONSTRAINT')
    _check(grid, space, "use_filter_object_modifiers", "Modifiers", 'MODIFIER_ON')
    _check(grid, space, "use_filter_bone_collections", "Bone Collections", 'GROUP_BONE')
    _check(grid, space, "use_filter_grease_pencil_effects", "Grease Pencil Effects", 'SHADERFX')
    _check(grid, space, "use_filter_pose_bones", "Pose Bones", 'BONE_DATA')
    _check(grid, space, "use_filter_object_materials", "Materials", 'MATERIAL')


def draw_filter(self, context):
    layout = self.layout
    space = context.space_data
    display_mode = space.display_mode

    if display_mode in {'VIEW_LAYER', 'SCENES'}:
        _draw_filter_buttons(layout, space)

    if display_mode != 'DATA_API':
        _heading(layout, "Order")
        layout.prop(space, "sort_method", text="Sort")

    if display_mode == 'VIEW_LAYER':
        _draw_filter_list(layout, space)

    if _has_search(space):
        _heading(layout, "Search")
        grid = _grid(layout)
        grid.prop(space, "use_filter_complete", text="Exact Match")
        grid.prop(space, "use_filter_case_sensitive", text="Case Sensitive")

    if display_mode != 'LIBRARY_OVERRIDES':
        _heading(layout, "Following Your Selection")
        grid = _grid(layout)
        grid.prop(space, "use_sync_select", text="Sync Selection")
        row = grid.row()
        row.active = space.use_sync_select
        row.prop(space, "scroll_to_active", text="Scroll to Active")
        row = grid.row()
        row.active = space.scroll_to_active and space.use_sync_select
        row.prop(space, "expand_on_focus")

        _heading(layout, "Extra Columns")
        grid = _grid(layout)
        grid.prop(space, "show_mode_column", text="Mode Column")
        if display_mode in {'VIEW_LAYER', 'SCENES'}:
            grid.prop(space, "show_users_column", text="Users Column")

    elif space.lib_override_view_mode == 'PROPERTIES' and bpy.data.libraries:
        _heading(layout, "Show in the List")
        _check(layout, space, "use_filter_lib_override_system", "System Overrides", 'LIBRARY_DATA_OVERRIDE')


classes = (
    OUTLINER_HT_ios_search,
    OUTLINER_HT_ios_mode_controls,
    OUTLINER_MT_ios_display_mode,
    OUTLINER_MT_ios_more,
) if IS_IOS else ()
