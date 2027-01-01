# iPad UI step 1: audit

Date: 2026-12-30. No app code was changed.

## How to read this

- **Proved**: read directly in the code, or shown by a command run for this audit.
- **Calculated**: worked out from the code's numbers, not seen on an iPad.
- **Suspected**: likely, but not shown.
- Nothing here was checked on an iPad. Findings come from the code, the unit tests and the built-in layout files.

Sizes assume the factory scale. GHOST reports 144 DPI (`intern/ghost/intern/GHOST_WindowIOS.mm:3203`), its pixel size stays 1.0 (`GHOST_WindowIOS.mm:3071` is empty), and the default UI scale is 1.65. One interface unit is then 2.475 pixels, about 1.24 points on a 2x iPad. "11-inch portrait" means 834 points wide.

## A. Review of the changes so far

### High

**A1. The iPad toolbar defaults also apply on Mac, Windows and Linux.** Proved.
- Where: `source/blender/blenloader/intern/versioning_defaults_ios.hh:27`
- Cause: the guard is `#ifdef OS_IOS`. `BLI_build_config.hh:146-148` defines `OS_IOS` as 0 on other platforms, so it is always "defined". Running the preprocessor for macOS took the iPad branch; `#if OS_IOS` did not.
- What the user would notice: nothing on iPad. Desktop builds from this branch start with a wide toolbar on the right.
- Fix: change `#ifdef` to `#if`. Add a test that rejects `#ifdef OS_IOS`.

**A2. The layers panel reopens in the middle of the screen in some workspaces.** Proved from code and layouts.
- Where: `scripts/startup/bl_ui/space_layers_ios.py:37-39` and `:64-86`
- Cause: the panel is always cut from the left of the largest 3D view. That view does not touch the left edge everywhere.

| Workspace | After hide, then show |
|---|---|
| Layout, Modeling, Sculpting | On the left. Correct (in Layout it stops above the timeline) |
| UV Editing, Texture Paint | In the middle, between the image editor and the 3D view |
| Animation | In the middle, between the two 3D views |
| Shading | Right of the file browser and image editor, upper half only |
| Geometry Nodes | Middle of the upper half, right of the spreadsheet |
| Scripting | On the left, but squeezed into a small 3D view |
| Rendering, Compositing | Button is greyed out, because there is no 3D view (`:95-99`) |

- Fix: add the panel at the left edge of the whole screen instead of splitting the 3D view. If Blender's area tools cannot do that cleanly, hide and show the existing areas (see A4).

**A3. Hiding the panel closes every Outliner and Properties editor, but showing it restores only one of each.** Proved.
- Where: `space_layers_ios.py:29-34`, `:42-51`, `:79-85`
- This affects a built-in workspace: Scripting ships with two Outliners. It also affects any editor the user added.
- What the user would notice: extra editors disappear. They can be rebuilt by hand, but that conflicts with the "nothing gets removed" rule.
- Fix: act only on the panel's own two areas, and leave others alone.

### Medium

**A4. Hiding the panel forgets how it was set up.** Proved.
- Where: `space_layers_ios.py:49-50`. `screen.area_close` deletes the area and the editor inside it.
- Lost from Properties: pinned item, active tab, visible-tab choices, "Sync with Outliner", search text and scroll position.
- Lost from the Outliner: display mode, filters, search text, scroll position and expanded rows.
- Also lost: the panel's width and the split between its two halves.
- Fix: save these settings before closing and put them back on opening. Pinning, tabs, filters and display mode are reachable from Python. Scroll and expanded rows probably are not (not verified), so a true hide in C++ would be needed to keep everything.

**A5. The startup move from right to left covers only the workspace on screen.** Proved.
- Where: `space_layers_ios.py:126-148`

| Situation | Does it move? |
|---|---|
| First launch or New File with the built-in layout | Yes, for the visible workspace only |
| Switching to another built-in workspace | No, its panel stays on the right |
| Opening a saved file | No, the file's layout is kept |
| The user has saved their own startup file | No |
| Built-in templates with a 3D view on screen | Yes |
| Video Editing template | No, it has no 3D view |

- Fix: also run it the first time each built-in workspace is shown.

