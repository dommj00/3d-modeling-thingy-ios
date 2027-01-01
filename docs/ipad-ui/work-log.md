# iPad UI work log

Written only by Claude Code. Read this before starting any step.

## 2026-12-30: step 1, audit

Read-only. No app code changed. Findings are in `docs/ipad-ui/audit.md`.

One `git status` was run by mistake while opening the step file, before its no-git rule had been read. It changed nothing, and no other git command was run.

### Already done before this step

| Area | Files |
|---|---|
| Layers panel | `scripts/startup/bl_ui/space_layers_ios.py`, `scripts/startup/bl_ui/__init__.py` |
| Toolbar names, groups, sizes | `scripts/startup/bl_ui/space_toolsystem_ios.py`, `space_toolsystem_common.py`, `space_toolsystem_toolbar.py` |
| Icon above name, corner tap, list direction | `source/blender/editors/interface/interface_tool_ios.hh`, `interface_widgets.cc`, `interface_handlers.cc`, `interface_layout.cc`, `CMakeLists.txt` |
| Toolbar side and width | `source/blender/blenloader/intern/versioning_defaults_ios.hh`, `versioning_defaults.cc`, `source/blender/blenloader/CMakeLists.txt` |
| iOS 26.0 SDK compile fix | `intern/cycles/device/metal/kernel.mm` |

Seen working in iPad screenshots (from the step file):
- Toolbar on the right with names under icons.
- Outliner over Properties on the left.
- Layers button at top left.

Not confirmed on iPad:
- Tapping a tool's corner arrow to open its group.
- Hiding and showing the panel repeatedly.

### Known history

- A newly split area reports zero size and position until the next redraw.
- `bl_ui/__init__.py` registers each module's `classes`. It does not call a module's `register()` unless a call is added there.
- Names under the Properties tabs were tried and reverted, because the whole strip drew blank on iPad. Likely cause: named tabs are much wider than the strip and are pushed off its left side. Not confirmed by running it. See audit section C.

### Test baseline

- `python3 -m unittest discover -s build_files/ios/tests` with Python 3.13.17
- 500 run, 500 passed, 0 failed, 0 errors, 89.9 seconds
- Failing tests: none

### Open problems

High
- A1: iPad toolbar defaults also apply on desktop platforms (`#ifdef` should be `#if`).
- A2: the layers panel reopens in the middle of the screen in several workspaces.
- A3: hiding the panel closes extra Outliner and Properties editors for good.

Medium
- A4: hiding the panel loses its settings.
- A5: the startup move covers only the visible workspace.
- A6: the startup move may be skipped by timing (suspected).
- A7: the sidebar can cover the whole 3D view in portrait (calculated).
- A8: rotation changes the panel's width.
- A9: the corner tap area overlaps the tool's name.
- A10: toolbar side and width do not apply to saved files.
- A11: no tests cover the new iPad interface code.

Low
- A12: some tools now take two taps.
- A13: a tool group can show the wrong tool after a mode change.
- A14: some short tool names are unclear.
- A15: panel errors are not handled.
- A16: the panel width comment is wrong about points.
- A17: the Move group exists only in the 3D view.

### Waiting on Mani

The five decisions at the end of `audit.md`, and the next step file.

## 2026-12-30: step 2, layers panel and platform guard

Plan approved by Mani with five changes, all included below. Nothing here has been run on an iPad or in the simulator, and the app has not been built.

### What changed and why

| Change | Why | Main files |
|---|---|---|
| `#ifdef OS_IOS` is now `#if OS_IOS` | The iPad toolbar defaults also applied on desktop (A1) | `blenloader/intern/versioning_defaults_ios.hh` |
| Showing the panel squeezes the whole workspace to the right and uses the full left edge. Hiding undoes exactly that. | It reopened in the middle of the screen (A2) | `blenkernel/BKE_layers_panel_ios.hh` (rules), `editors/screen/screen_layers_panel_ios.cc` (operator) |
| Panel areas carry a mark (`AREA_FLAG_IOS_PANEL`, the cleared bit 6), and must also still show an Outliner or Properties editor | Hiding closed every Outliner and Properties editor (A3) | `makesdna/DNA_screen_types.h` |
| Hidden editors are kept whole in the largest 3D view's list of stored editors, marked `SPACE_FLAG_IOS_PANEL_HIDDEN` | Hiding lost tabs, pin, filters and scroll position (A4) | `makesdna/DNA_space_enums.h` |
| Built-in layouts with a 3D view and the usual right-hand column get the panel on the left when they load | Only the visible workspace was moved, by a timer (A5, A6) | `versioning_defaults_ios.hh`, `versioning_defaults.cc` |
| After rotation the panel returns to its normal width, or the width the user dragged, up to 45% of the screen | Rotation changed the width (A8) | `BKE_layers_panel_ios.hh` |
| Portrait: opening the sidebar hides the panel, and opening the panel hides the sidebar | Together they could cover the 3D view (A7) | `screen_layers_panel_ios.cc` |
| Opened files keep the iPad layout. File > New loads the startup layout. A Load UI choice counts for one file only. | Files from other computers replaced the layout | `windowmanager/intern/wm_files_ios.hh`, `blenkernel/intern/blendfile_ios.hh` |
| The operator `screen.ios_layers_panel` is C++, checks for room first, and reports success only when the layout changed | Errors were not handled (A15), width comment was wrong (A16) | `screen_layers_panel_ios.cc`, `space_layers_ios.py` (buttons only) |
| Rotate and Scale keep Blender's names | Decided by Mani (part of A14) | `space_toolsystem_ios.py` |

Small hooks into those files: `area.cc`, `screen_edit.cc`, `screen_ops.cc`, `blendfile.cc`, `wm_files.cc`, `DNA_userdef_types.h`, and the `CMakeLists.txt` of `blenkernel`, `windowmanager` and `editors/screen`.

### Rules worth knowing

- Hidden editors have one owner per screen. Splitting that 3D view, or duplicating it into a new window, strips them from the copy. Duplicating a workspace keeps its own copy. Closing that 3D view hands them to the largest other 3D view.
- "Back to previous editor", changing editor type, and Clean Up Space Data skip hidden editors. Python's `area.spaces` still lists them.
- Panel state (visible, width, split) is a custom property group on the screen, `ios_layers_panel`, saved with the layout.
- Load UI in the preferences is switched off once. `USER_FLAG_IOS_LOAD_UI_DEFAULT` (cleared bit 4) records that. Turning it on again and saving preferences keeps it on.
- No RNA properties were added, and the generated DNA files are byte-identical to the ones in the device build.

### Tests

- New: `test_ios_platform_guard.py`, `test_ios_tool_names.py`, `test_layers_panel_runtime.py`, `test_layers_panel_ui.py`, `test_ios_load_ui_runtime.py`, with `layers_panel_runtime.cc` and `ios_load_ui_runtime.cc`.
- Seen failing first: the platform guard and the Rotate and Scale names. The other tests cover new code and were not run against the old version.
- The runtime tests compile the real rules and run them on the Mac over the built-in layouts, in portrait and landscape. The code that needs a running window (operator, screen refresh, region hooks) is only compiled, and its hooks are checked by reading the source.
- The button tests load all of `bl_ui` through `bl_ui/__init__.py`, with a stand-in for `bpy`.
- Full suite: 516 run, 516 passed, 0 failed, 30.5 seconds. The new files were then reformatted, and the `test_ios_*` and `test_layers_panel*` tests passed again.
- Every changed C++ file compiles alone for iPad and for desktop, without warnings. Nothing was linked.

### Audit items

