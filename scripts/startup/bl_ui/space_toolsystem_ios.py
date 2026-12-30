# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""
iPad tool bar adjustments: shorter tool names, extra tool groups and larger buttons.
Everything here is a no-op on other platforms, no tools are added or removed.
"""

import sys

IS_IOS = sys.platform == "ios"

# Buttons tall enough for an icon with its name below.
TOOL_SCALE_Y = 2.6
# Above this region width names are drawn.
TEXT_WIDTH_MIN = 75.0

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
    "builtin.rotate": "Turn",
    "builtin.scale": "Resize",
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