**A6. The startup move may be skipped by bad timing.** Suspected.
- Where: `space_layers_ios.py:132`, `:148`
- It runs once, 0.1 seconds after loading, and compares positions. If areas have no position yet, every `x` is 0, the test fails and it never retries.
- Fix: retry for a short time while sizes are still zero.

**A7. The sidebar can cover the whole 3D view in portrait.** Calculated.
- Where: `blenloader/intern/versioning_defaults_ios.hh:31-33`, `editors/screen/area.cc:1868-1888`
- On an 11-inch iPad with the panel open, the 3D view is about 459 points wide. The toolbar takes about 119, leaving 340. The sidebar wants about 346, so it fills all of the remaining space.
- Fix: decide how the sidebar should behave in portrait before designing around it.

**A8. Rotating the iPad changes the panel's width.** Proved from code, sizes calculated.
- Where: `space_layers_ios.py:70-71` sets the width only when opening. `editors/screen/screen_geometry.cc:251` then scales all areas together.
- On an 11-inch iPad, a panel opened in landscape (396 points) shrinks to about 277 in portrait. One opened in portrait (375) grows to about 537 in landscape.
- Fix: set the width again after rotation, unless the user dragged it.

**A9. A normal tap can open a tool group by mistake.** Proved from code, feel not tested.
- Where: `editors/interface/interface_tool_ios.hh:44-46`
- The corner covers the right 40% and bottom 45% of the button, about 18% of it. The name sits there too, so tapping the end of the name opens the group instead of picking the tool.
- Drag, long press and dragging off the button look safe. The new code runs only on release (`interface_handlers.cc:5239-5254`), long press keeps its own timer (`:9676`), and dragging off cancels. Pencil uses the same path as touch.
- Fix: try a smaller corner on the iPad, or let a second tap on the active tool open its group.

**A10. Toolbar side and width apply only to built-in layouts.** Proved.
- Where: `blenloader/intern/versioning_defaults.cc:134`, inside the "builtin templates only" section
- Files saved earlier or on a desktop keep a narrow toolbar on the left, without names.
- Fix: decide whether opened files should be adjusted (decision 4 below).

**A11. The new Python and C++ code has no tests.** Proved.
- No file in `build_files/ios/tests` mentions these modules or `OS_IOS`. A test would have caught A1.
- Fix: add unit tests for grouping, names, guards and the panel's choice of areas.

### Low

- **A12. Some tools now take two taps.** Rotate, Scale and Transform sit behind Move, and Bevel behind Inset (`space_toolsystem_ios.py:20-23`). The button shows the last one used.
- **A13. A group can show the wrong tool after changing mode.** The remembered choice is a position, and the Move group has five tools in Object Mode but four in Sculpt Mode. Position 4 is Scale Cage in one and Transform in the other (`space_toolsystem_common.py:437`).
- **A14. Some short names are unclear.** "Edge", "Vertex", "Line" and "Region" say little outside their group. "Turn" and "Resize" do not match Blender's menus, search or tutorials. New names may also lack translations (not verified).
- **A15. Panel errors are not handled.** `bpy.ops` raises an error when closing fails, so the check at `space_layers_ios.py:50` is skipped. If the second split fails, the button still reports success (`:82-83`).
- **A16. The width comment is misleading.** `PANEL_WIDTH = 320` is described as points (`space_layers_ios.py:20-21`), but works out at about 396. In 11-inch portrait the 45% limit always applies instead.
- **A17. Grouping covers only the 3D view.** Image, node and video toolbars get the big buttons and short names, but not the Move group (`space_toolsystem_toolbar.py:3830`).

### Checked and found sound

- **Every tool is still reachable.** `regroup()` was run on sample Object, Edit Mesh and Sculpt lists and lost nothing. By reading, other modes go through the same function, which only merges entries. Other editors' lists are untouched.
- **Closing the panel from its own header.** Blender clears the window context after closing an area, and the Python wrapper leaves it cleared (`python/intern/bpy_rna_context.cc:419-427`). No crash path was found.
- **Fullscreen.** The button is disabled while an editor is maximized (`space_layers_ios.py:97`).
- **More than one window.** The button acts only on its own window. The startup step can add a panel to any open window without one (`:139-143`), which matters only if a second window is open at startup.
- **Saved files.** The panel is made of ordinary areas, so it saves and loads normally.

## B. What is hidden or cut off in portrait

What overflows is calculated or suspected. Please confirm it with screenshots.

