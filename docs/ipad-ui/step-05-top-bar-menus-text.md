# Step 5: One icon bar at the top, new dropdowns, and text style

Read this whole file, then `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

**Order of work**

1. Update the work log (below).
2. Write one plan for Parts A, B and C, and **stop for approval**. Build nothing before that.
3. After approval, build all parts. Mani wants one iPad build.

**The main rule still applies: nothing gets removed.** Every menu, option, button and indicator that exists today stays reachable, with the same effect and the same conditions.

## Update the work log first

Mani tested step 4 on the iPad on 2026-12-30 and reported "all good": new colors, tapping rows in a long list, the three-dot menu and rename, dragging between collections, the eye and camera, every view in the Layers menu, search and filter, the Visibility menu in both orientations, and wireframe view. Close the matching items. Unconfirmed, because he was not asked: the very short header, choosing Blender Dark and restarting, and several eyes in one drag.

## Mockup

Decode the pictures into your scratch folder, not the repo:

```sh
for f in topbar-ws topbar-obj; do base64 -D -i docs/ipad-ui/mockups/$f.webp.b64 -o "$TMPDIR/$f.webp"; done
```

- `topbar-ws`: the bar in landscape with the Workspace and scene menu open.
- `topbar-obj`: the Object menu open.
- `docs/ipad-ui/mockups/layout.html`: source, updated for this step. `menuData` holds the bar's icons and order, `TREE` the menu contents, `LU` the menu icons. Read it as text.

## Part A: One icon bar

Today there are two bars of text: the top bar, and the 3D view's header. The mockup has **one bar with 18 icons**, about 60 points high, with touch areas at least 44 points wide. In portrait all 18 must fit across 820 points. In landscape they spread out.

| Group | Icons | Contents |
|---|---|---|
| 1 | Blender, File, Edit | The same menus as today. Project, when there is one, goes in File |
| 1 | Undo, Redo | One tap each. Dimmed when there is nothing to undo or redo |
| 2 | Mode | The interaction modes, current one ticked |
| 2 | View, Select, Add, Object | The 3D view's menus for the current mode. In other modes the Object icon opens that mode's menus, such as Mesh, Vertex, Edge, Face and UV, as entries |
| 3 | Orientation and pivot, Snapping, Proportional editing, Overlays, Shading | The same options as the buttons and pop-overs in today's header. Overlays also holds gizmos and object types |
| 4 | Render, Window and help | The same menus as today |
| 4 | Workspace and scene | All workspaces with the current one ticked, add, the workspace's own menu, and the Scene and View Layer pickers with everything they do today |

- A thin line separates the groups. The open menu's icon has a blue rounded background.
- Use the mockup's line icons for the 18 buttons, as new SVG icons in Blender's icon system.
- The Layers button at the far left stays. Say in the plan where it goes, since the panel also needs a way to open when it is hidden.
- States that are visible today stay visible: snapping on, proportional editing on, overlays off, x-ray on, and the current shading.
- The 3D view's second row (tool settings) stays. Buttons that belong to a mode and need one tap, such as vertex, edge and face selection, brush, color attribute, symmetry and Grease Pencil layers, go at the start of that row. **They must not end up inside a menu.**
- Reports, running jobs and "Back to Previous" keep a place.
- The menu to change the 3D view into another editor stays reachable.

### The hard part: solve this in the plan

The top bar and the 3D view are separate areas, and menus take their context from the area they are opened in. The 3D view's menus in the top bar must act on the right 3D view.

- One idea, not tested: an iPad operator that sets the context to the target 3D view and then opens the menu or pop-over below its icon. Pop-ups keep the area and region they were opened with.
- Define the target when there are several 3D views, and when none is on screen, as in Compositing.
- Other editors (image, node, text, timeline and so on) keep their own headers.
- If a single bar is not safe, the fallback is two rows of icons in the same style: the app's menus on top, the 3D view's below. **Give Mani both options with what each costs, and recommend one.** Do not choose the fallback without asking.
- The space freed when the 3D view's header is gone goes to the 3D view. Files must stay normal on desktop, as in steps 3 and 4.

## Part B: Dropdowns

Apply to **every pull-down, context menu and submenu in the app**, not only the top bar:

- Rows at least 44 points high, about 260 points wide or wider when the text needs it.
- A small title at the top, then for each row: icon, name, and an arrow for submenus or a tick for the current choice.
- Panel color `#1b1c1f`, a `#5a5e68` edge, corners about 12 points, thin separators.
- **Every row has its own icon.** Keep Blender's icon where there is one. Fill the gaps from the mockup's set, which is Lucide (ISC license: include its license text). List the rows that would still have none.
- Submenus: in the mockup they open in place with a "Back" row. Say whether that is practical. If not, they open beside the menu, as today.
- Tapping outside closes the menu. Long menus scroll by dragging, and a drag never picks a row.
- Shortcut key hints stay when a keyboard is connected. Say what you recommend without one.
- Pop-overs such as Overlays and Snapping get the same frame, title and touch sizes for their controls.
- Pie menus are not changed.

## Part C: Text

Blender already ships **Inter**, which is close to the mockup's font. Keep it. Match size, weight and color everywhere. Sizes are points on the iPad at the default scale, so convert them with the real scale.

| Text | Size | Weight | Color |
|---|---|---|---|
| Panel titles such as "Layers" | 16 | bold | `#f2f3f5` |
| Section titles, such as the tab's name above the settings | 15 | bold | `#f2f3f5` |
| Dropdown rows | 16 | normal | `#f2f3f5` |
| Dropdown titles and headings inside menus | 13 | normal | `#c4c7ce` |
| List rows, buttons, sub-panel titles | 14 | normal | `#f2f3f5` |
| Setting names beside a field | 13 | normal | `#c4c7ce` |
| Values in fields | 13 | normal | `#f2f3f5` |
| Toolbar names | 12 | normal | `#f2f3f5`, white when active |
| Tab tile names | 11 | normal | `#f2f3f5`, white when active |
| Placeholders, hints, status bar | 13 | normal | `#c4c7ce` |

- Nothing may be cut off that is readable now, in portrait and landscape. If a size does not fit somewhere, use the largest that does and list it.
- Use Blender's style and theme settings, with iPad defaults and the same one-time change as in step 4: customized settings are left alone.
- Resolution Scale keeps working and scales everything together.
- Code, console and number columns that need a fixed-width font keep it.

## The plan

For Mani, in plain language:

1. How the single bar works and what could go wrong, or both options with your recommendation.
2. What each of today's buttons in both bars turns into: a table of old place and new place, with nothing missing.
3. How the dropdowns change, whether "Back" is practical, and what cannot match the mockup.
4. Where text will differ from the table.
5. Anything he must decide. Keep it to real choices.

Put technical details in a separate section for the planning chat, including the files to change and whether generated files change. **Stop there.**

## After approval

1. Write the inventory test first: every menu, option, operator and pop-over in `space_topbar.py` and `VIEW3D_HT_header`, for **every mode and object type**, compared between desktop and iPad.
2. Put rules that need no window in testable headers, also run with `-fsanitize=address,undefined`.
3. Compile every changed C++ file for iPad and desktop.
4. Load the Python through `bl_ui/__init__.py`.
5. Run the full suite. The baseline is 559 passed, 0 failed.
6. Update the work log, then give Mani a short summary, the list of what moved, and at most ten things to check on the iPad. **Stop there.**

## Out of scope

Preferences layout, other editors' header contents, toolbar grouping, and the toolbar's own icon artwork.
