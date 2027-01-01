# Step 2: Fix the layers panel and platform guard

Read this whole file, then `docs/ipad-ui/work-log.md` and `docs/ipad-ui/audit.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

**This step has two parts. Finish the plan first and wait for approval before changing code.**

## Decisions from Mani

1. The layers button leaves extra Outliner and Properties editors alone.
2. "Compositor & Effects" is shown as "Compositor" in the settings grid. That is for step 3, not now.
3. In portrait, opening the 3D view's sidebar closes the layers panel first.
4. On iPad, opened files always use the current iPad layout. This replaces the audit's suggestion.

Tool names (audit decision 5) are not decided. Do not change them.

## Scope

### 1. Platform guard (A1)
Change the guard in `versioning_defaults_ios.hh` to `#if OS_IOS`. Add a unit test that fails on `#ifdef OS_IOS`, `#ifndef OS_IOS` or `defined(OS_IOS)` in `source/`, allowing the existing uses in `BLI_build_config.hh` and `blenkernel/intern/appdir.cc`. `appdir.cc:142` uses `!defined(OS_IOS)`: check whether it has the same fault for desktop platforms and report it. Do not change it in this step.

### 2. Panel position (A2)
Showing the panel always puts it at the left edge of the whole screen, full height between the top bar and status bar, in every built-in workspace that has a 3D view.

This changes Layout, where the panel currently stops above the timeline. The panel should now sit beside the timeline as well. Say so in your plan if you see a problem with it.

Suggested approach, not tested: a small iPad-only C++ helper that adds and removes a column at the screen's left edge by moving the left-edge vertices, so hiding the panel exactly reverses showing it. Consider area minimum sizes, `screen_geom_vertices_scale`, and edges shared with other areas. Compare it with a Python-only approach and recommend one.

### 3. Only touch our own panel (A3)
Hide only the panel's two areas. Do not identify them by "every Outliner and Properties area". The rule must still work after a save and reload, and after the user resizes the panel. Define what happens if the user changes one of the two areas to another editor: it must never be closed without the user meaning to.

Scripting ships with two Outliners. After show and hide, the extra one must still be there.

### 4. Keep the panel's setup (A4)
Hiding and showing keeps at least: Properties pin, active tab, visible tabs, Outliner sync and search; Outliner display mode, filters and search; panel width and the split between its halves. Keep scroll position and expanded rows too if the approach allows it safely. Stored data must not hold references to objects that may have been deleted. List anything that will still be lost.

### 5. All workspaces and startup (A5, A6)
Every built-in workspace with a 3D view has its panel on the left the first time it is shown, not only the one visible at launch. It must not depend on a single 0.1 second timer. Prefer doing this when the built-in layout loads, if that is practical. Rendering, Compositing and Video Editing stay as they are.

Do this once per layout. If the user hides or moves the panel, do not bring it back.

### 6. Rotation (A8)
After rotating, the panel returns to its normal width for that orientation, unless the user has dragged it to a width of their own.

### 7. Sidebar in portrait (A7, decision 3)
When the window is taller than it is wide:
- opening the 3D view's sidebar hides the layers panel;
- opening the layers panel hides the sidebar.

This must work however the sidebar is opened (edge arrow, View menu, keyboard). Closing one does not reopen the other. Landscape is unchanged.

### 8. Opened files use the iPad layout (A10, decision 4)
Blender already has this switch: "Load UI" (`use_load_ui`, stored as `USER_FILENOUI`). On iPad, make it off by default. The preference and the option in the Open dialog stay available.

- Check every way a file can open: File > Open, Open Recent, the Files app, recovery and auto-save.
- Mani may already have saved preferences with it on. Propose how to handle that once, without overriding a later choice.
- Report side effects, including what happens to custom workspaces saved inside a file.

### 9. Errors and comments (A15, A16)
A failed open or close must leave the screen usable and must not report success. Correct the `PANEL_WIDTH` comment.

## Out of scope

The settings tab grid, tool names, tool grouping, corner tap size, top bar, Preferences redesign. Do not change files recorded as done in the work log beyond what this scope needs.

## Part 1: Plan

Reply to Mani with:

1. The approach for the panel (item 2), the alternative, and why you chose it.
2. How you identify the panel's own areas (item 3), and what will still be lost (item 4).
3. Files to add or change.
4. Anything in the scope you would do differently or cannot do.

Keep it short and in plain language, with technical details in a separate section for the planning chat. **Stop and wait for approval.**

## Part 2: Build, after approval

1. Write the tests that show the current faults first, where that is practical without an iPad build.
2. Make the changes.
3. Compile every changed C++ file for the iPad target, and check the shared ones still compile for desktop. If the existing build folder cannot compile single files, say so and stop rather than starting a full build.
4. Run `python3 -m unittest discover -s build_files/ios/tests`. The baseline is 500 passed, 0 failed.
5. Load the Python the way the app does, through `bl_ui/__init__.py`, not by calling `register()` by hand.

Then update `docs/ipad-ui/work-log.md`: what changed and why, files, test results, which audit items are closed, what is still open, and what has not been confirmed on iPad.

Finish with a short summary for Mani and a list of what to tap on the iPad, covering portrait, landscape, rotation, switching workspaces, and opening a file. **Stop there.**
