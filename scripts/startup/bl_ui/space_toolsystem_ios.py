# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""
iPad tool bar adjustments: shorter tool names, extra tool groups and larger buttons.
Everything here is a no-op on other platforms, no tools are added or removed.
"""

import sys

IS_IOS = sys.platform == "ios"

# Points on the screen for one unit of the interface, at the default resolution scale.
_POINTS = 1.2375
# Buttons are 60 points high, a unit of layouts has 20 units of the interface.
TOOL_SCALE_Y = 60.0 / _POINTS / 20.0
# The list beside the tool bar is 78 points wide.
SUBMENU_WIDTH = 78.0 / _POINTS / 20.0
# Above this region width names are drawn, the tool bar is 58 wide.
TEXT_WIDTH_MIN = 50.0

# Tools which share one button, the first one found decides the position.
_GROUPS = (
    ("builtin.move", "builtin.rotate", "builtin.scale", "builtin.scale_cage", "builtin.transform"),
    ("builtin.inset_faces", "builtin.bevel"),
)

_NAMES = {
    "builtin.select": "Tweak",
    "builtin.select_box": "Select",
    "builtin.select_circle": "Circle Select",
    "builtin.select_lasso": "Lasso Select",
    "builtin.annotate_line": "Line",
    "builtin.annotate_polygon": "Polygon",
    "builtin.annotate_eraser": "Eraser",
    "builtin.primitive_cube_add": "Cube",
    "builtin.primitive_cone_add": "Cone",
    "builtin.primitive_cylinder_add": "Cylinder",
    "builtin.primitive_uv_sphere_add": "UV Sphere",
    "builtin.primitive_quad_sphere_add": "Quad Sphere",
    "builtin.primitive_ico_sphere_add": "Ico Sphere",
    "builtin.inset_faces": "Inset",
    "builtin.extrude_region": "Region",
    "builtin.extrude_manifold": "Manifold",
    "builtin.extrude_along_normals": "Along Normals",
    "builtin.extrude_individual": "Individual",
    "builtin.extrude_to_cursor": "To Cursor",
    "builtin.offset_edge_loop_cut": "Offset Loop Cut",
    "builtin.edge_slide": "Edge",
    "builtin.vertex_slide": "Vertex",
    # Broken at the soft hyphen when it doesn't fit.
    "builtin.breakdowner": "Break\u00addowner",
}


# The buttons after the tools of the 3D viewport: Duplicate, Mirror, Delete. They do something at
# once and are never the active tool. `view3d_tool_actions_ios.cc` has what they do in each mode.
_ACTIONS = {
    'OBJECT': "DMX",
    'EDIT_MESH': "DMX",
    'EDIT_CURVE': "DMX",
    'EDIT_SURFACE': "DMX",
    'EDIT_ARMATURE': "DMX",
    'EDIT_GREASE_PENCIL': "DMX",
    'EDIT_METABALL': "DMX",
    'EDIT_CURVES': "DMX",
    'EDIT_POINTCLOUD': "DX",
    'EDIT_LATTICE': "M",
    'EDIT_TEXT': "X",
    'PARTICLE': "X",
}


def tool_label(item):
    if IS_IOS:
        return _NAMES.get(item.idname, item.label)
    return item.label


def _sub_items(item):
    return item if type(item) is tuple else (item,)


def regroup(items):
    """
    Merge the tools of each group in ``_GROUPS`` into a single tuple.
    """
    items = list(items)
    if not IS_IOS:
        return items

    for group in _GROUPS:
        matches = [
            i for i, item in enumerate(items)
            if item is not None and any(
                sub is not None and getattr(sub, "idname", None) in group
                for sub in _sub_items(item)
            )
        ]
        if len(matches) < 2:
            continue
        merged = tuple(sub for i in matches for sub in _sub_items(items[i]))
        items[matches[0]] = merged
        for i in reversed(matches[1:]):
            del items[i]
    return items


def draw_actions(ui_gen, context, show_text):
    """
    Add the buttons that do something at once below the tools, as a group of their own.
    """
    if not IS_IOS or context.space_data.type != 'VIEW_3D':
        return
    actions = _ACTIONS.get(context.mode, "")
    if not actions:
        return
    ui_gen.send(True)
    if "D" in actions:
        ui_gen.send(False).operator(
            "view3d.ios_tool_duplicate", text="Duplicate" if show_text else "", icon='IOS_DUPLICATE',
        )
    if "M" in actions:
        ui_gen.send(False).operator_menu_hold(
            "view3d.ios_tool_mirror", text="Mirror" if show_text else "", icon='IOS_MIRROR',
            menu="VIEW3D_MT_ios_tool_mirror",
        )
    if "X" in actions:
        ui_gen.send(False).operator(
            "view3d.ios_tool_delete", text="Delete" if show_text else "", icon='IOS_TRASH',
        )


classes = ()

if IS_IOS:
    from bpy.types import Menu

    class VIEW3D_MT_ios_tool_mirror(Menu):
        bl_label = "Mirror"

        def draw(self, _context):
            layout = self.layout
            layout.scale_y = TOOL_SCALE_Y
            layout.ui_units_x = SUBMENU_WIDTH
            for axis in "XYZ":
                layout.operator(
                    "view3d.ios_tool_mirror_axis", text=axis, translate=False, icon='IOS_AXIS_' + axis,
                ).axis = axis

    classes = (VIEW3D_MT_ios_tool_mirror,)