| Item | Problem in portrait | How it is reached today |
|---|---|---|
| Top bar menus | Share one row with workspace tabs, scene and view layer | Tap; the row scrolls sideways |
| Workspace tabs | 11 built-in tabs do not fit beside the menus | Scroll the top bar |
| Scene and view layer pickers | Pushed to the right, compete with the tabs | Scroll the right part |
| 3D view header | About 459 points for mode, menus, snapping, overlays and shading | Scroll the header |
| Tool settings | Same width; worst in Sculpt and Paint, with many pop-up buttons | Scroll, or the Tool tab in Properties, or the sidebar |
| Sidebar | Closed at first; covers the view when open (A7) | Edge arrow, View menu, or N on a keyboard |
| Outliner header | Editor menu, mode, search, filter, new collection and close arrow in about 375 points. The last buttons may be cut off | Scroll the header |
| Properties header | Search and options fit, but there is little spare room | Tap |
| Properties tabs | Icons only; long lists run off the bottom | Scroll the strip |
| Timeline | About 7% of the height in Layout | Drag its top edge |
| Layers button | Greyed out in Rendering and Compositing | Use the panels already on screen |

Two-finger scrolling should move these rows. Whether one finger or the Pencil does was not verified.

## C. Settings tabs as a four-across grid

### Why the earlier attempt drew blank

The reverted code is not in the checkout, and git commands are not allowed in this step. This is based on the description in the step file.

**Proved from the current code**
1. The tab strip is laid out with no set width (`editors/screen/area.cc:3346-3353`), so buttons take their natural width.
2. A tab with a name asks for 10 units of width in this layout (`interface_layout.cc:471`), about 200 interface units.
3. The strip is 29 units wide (`DNA_screen_types.h:600`), so 2.5 times wider is about 72.
4. Every `Tab` button is then moved so its right edge meets the strip's right edge (`interface_align.cc:345-348`). Its left part, and its center, end up off screen.
5. Stacked drawing centers the icon and name in the button. The center would be about 28 units left of the visible strip.
6. Unselected tabs are nearly black in the default theme (`userdef_default_theme.c:112-121`), so the visible part would look empty.

**Suspected**
- Together these explain a blank strip: it was drawing, but the icons and names were off screen. Confirming it would need the old code running.

**What this means for the grid**
- Do not use the `Tab` button type. In a strip across the top, the same rule would move every row to the same height (`interface_align.cc:337-340`), stacking them on top of each other.
- Blender's `Row` button type avoids this, and its selected color is already blue (`userdef_default_theme.c:62-71`).

### Options

| | 1. Move the tab strip to the top (recommended) | 2. Draw the tabs as a panel above the settings | 3. Python-only grid |
|---|---|---|---|
| How | On iPad, place the existing tab region across the top and fill it with a four-column grid | Hide the tab region and add a panel to the settings area | Use `prop_tabs_enum(expand_as='ROW')` in a Python grid |
| Files | New `interface_tabs_ios.hh`; small hooks in `area.cc`, `interface_layout.cc`, `space_buttons.cc`; extend `interface_tool_ios.hh` | `space_properties.py`, `space_buttons.cc`, a new iOS file | `space_properties.py`, plus the region change from option 1 |
| Risk | Medium | Medium to high | Low for the grid, but not enough alone |
| Mismatch with design | None expected, except one long name | Tabs scroll away with the settings. Missing in the Tool tab, which draws another editor's panels (`space_view3d.cc:1321-1328`). If all tabs are hidden, nothing draws, so the visibility menu is lost | Group separators become empty cells, so rows break unevenly |
| Saved layouts | Keep the saved position and override it only while placing the region. Files stay normal for desktop | Hide it with a live check, not the saved "hidden" flag, or desktop files lose their tabs | Same as option 1 |

**Recommendation: option 1.** The tabs stay fixed above the settings, all current behavior stays in one place, and saved files are not changed.

### What option 1 must handle

