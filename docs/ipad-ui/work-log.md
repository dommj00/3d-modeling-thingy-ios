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

### Open problem

- The "Visibility" tile's menu opens far below the tile, near the bottom of the screen, and its last entries are cut off behind a scroll arrow. It should open right next to the tile and stay on screen. Changed in step 4, Part C. Not confirmed on iPad yet.

## 2026-12-30: step 4, layers list, colors and Visibility menu

Plan for Part A approved by Mani with seven additions, all included below. Nothing here has been run on an iPad or in the simulator, and the app has not been built.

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