- Closed after the iPad test: A2, A4, A5, A6, A7, A8.
- Code done, not confirmed on iPad: A3 (needs Scripting's extra Outliner), A15 (error cases cannot be tapped easily).
- Closed without an iPad test: A16 (a comment).
- Closed: A1. A11 for the panel, the guard and the tool names. The corner tap and tool grouping still have no tests.
- Partly: A10 (opened files now keep the iPad toolbar; a file opened with Load UI on still brings its own), A14 (Rotate and Scale only).
- Still open: A9, A12, A13, A17, and the settings grid (audit section C).

### Known limits

- A startup file saved earlier keeps its own arrangement. Its Outliner and Properties are not marked as the panel, so the button adds a panel beside them. Load Factory Settings gives the new layout.
- "2D Full Canvas" starts with the panel hidden. Rendering, Compositing and Video Editing are unchanged.
- The Properties search text is lost when the app closes. The panel's setup is lost if its 3D view is closed and no other exists on that screen.
- If the panel was rearranged so that it is no longer one column, hiding it closes its areas the usual Blender way, and showing it again puts it back at the left.

### Open desktop issue

- `source/blender/blenkernel/intern/appdir.cc:142` uses `defined(OS_IOS)`, which is always true. On a Mac the default folder is therefore Documents instead of the home folder. Left as it is, by Mani's decision. The guard test allows this one use.

### iPad test, 2026-12-30

Mani tested this step on the iPad and everything checked passed:
- Panel on the full left edge at launch.
- Hide and show five times, and with the arrow, keeping the tab and scroll position.
- Rotating back and forth.
- Panel and sidebar swapping in portrait.
- Panel on the left in UV Editing, Shading and Animation, also after hide and show.
- An opened file keeps the iPad layout, and File > New > General loads a fresh one.

### Not confirmed on iPad

Not asked to test: dragging the panel's width, dragging the sidebar open, Load UI ticked, Open Recent, the Files app, Scripting's extra Outliner, and Geometry Nodes.

## 2026-12-30: step 3, settings tab grid

Built and tested on the iPad by Mani on 2026-12-30, results at the end of this entry. Audit option 1: the existing tab region is placed across the top and drawn as a grid.

### What changed and why

- **Grid.** On iPad the Properties tabs are tiles, four across, with the icon above the name. The settings below use the full width. The tabs come from the same live list as before, so the order, the names and the Data icon follow the selection.
- **Placement.** `area.cc` places the tab region at the top while positioning regions. The side and size saved in the region are put back, so files stay the same for a desktop.
- **Height.** A layout step before drawing works out the rows for the current selection. When the height changes, the regions are placed again and the settings are laid out in the same redraw. It compares with the last placed height, so it cannot keep refreshing.
- **Tap and swipe.** A tile acts when the finger lifts. Moving more than about 12 points makes it a swipe, which scrolls and never opens a tab. Tabs acted on touch-down before, so a swipe would have opened one.
- **Visible tabs menu.** The last tile, "Visibility" with an eye icon, opens `PROPERTIES_PT_visibility`. It is there even when all tabs are hidden.
- **Too narrow or too short.** The column of icons is used, drawn by the same code as before.

### Files

- New: `editors/space_buttons/buttons_tabs_grid_ios.hh` (rules), `buttons_tabs_ios.cc`, `editors/interface/interface_tabs_ios.{hh,cc}`, `editors/include/UI_tabs_ios.hh`, `editors/include/ED_buttons_ios.hh`.
- Small iPad hooks: `area.cc`, `space_buttons.cc`, `buttons_intern.hh`, `interface_handlers.cc`, `interface_widgets.cc`, `interface_intern.hh`, and two `CMakeLists.txt`.
- No Python, RNA or DNA changes, so no generated files change. `interface_intern.hh` is used by all interface files, so those recompile.

### Rules worth knowing

- Tiles are 42 units high (about 52 points) and 3.2 units apart (about 4 points) at the default Resolution Scale. A smaller scale makes them smaller.
- One text size is used for all tiles: 0.85 of normal, or less if the longest name needs it. Measured in Blender's font, "Bone Constraints" needs 0.80 in 11-inch portrait.
- The longest name is taken from all 21 tabs, not only the visible ones. Selecting something else therefore never switches between grid and column.
- The column is used when names would need less than 0.72. Going back to the grid needs 0.75.
- The grid scrolls when it needs more than 55% of the editor's height. It is then at most 50%, with part of the next row showing.
- "Compositor" is the only shortened name. Its tooltip is given the full name.
- Redrawing resets the selected flag of a pressed tile. Don't use that flag to decide whether a tap counts.

### Tests

- New: `test_tabs_grid_runtime.py` with `tabs_grid_runtime.cc`, and `test_tabs_grid_ui.py`.
- The runtime test runs the real rules for 0, 1, 4, 5, 14, 15 and 21 tabs, in portrait and landscape sizes, with separators and search numbers, and while the panel gets narrower, shorter and larger again.
- The same cases run with `-fsanitize=address,undefined`. One alignment check is left out for one existing file, `guardedalloc/intern/memory_usage.cc`, which fails it on macOS without this change being involved.
- `test_tabs_grid_ui.py` only reads the source to check the hooks.
- `bl_ui` still loads through `bl_ui/__init__.py` (existing test). No Python changed in this step.
- Full suite: 533 run, 533 passed, 0 failed, 33.3 seconds.
- Changed C++ files and others that use the changed headers, 14 in all, compile for iPad and desktop without warnings. The functions the two new iPad files need were found in the existing iPad build's libraries or in these files, apart from system ones. Nothing was linked.
- **Blender's own drawing was not rendered.** That needs the full interface and graphics code, so a full app build. A picture was made from the computed tile positions instead. It shows sizes and spacing, not that Blender draws them.

### Audit items

- Closed after the iPad test: section C, settings grid.
- A11: the grid rules have tests. Drawing and touch do not.
- Still open: A9, A12, A13, A17, and the open parts of A3, A10, A14 and A15.

### Known limits

- A swipe that starts on the "Visibility" tile opens its menu, because menus open on touch-down.
- "Flip" in the right-click menu of the tabs has no visible effect while the grid is shown. It still sets the side of the column.
- A language with a very long tab name can get the column at normal width.
- By calculation, an 11-inch panel narrower than about 340 points gets the column, and so does an iPad mini in portrait at its normal width.

### iPad test, 2026-12-30

Mani tested this step on the iPad and everything checked passed:
- The grid at launch.
- Tapping tabs, and tabs following the selected object.
- Rotation.
- The narrow column and back.
- Dimming while searching "bevel".
- Hiding a tab and restoring it.

### Not confirmed on iPad

- Swiping a grid that scrolls.

### Open problem (closed in step 4)

- The "Visibility" tile's menu opens far below the tile, near the bottom of the screen, and its last entries are cut off behind a scroll arrow. It should open right next to the tile and stay on screen. Fixed in step 4, Part C. Confirmed on the iPad in both orientations on 2026-12-30.

## 2026-12-30: step 4, layers list, colors and Visibility menu

Plan for Part A approved by Mani with seven additions, all included below. Built and tested on the iPad by Mani on 2026-12-30, results at the end of this entry.

### Correction to the step file

The step file says a long press opens an item's menu. In this app that is a **two-finger hold** (0.30 seconds). There is no one-finger long press. Renaming is a double tap, or a triple tap in finger-cursor mode. Neither gesture was changed.

### Part A: the list

| Change | Main files |
|---|---|
| Rows are 36 units high, about 44 points, and never less than 40 points. Drawing, tapping, box select, dragging, scrolling and total height use one value, `OL_ROW_HEIGHT`. All Outliners on iPad have it | `space_outliner/outliner_rows_ios.hh` (rules), `outliner_intern.hh`, and the draw, utils, tree, select, dragdrop and edit files |
| Columns are about 37 points wide. With many columns they shrink, at most to the desktop width, so the name keeps its room | `outliner_column_width` in `outliner_utils.cc` |
| The active row is solid blue with white name and icon and rounder corners. Other selected rows are dark blue | `outliner_draw.cc`, `outliner_rows_draw_ios.{hh,cc}` |
| Three-dot button on the active row, if that item has a menu. It acts on its own row, not on what is under the finger | `outliner_rows_draw_ios.cc`, `outliner_tools.cc` |
| Header rows: title and buttons, then search, then the controls of some modes. A short editor gets one row with everything in it, which scrolls sideways | `outliner_header_ios.cc`, `include/ED_outliner_ios.hh`, hook in `area.cc` |
| Menus: Layers, Filter, More, and Rename at the top of item menus | `scripts/startup/bl_ui/space_outliner_ios.py`, hooks in `space_outliner.py` |
| Bold header title | `interface_header_ios.cc`, `include/UI_header_ios.hh`, hook in `interface_widgets.cc` |

Rules worth knowing:
- The header needs room for its rows and three list rows. Going back from one row to more needs 12 units extra, so it cannot flicker at the limit.
- No new region and no new saved data, so existing layouts and files get the header and stay normal on desktop.
- The header's menus now know the selected items. Before, that worked only inside the list.
- Icons, the circle behind an icon, and the search field of a pop-up keep the usual height. `test_outliner_rows_runtime.py` lists each of these with its reason, and fails on any other use of `UI_UNIT_Y` in the Outliner.
- `_has_mode_controls` (Python) and `has_mode_controls` (C++) must list the same display modes. A test checks that.

Moved options, old place to new place:
- Editor type menu: front of the header, to More > Change Editor. Only for the panel's Outliner.
- Display mode: icon at the front, to the title, "Layers" for View Layer.
- Search: middle of the first row, to the second row.
- Override view mode, sync selection for the sequencer, filter by ID type, Purge, and the keying set tools with the Edit menu: first row, to a third row.
- Filter, sub-panels "Search", "Filter" and "Object Contents": now headings and lists in one menu.
- New Collection and Paste Data-Blocks, the View menu, asset and library override entries, and Area: still in the menu of the empty space below the list, and now also in More.

Differences from the mockup, agreed in the plan: checkboxes instead of On/Off pills, the filter menu opens under its button, mode descriptions are a gray line below the name, and child icons, hierarchy lines and mode icons stay.

### Part B: colors

- The colors are in `blenkernel/BKE_theme_ios.hh`, applied on top of Blender's default theme in `blendfile.cc` and `resources.cc` (Reset). `userdef_default_theme.c` is unchanged.
- **Once for saved preferences.** Only if every color still equals Blender's default and no preset was chosen. `USER_FLAG_IOS_THEME` (cleared bit 6, see `versioning_userdef.cc`) records it.
- **Presets.** "Blender Dark" is an empty file: choosing it only resets the theme. On iPad, presets therefore reset to Blender's own colors first (`use_blender_colors`, a hidden option of the reset operator). The Reset button gives the iPad colors.
- Buttons on panels have the lighter edge `#5a5e68`. Tiles and tool buttons are always on the darkest shade and have `#3d4047`.
- Corners: about 10 points on tiles, tool buttons and menus, about 7 on buttons and fields.
- Shades not in the table: selected rows `#24365e`, name of a selected object `#f58a35` (lighter orange, needed for contrast), and lights, cameras and empties in the 3D view `#8b909b` (black would be hard to see).
- The toolbar and sidebar were see-through and are now solid.
- Grid lines in the graph, dope sheet, nonlinear animation, sequencer, image, node and clip editors are lighter than their background now. They were darker, and would have disappeared.

### Part C: Visibility menu

- **Cause of the cut-off entries: found.** A menu opens above or below its button and is never moved to fit, only cut off. This menu is about 564 points tall. Running Blender's own placement code outside the app with that size cut it off for half of all tile heights on an 11-inch iPad in landscape, and for few in portrait.
- **Cause of the gap: likely, not confirmed.** In the same runs the menu always opened touching the tile, also with a scrolled grid. An open menu keeps its place, though, while hiding tabs in it makes the grid shorter and moves the tile up.
- **Change.** The menu opens beside the tile instead of above or below, and is moved to fit on screen (`interface_popup_fit_ios.hh`, `interface_region_popup.cc`, `interface_tabs_ios.cc`). Only for this tile.

### Tests

- New: `test_outliner_rows_runtime.py`, `test_theme_ios_runtime.py` (each with a `.cc` file), and `test_outliner_ui.py`.
- Tapping: Blender's own function that finds the row is run on a list of 1,400 visible rows, at both edges and the middle of each row.
- The runtime tests also run with `-fsanitize=address,undefined`.
- Options: the desktop and iPad header and menus are drawn for every display mode with a stand-in for `bpy`, with and without a selection, in one row and in several. Both must hold the same options and commands. The desktop version differs from the file before this step only in lines that do nothing there.
- Seen failing: the comparison, after removing one of four entries at a time, and the tap test, after a deliberate mistake in the row height.
- Full suite: 559 run, 559 passed, 0 failed (baseline 533, 26 new).
- Every changed C++ file, and four others that use the changed headers, compile for iPad and desktop without warnings. The functions the three new iPad files need were found in the existing iPad build's libraries or in these files, apart from system ones. Nothing was linked.
- Not tested without an iPad: how it looks, touch, the three-dot button's tap, and scrolling speed.

### Known limits

- Black wireframes of unselected objects are harder to see on the darker 3D view. Their color was not changed, because it is also used on top of light surfaces.
- A preset chosen by hand before this step, including "Blender Dark", is kept. Preferences > Themes > Reset gives the iPad colors.
- The filter menu is long. In landscape it may need scrolling.

### iPad test, 2026-12-30

Mani tested this step on the iPad and reported "all good":
- The new colors.
- Tapping rows in a long list.
- The three-dot menu and rename.
- Dragging between collections.
- The eye and camera.
- Every view in the Layers menu.
- Search and filter.
- The Visibility menu in both orientations.
- Wireframe view.

### Not confirmed on iPad

Not asked to test: the very short header, choosing Blender Dark and restarting, and several eyes in one drag.

## 2026-12-30: step 5, top bar, menus and text

Plan approved by Mani with seven additions, all included below. Built in the approved order: text, dropdowns, bar, with the full suite after each. **Not built for the iPad and not tested on it yet.**

### Part A: one icon bar

| Change | Main files |
|---|---|
| One bar, about 60 points high: Layers, then 18 icons in four groups with thin lines. Icons are at least 43 and at most 72 points wide. In a narrower bar they scroll sideways | `include/UI_icon_bar_ios.hh` (rule), `interface_icon_bar_ios.{hh,cc}`, `screen/screen_icon_bar_ios.cc`, `include/ED_icon_bar_ios.hh` |
| What is in the bar, its menus, and what moved into pop-overs | `scripts/startup/bl_ui/space_topbar_ios.py`, hooks in `space_topbar.py`, `space_view3d.py`, `space_layers_ios.py` |
| List of workspaces in a menu, in the order of the desktop's tabs | `space_topbar/topbar_workspaces_ios.{hh,cc}` |
| Hooks: heights and hidden rows, touches, undo, outline | `area.cc`, `screen_edit.cc`, `space_topbar.cc`, `space_view3d.cc`, `view3d_draw.cc`, `ed_undo.cc`, `wm_event_system.cc` |

Which 3D view it works on:
- The one touched last. A blue line is around it if there is more than one. In quad view, a quarter counts as a view of its own.
- Menus and pop-overs remember their view by a number that is never used again (`BKE_region_id_ios.hh`, `BKE_view_target_ios.hh`). It is looked up right before every step of an action. **If it is gone, nothing happens.** No other view is ever used instead (`interface_target_ios.{hh,cc}`, `interface_handlers.cc`).
- The old place is only restored if it still exists.
- Actions that go on after the menu closes start in the view, never in the bar.

Moved options, old place to new place:
- Project menu: top bar, to File > Project Settings.
- Window and Help: to "Window and Help".
- Workspace tabs, add and edit workspace: to "Workspace and Scene". Renaming the open workspace: "Workspace and Scene" > "Scene and View Layer".
- Scene and view layer: to "Workspace and Scene" > "Scene and View Layer".
- Back to Previous: in place of the Layers button while an editor is maximized.
- Messages and running jobs, when the status bar is hidden: right end of the bar.
- Editor type: front of the 3D view's header, to View > Change Editor.
- Mode, View, Select, Add: own icons, dimmed where a mode has none.
- Object, Mesh, Vertex, Edge, Face, UV and the like, asset menus, add-on menus: the Object icon.
- Orientation and pivot point: one pop-over.
- The switches for snapping, proportional editing, overlays, gizmos and X-ray, the shading types, pause render, object types, and the overlays of a mode: top of the pop-over with their options. Two taps instead of one.
- Vertex/edge/face, masks, selection modes, color attributes, vertex groups, texture slots, automasking, Grease Pencil layers, placement, plane and guides, and add-on buttons of the header: start of the 3D view's second row. Still one tap.
- If an add-on adds to the top bar's own menus, that is at the end of the Blender menu.

Rules worth knowing:
- The 3D view's header is there, but not shown (its `poll` fails). Its saved size and visibility don't change, so files stay normal on desktop. Child windows, and an editor that fills the whole screen, have the normal header.
- The second row stays when View > Tool Header is off. Then only the tool settings are hidden.
- `_ICONS` in Python must have the order of `UI_icons_ios.hh`. A test checks that.
- A new menu or pop-over that the bar opens for the 3D view needs `context_pointer_set("ios_target_area", …)`.

Actions and the finger's position:
- **Wait for a tap in the 3D view:** Extrude to Cursor, Rip and Extend Vertices, Transfer Mode, sampling a color, weight or group, weight gradients, lasso and polyline selecting, hiding, masking and trimming, expand, changing or extracting a face set, mask by color, mesh filters, Set Pivot Position, Dolly View.
- **Start at once, moving from the finger's last position, brought inside the view:** Move, Rotate, Scale and all other transforms, duplicate and extrude, bevel, inset, edge and vertex slide, color filter, pose tools, fly and walk.
- **Start at once, then point or draw in the view:** Loop Cut and Slide, knife, bisect, Point to Target, box, circle and line actions, polyline trim, and the borders for clipping, rendering and zooming.
- **Use the position only to place something:** adding a collection instance or an image.

### Part B: dropdowns

- Touch rows of 44 points, icons, separators, blue for the row that is on, red for actions that delete. Submenus open in place with a Back row, pop-overs have a title. Files: `interface_dropdown_ios.{hh,cc}`, `interface_dropdown_button_ios.hh`, `interface_dropdown_icons_ios.hh`, 222 new icons in `release/ios/icons_svg/`.
- Shortcuts are hidden without a hardware keyboard (`GHOST_IOSModifierBelt.mm`).
- Turning the iPad closes open menus. The first time a finger is lifted after a menu opened never picks a row.
- 478 rows have no icon because none was a good match: `step-05-rows-without-icon.md`.

### Part C: text

- One size for normal text, bold titles, the settings tab's name above its settings. Rules in `interface_text_ios.{hh,cc}`.
- Different on purpose: names on tab tiles can go down to about 10.9 points or less in portrait ("Bone Constraints"), node editor text scales with the zoom, the text editor and console keep their fixed-width font, text boxes with several lines stay at 14, and the Tool tab has no name above its settings.

### Tests

- New for the bar: `test_topbar_inventory.py`, `test_view_target_runtime.py`, `test_icon_bar_runtime.py`, `test_icon_bar_ui.py`.
- Inventory: every entry of the desktop's top bar and 3D view header is looked for on the iPad, for 38 combinations of mode and object type, with every condition on and off. Without a bar, the 3D view must equal the desktop's.
- Target rule: view closed while the menu is open, screen changed, file loaded, quad view, two views, two windows.
- Back rows: three levels deep, closing from any level, turning with a submenu open.
- Seen failing: the inventory, after removing pause render, Change Editor and the mode buttons one at a time.
- Runtime tests also run with `-fsanitize=address,undefined`. The one for the target rule leaves out the alignment check, because Blender's own memory code fails it.
- Full suite: 618 run, 618 passed (559 before this step, 569 after text, 583 after dropdowns).
- The changed C++ files compile for iPad and desktop without warnings. The Blender functions that the main changed files need were found in the existing iPad build's libraries or in the new files. Nothing was linked.
- Not tested without an iPad: how it looks, touch, speed, and Blender's real Python with these files.

### Known limits

- The bar is about as high as the two rows it replaces (60 instead of about 64 points), so the 3D view gets only about 4 points. All other editors that touch the bar get about 28 points less.
- Simulator tests that tap at fixed places near the top, such as `BANNER` in `simulator_quick_setup.py`, may need new positions. Not checked.
- The names in "Workspace and Scene" can't be double-tapped to rename, or dragged. Renaming and ordering are in the menus.

### iPad test, 2026-12-30

Mani built step 5 and tested it on the iPad in portrait.

- OK: every bar icon opens its menu or does its action, scrolling a long menu, tapping outside closes, turning the iPad with a menu open, text style.
- Broken: all new icons are a red "missing icon" mark, a tall menu covers the bar and the icon that opened it, and the app freezes after scrolling long menus. See step 6.

### Not confirmed on iPad

Back rows, two 3D views, the mode buttons in the second row.

## Step 6: menu fixes (2026-12-30)

Built and tested on the iPad by Mani together with step 7, results at the end of step 7.

### Freeze (part 4)

- Cause: a menu from the bar remembers the 3D view as the place it belongs to. Pressing a row, moving a slider or opening a submenu made `button_activate_state` (`interface_handlers.cc`) add a second event handler for that 3D view. It came first, found no active button there, and still answered "handled" to every event, so nothing in the app got any. A plain tap on an ordinary row was enough, scrolling wasn't needed.
- Fix: no second handler for a menu that already has one (`menu_has_handler_ios` in `interface_target_ios.cc`).
- Reproduced with Blender's real event code in `test_menu_events_ios_runtime.py`: fails with the old code, passes now. Menus without a 3D view as target never froze.

### Dragging (part 3)

- A drag from any row scrolls and uses nothing. Before, ordinary rows used the drag themselves.
- A drag over the bar no longer opens another menu. Pop-overs no longer scroll by themselves after a tap near an end. Checkboxes and choices in pop-overs act when the finger is lifted.
- Left as Blender does it: a section title in a pop-over opens or closes when pressed, and dragging from it toggles the other titles.

### Scroll arrow (part 4a, done together with step 7)

- Cause: step 5 turned off the timer that scrolls while the pointer is at the end of a menu, and part 3 did the same for pop-overs. Rows below the arrow can't be hit, so a tap there did nothing.
- A tap scrolls by what is visible, less one row. Holding it for 0.4 seconds keeps scrolling at 500 points per second until the finger is lifted or the end is reached. Works at both ends, in menus, submenus and pop-overs.
- Only a finger that is put down on the arrow starts it. One that arrives there by dragging doesn't. Dragging away from the arrow scrolls as from any row.
- The arrow is drawn about 17 points high but can be hit up to 30 points from the end, where a row is partly covered by it. Rows that can be seen as a whole are still used by a tap.
- Files: `interface_dropdown_ios.{hh,cc}`, `interface_dropdown_button_ios.hh`, one more call in `interface_handlers.cc`.
- Test `arrow` in `test_menu_events_ios_runtime.py` uses Blender's real event code and fails with the old code. `no_arrow` checks the first and last row of a menu that fits.

### Position (part 2)

- From the bar: always starts at the bar's bottom edge, ends at the bottom margin at the latest, the rest scrolls. Submenus stay below the bar at every level.
- From other buttons: below if it fits, else on the side with the most room, never higher than that side. A menu that opens beside its button stays beside it.
- A pop-over keeps its side when something in it changes. Below its button it gets longer or shorter at the bottom. Above its button it keeps its size, because growing would move what was just touched or cover the button: the rest scrolls.
- Not changed: tool groups, menus of tab tiles, context menus at the finger, pie menus, dialogs.
- Rule: `popup_range_ios` and `popup_place_in_range_ios` in `interface_popup_fit_ios.hh`, used by `dropdown_place_ios`. The part of the screen is chosen when a menu opens and kept in its handle (`range_ios`).
- Tests `place_bar`, `place_button` and `place_finger` use Blender's real position code: 820x1180 and 1180x820 points, 1 to 80 rows, first, middle and last icon, three levels, buttons at every height. The first two fail with the old rule.

### Icons (parts 1 and 5)

- Part 1: `init_internal_icons` and `svg_icon_bitmap` (`interface_icons.cc`) stopped at Blender's last SVG icon, before those of the iPad. `icon_is_ios` in `interface_icons_ios.hh` adds them. Other code that compares icon numbers uses the end of the whole list, which was right. `test_icons_ios_runtime.py` runs the real table, loop and CMake rule: all 222 fail with the old code.
- Part 5: every row of the menus named in step 6, and of the menus they open, has an icon. `test_menu_row_icons_ios.py` opens them in every mode. 30 new icons in `release/ios/icons_svg/`, 252 in all. Each was drawn once with the SVG reader that Blender uses.
- An icon can now also belong to an operator or menu instead of a name, for rows whose name is made by the user or means something else elsewhere, see `interface_dropdown_icons_ios.hh`.
- New SVG files are found when CMake runs. `interface/CMakeLists.txt` changed, so the next build does that by itself.
- Without an icon: rows of the user's own assets, rows of add-ons that don't come with Blender, and 199 rows in other menus (`step-05-rows-without-icon.md`).

### Changed folders

`source/blender/editors/interface/`, `source/blender/editors/include/`, `release/ios/icons_svg/`, `build_files/ios/tests/`, `docs/ipad-ui/`.

### Tests

- Full suite: 645 run, 645 passed (618 before this step).
- The changed C++ files compile for iPad and desktop without warnings. Nothing was linked, and no iPad build was made.
- Not tested without an iPad: how it looks and feels, and that the freeze is gone there.

## Step 7: Material tab freeze (2026-12-30)

Built and tested on the iPad by Mani, results at the end of this entry. **Why the GPU stops with an error is still unknown.** The log of part 2 is there to find out.

### Cause

- From the hang log: the thumbnail job holds the draw lock and waits in `MTLWorkInFlight::begin_work()` for a signal of the GPU. The main thread waits for that lock.
- On the Mac, a command buffer (a package of work for the GPU) that ends with an error never gives its signal, and the wait goes on forever. The same happens on the iPad if the GPU starts again or refuses work in the background. That this is what happened on Mani's iPad is likely, not proven.
- Found with the test: after two errors, Metal refused everything else from the same command queue, for as long as it was watched. Blender has one queue for everything, so the screen would have stayed frozen even with the lock free. Seen on the Mac, not known for the iPad.

### Part 1: no endless wait

- The signal is now also given when a command buffer is finished with an error, never before it is finished (`mtl_signal_when_finished_ios`). `mtl_work_in_flight.mm` itself didn't have to change.
- The GPU's own waits for a fence (`MTLFence`) had the same problem and use the same fix.
- A refused queue is replaced by a new one (`mtl_queue_ios`), for drawing and for showing the frame.
- Checked, no change needed: the other waits in `gpu/metal/` end on an error too, because Metal reports every command buffer as finished. `GHOST_ContextIOS.mm` has no wait that could be endless.
- A render with EEVEE, Workbench or Grease Pencil that fails stops, shows "The GPU stopped with an error, not finished", isn't saved, and ends an animation. A viewport render reports it too.

### Part 2: log

- Each kind of error is written once per start of the app: code, description, and which part of the drawing failed if Metal knows. Also date, iPad model and iPadOS version.
- On the iPad: Files app, On My iPad, Blender, "Blender GPU errors.txt". Hold the file, then Share. The file only exists after an error.
- Metal needs extra work to name the part. The screen only gets that after the first error, thumbnails and renders always.

### Part 3: thumbnails

- A material that can't be rendered shows a dot in its viewport color and isn't tried again until the app restarts. It isn't saved in the file as its thumbnail.
- The large Preview shows "The preview could not be rendered. Close and open this panel to try again."

### Limits

- Each material that fails can hold up the screen once, until the GPU gives up.
- A thumbnail that fails because the app went to the background also stays a dot until the restart.
- The large Preview isn't tried again when the material is changed, only when the panel is opened again.
- What the GPU lost in an error, such as a texture, isn't made again. Something may look wrong until it is drawn again.
- Cycles has its own code for Metal, which wasn't looked at.

### Tests

- `test_gpu_failure_ios_runtime.py`: a real GPU, real errors, and Blender's own functions for the wait, the signal, the fence and the render loop. With the old code it waits forever at the fourth sample, like in the hang log. Now the wait ends, the lock is free and the next frame draws. Also: the wait never ends before the work is finished.
- `test_preview_failed_ios_runtime.py`: the dot, the message, trying again, saving, and that desktop files only changed inside `#if OS_IOS`.
- Not tested together: the material list itself with a failed thumbnail. Its rules and the drawing of the dot are tested, the list needs the app.
- Full suite: 661 run, 661 passed. The changed C++ files compile for iPad and desktop without warnings. Nothing was linked, and no iPad build was made.

### Changed folders, steps 6 and 7 together

- `source/blender/editors/interface/`, `source/blender/editors/include/`, `source/blender/editors/render/`
- `source/blender/gpu/`, `source/blender/gpu/metal/`
- `source/blender/draw/`, `source/blender/draw/intern/`, `source/blender/draw/engines/eevee/`
- `source/blender/blenkernel/`, `source/blender/blenkernel/intern/`
- `release/ios/icons_svg/`, `build_files/ios/tests/`, `docs/ipad-ui/`

New files that the build needs: `interface_icons_ios.hh`, `ED_preview_ios.hh`, `render_preview_ios.{hh,cc}`, `render_preview_failed_ios.hh`, `GPU_failure_ios.hh`, `mtl_failure_ios.{hh,mm}`, `draw_render_ios.hh`, `BKE_preview_image_ios.hh`, 30 icons.

### iPad test of steps 6 and 7, 2026-12-30

Mani built both steps and tested them on the iPad in portrait: "everything works pretty smoothly", and the menus are good.

- Seen in the screenshot: all icons, the Object menu below the bar, and the Material tab open with a plain dot.
- The dot may mean that the thumbnail failed. Mani has not said if there is a "Blender GPU errors.txt".

### Not confirmed on iPad

The large Preview, Render Image, two 3D views, and landscape.

## Step 8: Character Mode, smaller toolbar, tool list (2026-12-30)

Plan approved by Mani with five additions. All parts are built in the code. No iPad build was made.

### Part A: Character Mode

- The first row of the Workspace and Scene menu, with an On/Off pill. It is a setting of the app (`BlenderIOSCharacterMode`), never in a file, and off by default.
- The saved corners of the layout never change. The timeline is only placed nowhere, and its neighbor is shown over its space. Off gives back the exact layout.
- A timeline that is opened by hand stays until the mode is turned off and on, a file is opened, or the app restarts. A timeline that is alone, maximized or without a fitting neighbor also stays.
- Lines and outlines go around what is shown (`totrct`). A hidden timeline is skipped, and so is a border that is covered.
- Splitting, joining, closing, docking and moving borders use what is shown, then translate it to the saved corners. If the editor above the timeline is closed, a neighbor or the timeline's own space fills the gap.
- In a layout where the closed editor has only the timeline as a neighbor over its full width, the timeline is taller when the mode is turned off. The geometry allows nothing else.

### Part B: toolbar

- 72 points wide, buttons 64 x 60, icons 24, names 11. Long names use two lines, then smaller text. The bar is as high as its buttons. If it doesn't fit, it ends 8 points above the bottom of the view and scrolls.
- **Width:** the saved width isn't changed. Wider toolbars are only shown narrow. Only dragging the edge on the iPad saves a width, marked by `sizey == WIDTH_IS_CHOSEN` (-7272). Blender doesn't read the height of a toolbar from there, and a computer writes the real height over it. So a chosen width is shown narrow again after the file was open on a computer.
- **Duplicate, Mirror, Delete:** `view3d_tool_actions_ios.cc` has what each mode uses, `space_toolsystem_ios.py` which buttons there are. Both tables have to match, a test checks that.
- **Waiting for the drag:** a handler in every window, not a modal operator, since Blender doesn't save automatically while one runs. A press in the view is held. A drag starts the move from there. A tap is sent again as press and release. Any other tap or key, saving and another mode end the waiting.
- `MESH_OT_duplicate` has no undo step. Without one, a single Undo would take back the move and the copy. The button adds it.

### Part C: the list beside the toolbar

- 78 points wide, with the same buttons as the toolbar. The tick is small in the top right corner, and which tool is marked is as before.
- **See-through strip, cause found:** drawing an icon first draws the button that is waiting behind it. The tick did that while blending was off, so the see-through edge of the blue button replaced the black of the list. Only the marked button has a tick, so only that one had the strip. Fixed in `dropdown_tick_draw_ios`, also for the ticks of other menus.

### Rules worth knowing

- Before a direct call of `icon_draw_ex`, use `GPU_blend(GPU_BLEND_ALPHA)`. A test checks this for the iPad's files in `editors/interface`.
- Before drawing a shape directly on a button, call `widgetbase_draw_cache_flush`, or the button is drawn over it.

### Tests

- `test_character_mode_runtime.py`: Blender's own layout code in every built-in workspace, portrait and landscape: on and off, split, join, close, swap, move, all in random order with the layers panel, two windows, lines and outlines, files, and the switch after a restart.
- `test_toolbar_ios.py`: length for every mode in 820x1180 and 1180x820, points beside and below the bar, names with the real font, the width, the buttons per mode, their undo steps.
- `test_tool_actions_ios_runtime.py`: the real code of Duplicate with queues of touches.
- `test_menu_tick_drawing_ios.py`: the strip. It fails with the old code.
- Changed: `text_ios_runtime.cc` (names of tools are 11 points), `test_ios_tool_names.py` (stand-in for `bpy`).
- Full suite: 685 run, 685 passed. All changed C++ files compile for iPad and desktop without warnings. Nothing was linked.
- After the memory fix below: 696 run, 696 passed. The 11 new ones are the sanitizer runs.
- Only compiled, not run: dimming without a selection, what Mirror and Delete do, the drawing of the bar and the pill, and how high Blender makes the buttons. These need the app.

### Memory fix after step 8 (2026-12-31)

Found by Mani with `-fsanitize=address`, before the iPad build: `screen_area_join_ex` read `sa1` after it was freed.

- Cause: Character Mode changes which neighbor takes a closed editor's place. Closing the pieces left over from a join can then split and close others, and that can delete `sa1` itself.
- `screen_edit.cc`, `screen_area_join_ex`: `sa1` is only read if it is still in `screen->areabase`, in both places. The second piece (`side2`) is checked the same way before it is closed, since closing the first could delete it. The tests never made that happen.
- `screen_edit.cc`, `screen_delarea`: deleting an editor now also clears the context's area and `screen->active_region` if they belong to it. Before, both could stay behind, and Blender reads the context's area once more when an operator finishes. This also applies on desktop.
- Checked, no change needed: the timeline loop at the end of `screen_area_join_ex`, `screen_area_join`, `screen_area_close`, the callers in `screen_ops.cc` (close, join, dock, drag out to a new window), and `screen_layers_panel_ios.cc`. After the call they only compare addresses or look the editors up again.
- Limit: the check compares addresses. A new editor could get the address of a deleted one. That is safe to read, but it could be taken for the old one. It did not happen in the tests.
- Tests: `CharacterModeSanitizerTests` and `ToolActionsSanitizerTests` run the same cases with `-fsanitize=address,undefined`. `mixed` failed before the fix. It now also checks the context's area and the active region after each step. The active region check failed before `screen_delarea` was changed. The run stopped there, so the context check was never seen failing on its own. The `split` case runs in four parts at the same time, with the same coverage.
- Changed folders: `source/blender/editors/screen`, `build_files/ios/tests`, `docs/ipad-ui`.

### Changed folders

- `build_files/ios/tests/`, `docs/ipad-ui/`, `release/ios/icons_svg/`, `scripts/startup/bl_ui/`
- `source/blender/blenkernel/`, `source/blender/blenkernel/intern/`, `source/blender/blenloader/intern/`
- `source/blender/editors/include/`, `source/blender/editors/interface/`, `source/blender/editors/interface/regions/`
- `source/blender/editors/screen/`, `source/blender/editors/space_action/`, `source/blender/editors/space_image/`, `source/blender/editors/space_node/`, `source/blender/editors/space_sequencer/`, `source/blender/editors/space_view3d/`

New files that the build needs: `BKE_character_mode_ios.hh`, `character_mode_ios.cc`, `screen_character_mode_ios.{hh,cc}`, `ED_toolbar_ios.hh`, `screen_toolbar_ios.cc`, `interface_tool_ios.cc`, `view3d_tool_actions_ios.{hh,cc}`, `view3d_tool_wait_ios.hh`, `ios_person.svg`.

### Not confirmed on iPad

All of step 8.

## Step 9: finger scrolling and more room

### iPad test of step 8, 2026-12-31 (portrait)

- OK: Character Mode works well, and the toolbar has the right size. A screenshot shows the three new buttons dimmed without a selection, the small tick, and no see-through strip.
- Broken: the list beside the toolbar is still too wide, and a scroll bar covers the right side of the toolbar.
- Not mentioned, so still unconfirmed: Duplicate, Mirror, Delete with undo, Edit Mode, landscape.

### Status

Parts A to F are written, with the five changes from the plan approval, and the two strip bugs below are
fixed. Desktop tests pass (736) and the changed C++ and Objective-C++ files compile for iPad. Nothing was
linked, no iPad build was made, and nothing of step 9 is confirmed on iPad.

### The lowest 20 points: decided

The approved plan also said that nothing tappable sits in the lowest 20 points, where the home indicator is.
That half was not built. Mani decided to leave the lowest 20 points as they are, with no empty strip.

### What was built

- A: the list beside the toolbar is 78 points wide whatever the names are. A test runs the real width code.
- B: the toolbar, object list and settings have no scroll bars. A thin line shows while scrolling.
- C: a finger swipe scrolls these three, goes on after a quick swipe and stops at a touch. Sideways changes
  numbers and sliders. A resting finger drags. GHOST marks finger, taken-away and resting events, and one
  handler (`interface_swipe_ios.cc`) gets every window event before menus, running tools and editors. It
  does nothing over pop-ups or while a tool is running.
- Reordering: dropping a row in the object list keeps the order on screen, moves the row and switches the
  list to "Custom". A file saved as "Alphabetical" or "No Sorting" stays so until a row is dropped.
- D: rows are 36 points; eye, camera, arrow and three-dot areas at least 36 wide (narrower only with many
  extra filter columns, as before).
- E: the bottom bar is hidden by an app setting, so files are not changed. Messages and job progress show in
  a small native strip under the 3D view's header, or over the largest editor. Window and Help > Show Status
  Bar brings the bar back.
- F: the wrench button is off unless Window and Help > On-Screen Keys is ticked. Finger Control and User
  Guide are in that menu. Cancel and Done show in the strip while a tool waits, never during renders or
  other jobs, and not with a hardware keyboard. Done only where Return finishes.
- Help pages in `docs-site` updated. Their videos were not re-recorded and still show the wrench.

### Values that were only in the bottom bar

| Tool | Already in the header | Added |
| --- | --- | --- |
| Loop cut | cuts, smoothness | nothing |
| Bevel | width and its type, segments, profile | affect, outer and inner miter, profile type, intersection, clamp, harden, seam, sharp |
| Inset | thickness, depth | depth mode, outset, boundary, individual |
| Knife | nothing | snap choices, cut through, measure, X-ray, axis, angle constraint and its angle |
| Adding shapes | nothing | fixed aspect, centre pivot, snap |

A narrow header may cut long lines; unchecked on iPad.

### Still needs Shift, Ctrl or Alt with a finger (nothing built)

From Blender's usual keys, not tried on iPad.

| Task | Key | Another way, or an idea |
| --- | --- | --- |
| Sculpt: smooth while brushing | Shift | Pick the Smooth brush. Idea: a hold-to-smooth button. |
| Sculpt: invert the brush | Ctrl | The brush's direction setting. Idea: a toggle beside the brush. |
| Add to a selection by tapping | Shift | Box select set to Extend. Idea: a "keep adding" toggle. |
| Select an edge loop | Alt | Select > Select Loops > Edge Loops. |
| Select the shortest path | Ctrl | Select > Select Linked > Shortest Path. |
| Knife: midpoint or ignore snap | Shift, Ctrl | None without the on-screen keys. Idea: buttons in the strip. |
| Snap or fine control while moving | Ctrl, Shift | The magnet button; type the value afterwards. |
| Bevel and inset choices | letter keys | The box that appears after confirming. |

### Found and fixed while testing

- A Pencil tap on empty space in a scrolling editor did nothing.
- The new bevel header line read a name before it was set, which crashed the test run of the real code.
- The iPad settings file no longer built on a Mac, which one test does.

### Two bugs found in review of the floating strip, fixed

1. The strip hid its own buttons under the finger. A touch on the strip counted as a finger on Blender, so
   the next pass of the main loop saw a touch and took Cancel and Done away. With a message or job shown too,
   the row closed up and the tap ended outside the button. Fix: a touch that lands on the strip is remembered
   until it ends and counts neither as a touch, as a new finger, nor as a second finger.
2. Touches on the strip could reach Blender, because only the close button, file access controls and on-screen
   keys were excluded. Fix: the new `GHOST_IOSStrip_containsView()` excludes the strip from the gesture
   recognizers and the mouse (indirect pointer) handling, and from the window's Pencil handler, which gets
   touches passed up by the message and progress rows. The 6-point gaps between rows are now part of the
   strip. Beside a narrow row, touches still go to the view.

`test_ghost_strip_touches_ios.py` runs the real methods with stand-in views and touches. It failed before the
fix. Pointer hover and trackpad scrolling over the strip are not touches and were not changed.

### iPad test of step 9, 2026-12-31 (portrait)

Mani tested step 9 on the iPad: everything works except two bugs.

1. The list beside the toolbar is still about 155 points wide. It must be 78.
2. Changing one digit in a number field (0.388237, the 7 to an 8) replaces the whole number with 8.

### The two bugs from that test, fixed (not confirmed on iPad)

**List width.** The step 9 change was in the branch for menus opened from a header, but the hold lists are
opened as popups, so it never ran. The usual menu rule still made every button as wide as the longest name.

- Fix, iPad only: `tool_list_fit_ios()`, called from `block_bounds_calc_popup()`, gives every button in a
  hold list 64 x 60 points and a 7 point border. `dropdown_place_ios()` puts the list 6 points beside the
  toolbar, first button level with the one held. `popup_block_position()` no longer trims these lists to
  the width of the toolbar button. `tool_list_bounds_ios()` and its test are gone.
- `test_tool_list_ios.py` runs the real path from `item_menu_hold()` to the final block size, at both screen
  edges and three heights. Before: 143.5 points wide and 5 points over the toolbar. After: 77.3 points.

**Changing one digit.** Blender and the hidden `UITextField` each had their own text and cursor. A tap moved
only Blender's cursor, the field kept everything selected, so the next key replaced its whole text, and
closing the edit committed that copy. A test reproduced it first: the result was `8`.

- Blender's text is now the one that counts. Each change in the native field is queued as a change at
  Blender's cursor and announced by a key press without text, so it keeps its turn between taps
  (`GHOST_IOSTextInput.hh`). After a tap, drag or double tap, Blender writes its text and selection back to
  the field, unless changes from the field are still waiting.
- Cursor moves from the keyboard (space bar, shortcut bar) reach Blender the same way.
- Positions are converted between Blender's UTF-8 bytes and UIKit's UTF-16 units.
- On iPad, ending an edit no longer takes the text from the native field.
- Hardware keys behave as before (#69).
- `test_ghost_text_input_ios.py` runs the real methods of both sides with a stand-in `UITextField`. What UIKit
  really sends, the space bar, dictation, and line breaks in text boxes need the iPad.

737 tests pass. The changed files compile for iPad; nothing was linked or built into an app.

### iPad test of those two fixes, 2026-12-31 (portrait)

Mani built them and tested on the iPad: "Everything works as expected. The dropdown menu is not as wide."
The tool lists, editing numbers, and all of step 9 are OK on the iPad. Landscape was not mentioned.

## Step 10: sidebar and keys

Read `step-10-sidebar-and-keys.md`. One plan for both parts, approved with both recommendations (on-screen
Shift only adds and Control only removes; the open sidebar ends 8 above the open Keys panel) and three
additions: the same add/remove rule in Edit Mode where the key says so and for box, circle and lasso; the
tabs-only and hidden-Animation states never reach a saved file; Undo never goes below a running tool.

**Built (not confirmed on iPad).**

- Sidebar: two rounded bars beside the toolbar (tabs, then the open tab). Only the 3D view has them, and
  only with overlapping regions on. New: `screen_sidebar_ios.cc`, `ED_sidebar_ios.hh`. The tabs-only and
  hidden-tab states are runtime values; the saved size, flags and active tab don't change. Only dragging its
  edge writes a width.
- Keys: the round wrench button is now a Keys button under the toolbar with a 3x2 panel. Corner dragging,
  the Command, Touch/Cursor and Help keys are gone from it. New: `GHOST_IOSKeys.hh`, `wm_keys_ios.cc`,
  `view3d_select_keys_ios.cc`. New setting key `GHOST_IOSKeysButton`, shown by default.
- Undo is dimmed while any modal operator runs, add-on ones included. The knife gets its own undo.
- A finger on the button or a key no longer counts as a finger on the view.

**Sizes**, from the region layout of `area.cc` in a test view 820 x 1100 at interface scale 1, in points:
tabs bar 64 x 260 (four tabs); open sidebar 358 wide; it ends 8 after its sections (sections ending 420
down gave 426) and is never shorter than the tabs. Before, the sidebar was 347 wide and 1100 high. A long
toolbar ended 8 above the bottom before, and ends 84 above it now, 8 above the Keys button. Section heights
were given to the test, not measured from real settings.

**Tests.** 760 pass. New: `test_sidebar_ios_runtime.py`,
`test_ghost_keys_view_ios.py` (the real view through Mac Catalyst), `test_keys_names_and_selection_ios.py`.
Changed files compile for iPad; nothing was linked or built into an app. `simulator_modifier_belt.py` and
`simulator_modal_confirm.py` were updated for the new controls and have not been run.

**Open.** `drawer-move` (moving the wrench) and the `key-once` / `key-lock` clips in the user guide still
show the old controls.

### Review of step 10: approved with one fix

Fixed (not confirmed on iPad):

- **Colors.** The keys view and the floating strip use the app's colors, kept in one place
  (`GHOST_IOSColors.hh`); a test holds them equal to `BKE_theme_ios.hh`. The strip's error red is unchanged.
- **Layout.** As in the two keys mockups: both lines of a key left aligned 9 from its edge, gaps 6, key
  corners 10, panel corners 14. The panel is now 348 x 138 (was 344 x 136), so the open sidebar ends 154
  above the bottom.
- **Repeated layout.** `show:` changes only what differs; an unchanged state lays out no key.
- Both mockups also draw a light outline on a key that stays on. It was not added: the review gives the
  outline to a key that is on for the next touch only.

762 tests pass. `GHOST_IOSModifierBelt.mm` and `GHOST_IOSStrip.mm` compile for iPad; nothing was linked.

## Step 11: sidebar crash and resize handle

### iPad test of step 10, 2026-12-31 (portrait)

Mani tested step 10 on iPad portrait 2026-12-31: the app crashes when he taps any tab of the sidebar; the
arrow doesn't look like the mockup; a long light line stays beside the arrow; Keys button is there with
right colors; rest not mentioned.

### Reproduced with a test, then fixed (not confirmed on iPad)

The test presses through `region_handler()`, the real button handlers, operators, layout and drawing,
with address and undefined-behaviour checkers. Only GPU drawing and look-ups are stand-ins.

- **The crash of the logs: reproduced.** Same place: `panel_categories_tab_is_mouse_over()` reads a block
  that the two bars don't have. The bars now skip all of the desktop's tab handling. So the sidebar has no
  Ctrl+Tab, wheel or period-key tab switching any more.
- **Sidebar stuck partway: reproduced.** A tap or drag on the arrow saved a width of 0 (opened 1 point
  wide), and a drag past the bar left it 199 pixels wide. The arrow now only shows the tabs, sizes too
  narrow for the sections are not used, and saved ones are repaired.
- **Layout before resize.** Sections were laid out for the old width (down to negative) and drawn in the
  new one. iPad now updates region sizes before the layout.
- **A quick tap left the resize running** (the release had already happened), for the sidebar's edge and
  arrow and for the toolbar's. It waited for a release and took the next touch. It now ends at once, and
  also when the app is left, on a new press, or when a second finger lands. The same guards for moving an
  editor border.
- **Scroll bars** came back after a size update. Toolbar, sidebar and settings now turn them off there too.

### Also changed (no failing test first; not seen on screen)

- The arrow has the app's background and a chevron (two new icons), sits 20 points down, and the ">"
  button uses the same chevron. The view's rotate gizmo moves left of the arrow while the sidebar is hidden.
- The square toolbar corners: the panel inside painted its own square background over the rounded bar.

### Layers panel edge and handle (new, `screen_panel_handle_ios.{hh,cc}`; not confirmed on iPad)

| What | Value |
|---|---|
| Panel and 3D view | Touch: no gap, line or rounded corners along that edge |
| Handle | 6 x 48 points with a 2 point border around it, blue while dragged, only while the panel is open |
| Touch area | 32 x 88 around the handle, 6 to each side on the rest of the edge |
| Tap, or under 4 points of movement | Nothing |
| Narrowest panel | 260 points, so the buttons at its top fit. Narrower saved ones are widened |
| 3D view | Keeps at least 300 points |

It has its own drag (`SCREEN_OT_ios_panel_resize`): without a gap the object list would take the press,
and Blender's border move has no such limits. It does not snap to the grid. The width is remembered as
before: one width, for both orientations.

**Not verified:** how any of this looks, and whether the icons cut off in Mani's screenshot were cut off
only because the panel was narrow. 260 points was worked out from the button sizes, not measured.

### Tests

772 pass. New: `test_panel_handle_ios.py` and `test_sidebar_press_ios.py` (needs the built
dependencies for the `fmt` headers, otherwise it is skipped). Updated `sidebar_ios_runtime.cc`,
`character_mode_runtime.cc` and `test_ios_load_ui_runtime.py`. Changed files compile for iPad; nothing was
linked or built into an app.

### Review of step 11: two fixes (not confirmed on iPad)

Each was reproduced by a failing test first.

- **A second quick press** arrives as a double click. The layers panel's handle and edge now take it, so it
  no longer reaches the object list. The same gap was in the guards that end a resize: moving an editor
  border, resizing a region and resizing the layers panel.
- **Toolbar width.** A tap on the hidden toolbar's arrow saved a width of 0, and a drag saved another one or
  left the toolbar hidden. A tap or drag on that arrow now only shows the toolbar, with its saved width.
  Dragging the edge of the shown toolbar resizes it as before. It is never shown narrower than the normal
  width, which its buttons need: a narrower saved width opens at the normal one.

775 tests pass. `screen_ops.cc`, `area.cc`, `screen_toolbar_ios.cc` and `screen_panel_handle_ios.cc` compile for
iPad; nothing was linked or built into an app.

## Step 12: saving, exporting and the file screen (2026-12-31)

Mani: "Step 11 is OK on the iPad. The "leftover line" test was unclear to Mani, so it is not confirmed."

Nothing below is confirmed on iPad.

### A. Keys button over the file screen (done)
Keys show only in a window with an editor that uses them (3D view, image, node, the animation editors,
sequencer, clip, text, console), never in a temporary window. Decided by editor kind, not window title.
Messages, errors and progress from the floating strip still show in every window.

### B. Export to a locked folder (done)
- **Reproduced by test, not on a device:** the up arrow went from Documents to the app's container, which
  can't be written. This is the likely way the STL export got there, but it is not confirmed.
- Up now stops at Documents and at the top of a granted folder. A save or export never starts in a folder
  that can't be written. Paths kept from before an app update are mapped to today's Documents.
- A failed save says "Can't save here. Choose another folder."; the technical text stays in the log. The
  report pop-up wraps and stays on screen, and the error is shown once.

### C. Save sheet (done)
Built to `mockups/save-screens.html`: `intern/ghost/intern/GHOST_IOSSaveSheet.mm` (the view),
`windowmanager/intern/wm_save_sheet_ios.cc` (saving), one hook in `wm_handler_fileselect_do()`. The folder
picker is shared with the file browser's button. What waits for a save (quit, open another file) goes on
after it. Save on a file whose folder can't be written opens the sheet.

Differences from the mockup: the system font; "Make the file smaller" follows the file's own setting for a
file saved before; a file in a folder inside Documents or a granted folder gets its own extra row.

**Not verified:** the whole path inside the app. The tests run the real event function, sheet code and
view with stand-ins for Blender's operators. Apple's folder picker was not opened.

### D. File screen
Built later the same day, see "Step 12 D" below.

### Tests
791 tests; the full run had one failure, an older strip test that lacked stand-ins for the new code, fixed
and rerun. Parts A and B had tests that failed first. New: `test_keys_window_ios.py`,
`test_file_places_ios.py`, `test_save_sheet_events_ios.py`, `test_save_sheet_view_ios.py`, and the
simulator case `save-sheet` (`simulator_save_sheet.py`), **not run yet**. Changed files compile for iPad;
nothing was linked. Simulator libraries build under `/Volumes/BuildDrive/build/simulator`.

### Review of step 12, parts A to C: four fixes (2026-12-31, not confirmed on iPad)

Each was reproduced by a failing test first, with stand-ins (not inside the app).

1. **An extension that changed on Save** did not reach the sheet, so a second tap wrote over a file without
   asking. The sheet now gets the new extension and shows Replace.
2. **`/private/var` and `/var`** made a second Documents row showing the container ID. Folders are compared
   without `/private` (`plain_path()` moved to `intern/ghost/GHOST_IOSPlainPath.hh` so both sides use it).
   A granted Documents gets no second row, and container IDs are never shown.
3. **Browsing for a render output folder** opened the save sheet. The two browse buttons now get the file
   screen. The other operators marked as saving do write a file.
4. **An unreachable folder** stayed dimmed. The open sheet looks again every 2 seconds and when a folder is
   picked, including whether it can now be written.

792 tests pass. Changed files compile for iPad; nothing was linked. The simulator save case has not run:
the app is not built yet.

### Step 12 D: the file screen, and what came after the four fixes (2026-12-31, not confirmed on iPad)

**Two fixes before D** (failing test first):
- A folder that could be written again stayed "unwritable" for Blender, so the next quick save opened the
  sheet and the sheet kept writing test files. Blender's flag is now updated and the test writes stop.
- The switch in the save sheet was the system's 63 x 28. It is now 52 x 31, as drawn.

**D. File screen** (`mockups/file-browser`): `intern/ghost/intern/GHOST_IOSFileScreen.mm` (native rows and
menus), `editors/space_file/file_screen_ios.cc` (regions, drawn rows, actions). It applies to the file
window of an operator; the Asset Browser and a File Browser used as an editor are not changed.
- A folder opens with one tap. A finger swipe scrolls the list (it joined `interface_swipe_ios.cc`), and
  there is no scroll bar.
- A second quick flick arrived as `KM_DBL_CLICK` and opened the folder under the finger. On the file screen
  it is now held like a press. Failing test first.
- In landscape the folder list does not stay at the side (the step file allows it, it does not require it).

**Widths, portrait, points (iPad Air 11-inch simulator, interface scale 1.65).** Before: folder list 72,
too narrow to read, settings closed, files 748. The step file's "two 240 panels, about 340 left" did not
reproduce. The cause of the 72 is older than this work: `ED_toolbar_width_ios()` applies to every tools
region, also the File Browser's folder list. After: files 820, settings open over them.

**Not met or different from the mockup:**
- The settings panel is Blender's own controls, about 26 points high. "No button under 44 points" is not
  met there. The mockup does not draw the panel open.
- Times follow Blender's "Time Format" setting (24-hour unless changed); the mockup shows "5:10 PM".
- File and folder icons are Blender's own (filled), the mockup's are outlines. System font.
- "Recent folders" is listed only when there are recent folders.
- The save sheet: the name is selected (as the step says), and the test folder is local, so it shows the
  iPad icon and "On My iPad", not iCloud. The off color of the switch is not in the mockup.

**Checked:** simulator cases `save-sheet` (8 steps) and `file-screen` (10 steps) pass in portrait and
landscape. Taps, swipes, double tap and "Add a folder..." tried by hand in the simulator. 796 tests pass.
Changed files compile for iPad; no iPad build was made. The `file-access` case was updated for the folder
menu but **not run** (Maestro is not installed). The two file pictures of `docs-site` still show the old
browser (the add-folder clip was taken off the page).


### Step 12: fixes after the review of the file screen (2026-12-31, not confirmed on iPad)

**Can lose a file** (`interface_swipe_ios.cc`):
- A double tap counts only if both taps were on the same file in the same folder. After a folder opened,
  the second tap does nothing.
- While saving, a double tap only picks the name. Writing over a file takes "Replace".
- The second quick press is held like the first in every list, not only on the file screen.

**Does what it says:** "More options" opens with the settings open; a folder picked with "Add a folder..."
is opened once claimed (or a message says it can't be); the write test and the native rows are only
redone when something changed; "Open" is dim until there is something to open.

**Looks:** the settings panel is Blender's own controls scaled as in `mockups/settings-panel` (400 wide,
44-point rows, 17 text). This replaces the "about 26 points high" item above. Messages show below the top
rows. A File Browser used as an editor keeps its folder list width; no toolbar changed width.

**Found while checking, fixed:**
- The "New Folder" button made the folder without a field for its name.
- A finger that rested on a file opened no menu. It is now a right click there.
- In landscape, lists and menus opened on the file screen ran under the native rows and could not be
  reached. They now stay between the rows and scroll if too long.

**Different from the settings picture:** section titles are not bold and sit about 30 points further in;
Blender's label column is wider than drawn; the preset "+" and "-" buttons have no gap; the first row is
about 2 points lower; Blender's icons and font. When the panel scrolls, the scroll bar fills the right
margin and touches the fields.

**Seen, not changed:**
- The rename field in a row is Blender's small one.

**Checked:** `file-screen` (12 steps) and `save-sheet` (8 steps) pass in portrait and landscape. By hand in
touch mode: double tap on a folder and on an existing file while exporting (the file did not change), long
press and Rename, double tap rename in the object list, lists in the panel, panel scrolling. 811 tests
pass. Changed files compile for iPad; no iPad build was made.

### Step 12: Enter and turning the iPad (2027-01-01, not confirmed on iPad)

The two items left under "Seen, not changed" above (Enter, and the empty middle after a turn).

- **Enter** writes over no file while saving or exporting. The check is in `file_execute()`, which every
  route uses (Enter, numpad Enter, Return in a field, double click, the operator); only the red
  "Replace" button gets past it. Enter still saves under a new name and opens a picked file.
- **Turning** left the middle empty on the export screen with its settings open (the Open screen redrew).
  Region sizes were right and one redraw request filled it, so the file screen now redraws for half a
  second after its window changes size (`file_screen_ios.cc`). Why that first drawing is lost is not
  known. The 3D view and the Preferences window redraw by themselves. There was no build from before
  step 12 to compare with (no git; no older simulator app on disk).
- **Test:** the case `file-screen` has three new steps. The turn step asks iPadOS for the turn from
  inside the app, in a second launch without simulated events, and needs a simulator whose app is full
  screen at the start (a new one is).

**Seen then, fixed below:** typing did not reach the native fields, and Return in Search saved.

### Step 12: typing on a hardware keyboard (2027-01-01, not confirmed on iPad)

- **Typing** reaches the name and Search fields of the file screen and the sheet's name field. The
  window's press handlers (`GHOST_WindowIOS.mm`) pass the keys of a field that has the cursor to iPadOS
  and not to Blender. A key that went down for Blender comes up for Blender, so no modifier sticks.
  iPadOS keeps naming a field as a press's receiver after it has closed, so the field is asked too.
  Blender's own hidden text field gets its keys as before.
- **Sheet:** Return or Done no longer writes over a file; it closes the keyboard. A new name is saved.
- **File screen:** Return in the name field saves a new name once and never an existing one. Return in
  Search only closes the keyboard.
- **Render output** and other uses of the folder button (`BUTTONS_OT_file_browse`): the button is ready
  with an empty name, so a folder alone can be chosen.
- **Dim button:** hollow, grey words (5 to 1 against the row) instead of the whole button faded.
- A broken `\return` in the comment in `ED_file_screen_ios.hh` is repaired.

**Checked by hand in the simulator:** letters, Backspace, arrows and Cmd+A in the name fields of the
sheet and the file screen; letters, Backspace, Left and Cmd+A in Search; Return in all three;
Blender's shortcuts after each field closes. The render output button was seen ready, not pressed.

## Step 13: number pad for number fields (2027-01-01, not confirmed on iPad)

Mani tested step 12 on the iPad on 2027-01-01: "Everything works perfectly." Typing on a hardware
keyboard was not mentioned.

Built as drawn in `mockups/number-pad.html`.

- **Pad:** every number field opens the app's own pad (`intern/ghost/intern/GHOST_IOSNumberPad.mm`)
  in place of the system keyboard. It types at Blender's cursor. The system field keeps the edit with
  an empty keyboard, so hardware keys work as before.
- **Full keyboard:** dark, with the new bar (Undo, 123, name and value, Done; text fields keep
  Cancel and have no 123). It gets Blender's current text, also after pad or hardware keys.
- **Place:** beside the panel, menu or dialog, else below or above the field; below a bar; clear of
  the view's gizmo buttons when there is room. Blender reports the rectangles in
  `interface_number_pad_ios.cc`, before the keyboard is asked for and again on each redraw.
  `GHOST_KeyboardProperties` is unchanged apart from asking for the number type.
- **Touches:** the pad is left out like the Keys window.

**Code notes that were wrong or incomplete:**

- The Keys window does not stop the on-screen pointer's clicks from reaching Blender, it only fades.
  The virtual pointer now asks the pad first.
- A tap on another field while editing was used up ending the edit. A press on another number field
  is now passed on to it as an ordinary press, so a drag there still changes its value.
- The Tab key of the on-screen keyboard did nothing: it typed a tab character that Blender drops.
  It now sends Blender a Tab key.

**Behaviour to know:** Done in a menu applies the value and the menu closes, as a hardware Return
does.

**Checked:** 817 tests; the simulator case `number-pad` (portrait and landscape) on an iPad Air
11-inch. Screenshots: `build/simulator/screenshots/pad`.

**Differences from the mockup:** Apple's system font, not Inter; the bar's buttons are 2 points
wider; Apple's keyboard is taller than the drawing's, so the bar sits higher, and its keys are
Apple's. The pad itself is at the drawn place and size (90, 366, 278 x 256).

**Not checked:** a real iPad or iPhone, and Pencil.

**Found:** the suite runner and `simulator_modifier_belt.py` ask for an "iPad Pro 13-inch M5"
simulator that this Mac cannot create.

**Related cases:** `save-sheet` and `file-screen` pass on an iPad Air 11-inch. `modifier-belt` did not
run: it needs the Maestro test tool, which is not on this Mac.

### Step 13: after the review (2027-01-01, not confirmed on iPad)

- **Place:** with no room beside what holds the field, the pad now goes 8 below all of it, else 8
  above it, and only then below or above the field. A dialog is no longer covered.
- **Keyboard buttons:** the pad emptied the keyboard's own shortcut buttons and never put them back,
  so the full keyboard lost them afterwards. The first groups are kept and restored. In the simulator
  Undo, Redo and Paste show again, which makes the keyboard one row taller than in `3-keyboard`
  before.
- **Checked in the simulator, nothing needed fixing:** dragging Location Y sideways while Location X
  is edited (X keeps the typed value, Y drags as usual); leaving for Settings with the pad open, then
  typing and Done; opening another file with the pad open. No pad or keyboard stayed behind. The drag
  is a stand-in finger through the app's pan handler, and the file is opened by Blender's operator,
  not from the Files app.