- **Live list:** build from the same enum Blender uses (`rna_space.cc:2443`), in its order.
- **Search marks:** results are numbered with separators included (`rna_space.cc:2504-2513`). The grid drops separators, so it must keep the original numbers.
- **Data tab:** its icon changes with the object, and must come from the live list.
- **Height:** it depends on the number of tabs, which changes with the selection. The region must resize when the row count changes, and never start at zero rows.
- **Lack of space:** a top region that does not fit is hidden completely (`area.cc:1845-1847`). The height must be limited and allowed to scroll.
- **Visibility menu:** `PROPERTIES_PT_visibility` needs its own place, such as the last cell.
- **Other platforms:** every hook must use `#if OS_IOS`, not `#ifdef` (see A1).

### Will the names fit?

Measured in Blender's font at the toolbar's name size, in interface units. The measurement used the font's thin weight, so real text is slightly wider. A column is about 75 units in 11-inch portrait.

| Name | Width | Fits? |
|---|---|---|
| Most names, such as Modifiers and View Layer | 18-47 | Yes |
| Strip Modifiers | 60 | Yes |
| Bone Constraints | 71 | Barely |
| Compositor & Effects | 87 | No |

- "Compositor & Effects" is off by default, but can be switched on. It needs a shorter display name.
- If A8 is not fixed, a panel opened in landscape gives columns of about 56 units in portrait. Three names would then be cut off.

### Space cost

A typical mesh object shows about 14 or 15 tabs, so four rows. At the toolbar's button height that is about 255 points. In 11-inch landscape this could take around half of the settings area. Slightly shorter buttons would help.

## D. Upcoming work

| Work | Main files | Difficulty | Main risk |
|---|---|---|---|
| Duplicate, Mirror, Delete in the toolbar | `space_toolsystem_ios.py`, `space_toolsystem_common.py`; commands are in `space_view3d.py` | Easy to medium | These are actions, not tools. Each mode needs a different command, and Delete needs a clear undo |
| Top menu bar with icons | `space_topbar.py`, a new iOS file | Medium | Fitting menus and 11 workspaces in portrait without hiding any |
| Friendlier Preferences | `space_userpref.py`, `space_userpref.cc` | Medium | 3,236 lines and many add-on panels. It opens as a full-screen window on iPad |
| Friendlier pop-up dialogs | `wm_operators.cc`, `interface_region_popup.cc` | Medium to hard | Shared by every command, so a mistake shows up everywhere |
| Color wheel | `interface_region_color_picker.cc`, `interface_template_color_picker.cc`, `interface_handlers.cc`, `interface_widgets.cc` | Medium | Blender already has a circle picker; size, touch and Pencil handling are the work |
| Line icons | `release/datafiles/icons_svg` (about 800 files), `release/datafiles/icons` (toolbar `.dat` files), `icons_blend`, `UI_icons.hh` | Hard, mostly drawing | Two icon systems. Toolbar icons are colored triangles, not SVG. Partial sets look mismatched |
| 3MF export | New exporter; menu in `space_topbar.py`; `source/blender/io/stl` as a model | Medium | No 3MF code exists here. It needs a ZIP writer, correct units and watertight meshes. Python's `zipfile` is the simplest route; check it on iPad |

## E. Test baseline

- Command: `python3 -m unittest discover -s build_files/ios/tests`
- Python 3.13.17
- **500 tests run, 500 passed, 0 failed, 0 errors.** 89.9 seconds.
- Failing tests: none. Any failure in a later step is new.
- No simulator suite or build was run.

## Recommended order of work

1. Fix the desktop guard (A1) and add the missing tests (A11). Small and safe.
2. Fix the layers panel: position, extra editors, remembered settings, other workspaces and rotation (A2 to A6, A8, A15).
3. Decide how the sidebar works in portrait (A7).
4. Build the settings tab grid with option 1. It depends on a stable panel width from step 2.
5. Tune the corner tap and tool names (A9, A12 to A14, A17).
6. Add Duplicate, Mirror and Delete.
7. Top bar, then Preferences and dialogs.
8. Color wheel, 3MF export and line icons, in any order.

## Decisions for Mani

1. Should the layers button leave extra Outliner or Properties editors alone? Recommended: yes.
2. What short name should replace "Compositor & Effects" in the grid? Suggested: "Compositor".
3. In portrait, should opening the sidebar cover the view, or close the layers panel first? Suggested: close the panel first.
4. Should files saved on a desktop open with the iPad toolbar? Suggested: leave them alone and offer a button.
5. Keep "Turn" and "Resize", or return to "Rotate" and "Scale"? Suggested: return, so tutorials match.
