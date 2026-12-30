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
