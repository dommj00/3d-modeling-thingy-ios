# Step 1: Audit (read-only)

Read this whole file and `AGENTS.md`, then do the audit below. **Do not change any app code in this step.**

## Project

An unofficial build of Blender 5.3.1 for iPad, used with an Apple Pencil, mostly in portrait. We are overhauling the interface in the spirit of Nomad Sculpt and Adobe's iPad apps.

**The main rule: nothing gets removed.** Every tool, menu, tab and setting stays reachable and keeps its behavior. We only reorganize, rename for display, and restyle.

Branch: `feat/ipad-right-toolbar`. Local checkout: `/Volumes/BuildDrive/app`.

## Roles

- **Mani** approves designs, runs every git command, runs the iPad build, installs it and tests on the iPad.
- **The planning chat** writes these step files and reviews the code after each push.
- **Claude Code (you)** writes the code, and is the only writer of `docs/ipad-ui/work-log.md`.

## Rules for every step

These override `AGENTS.md` where they differ (commits, pull requests, merges, the full simulator run). Everything else in `AGENTS.md` applies.

1. Do not run git commands, including read-only ones.
2. One step file at a time. Do not start work from a later step.
3. Read `docs/ipad-ui/work-log.md` first, if it exists. Do not rework anything recorded there without saying what would change, why, and what it would undo, then waiting for approval.
4. If something cannot match an approved design, stop and say so before building an alternative.
5. Open the file and check before stating something as fact. Give file and line for findings. Mark anything you could not verify.
6. Never describe something as working on iPad until Mani confirms it on the iPad.
7. iPad-only logic goes in `*_ios` files with minimal hooks in upstream files, guarded by `#if OS_IOS` or `sys.platform == "ios"`.
8. Use targeted edits, never whole-file rewrites of existing files.
9. When reporting to Mani, use short, plain language and explain any technical term.

## Environment

- macOS 26.1, Xcode 26.0. Build root is `/Volumes/BuildDrive/build`, set through `BLENDER_IOS_ROOT`. Never build inside the checkout.
- Builds need python.org Python 3.13.17, linked at `~/.local/bin/python3.13`. Homebrew's 3.13 has a broken `pyexpat` on this macOS version.
- Git LFS content was skipped on purpose, so some large files are pointer files. That is expected.
- GitHub's hosted builds are not reliable for this repo. The local build is the one that counts.
- Build command, for reference only. Do not run it in this step:
  `BLENDER_IOS_ROOT=/Volumes/BuildDrive/build build_files/ios/local_build.sh --target device dev`

## Changed so far

| Area | Files |
|---|---|
| Layers panel | `scripts/startup/bl_ui/space_layers_ios.py`, `scripts/startup/bl_ui/__init__.py` |
| Toolbar names, groups, sizes | `scripts/startup/bl_ui/space_toolsystem_ios.py`, `space_toolsystem_common.py`, `space_toolsystem_toolbar.py` |
| Icon above name, corner tap, list direction | `source/blender/editors/interface/interface_tool_ios.hh`, `interface_widgets.cc`, `interface_handlers.cc`, `interface_layout.cc`, `CMakeLists.txt` |
| Toolbar side and width | `source/blender/blenloader/intern/versioning_defaults_ios.hh`, `versioning_defaults.cc`, `source/blender/blenloader/CMakeLists.txt` |
| iOS 26.0 SDK compile fix | `intern/cycles/device/metal/kernel.mm` |

Seen working in iPad screenshots: toolbar on the right with names under icons; Outliner over Properties on the left; layers button at top left.
Not confirmed on iPad: tapping a tool's corner arrow to open its group; hiding and showing the panel repeatedly.

Known history:

- A newly split area reports zero size and position until the next redraw.
- `bl_ui/__init__.py` registers each module's `classes`. It does not call a module's `register()` unless a call is added there.
- An earlier attempt drew names under the Properties tabs with `icon_only=False`, `scale_y = 2.4`, a navigation bar 2.5x wider, and stacked icon/name drawing extended to `ButtonType::Tab`. The whole tab strip drew blank on iPad and it was reverted. Cause unknown.

## Audit

### A. Review the changes so far
Treat this as a code review of someone else's work. Look for bugs, crashes, edge cases and effects on other platforms. Check at least:

1. Closing the layers panel closes the real editors. What state is lost (pinning, scroll, filters, active tab, expanded rows)?
2. `panel_close` closes every Outliner and Properties area in the workspace. What happens to ones the user added, and in workspaces with different layouts?
3. Behavior in every built-in workspace, with a saved file, after rotating the iPad, in fullscreen, and with more than one window.
4. The startup move from right to left: when does it run, and when does it not?
5. Corner-tap handling: could a normal tap be misread, or a drag, long press or Pencil input break?
6. Tool grouping: is every original tool still reachable in every mode and editor that uses the toolbar?

### B. What is hidden or cut off
From the code, list what a portrait iPad user cannot see or reach easily: top bar, workspace tabs, 3D view header, tool settings, sidebar, Outliner and Properties headers, timeline. Say how each is reached today.

### C. Settings tabs as a four-across grid
Approved design: tabs sit in a grid, four across, above the settings and below the object list, each with its icon above its name and the selected one in blue. Settings use the full panel width below.

Must hold: built from the live tab list in Blender's order, never hard-coded; search still marks matching tabs; `PROPERTIES_PT_visibility` stays reachable; names not cut off; other platforms unchanged.

1. Find why the earlier attempt most likely drew blank. Separate what you proved from what you suspect.
2. Compare at least two ways to build the grid, with files touched, risk, and anything that would not match the design. Recommend one.
3. Saved layouts store the navigation region's position. Explain how each option handles that.

### D. Upcoming work
For each, name the files involved, how hard it is, and the main risk: top menu bar with icons, friendlier Preferences and pop-up dialogs, color wheel, Duplicate/Mirror/Delete shortcuts in the toolbar, line icons, built-in 3MF export.

### E. Test baseline
Run `python3 -m unittest discover -s build_files/ios/tests` and record the totals and the names of failing tests, so later steps can tell new failures from old ones. Do not fix them. Do not run the simulator suites or any build.

## Output

Create only these two files:

1. `docs/ipad-ui/audit.md`: findings for A to E. Give each problem a severity (high, medium, low), file and line, what the user would notice, and a suggested fix. Finish with a recommended order of work.
2. `docs/ipad-ui/work-log.md`: start it with today's date, what is already done (from "Changed so far" and "Known history"), the test baseline, and the open problems by severity.

Then give Mani a plain-language summary of at most ten bullets: the most serious problems, your recommended way to build the grid, and any decisions he needs to make. **Stop there and wait for the next step file.**
