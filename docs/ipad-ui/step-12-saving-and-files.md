# Step 12: Saving, exporting and the file screen

Read this whole file, then the end of `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

Mani on 2026-12-31, using the build of step 11 in portrait. Add it to the work log:

- Step 11 is OK on the iPad. The "leftover line" test was unclear to Mani, so it is not confirmed.
- Saving: "Some menu items are super compressed and I can't open them. There is a tool icon on the bottom left blocking some other icon."
- Wanted: "a dialog box or dropdown that accesses my iPad storage options for me to save at", and a screen that works and is easy to use on an iPad.
- Exporting an STL failed: `STL Export: Cannot open file '/var/mobile/Containers/Data/Application/ECDD887B-.../Untitled.stl'`.

Mockups (`docs/ipad-ui/mockups/`, base64 WebP): `save-sheet`, `save-replace`, `file-browser`. Names of files and folders in them are examples.

**Mani approved the mockups on 2026-12-31: "perfect! I need this exact ui".** Build them as drawn: same layout, order, wording, sizes, colors and corners. `save-screens.html` is their source and has every value (1 CSS pixel = 1 point, each screen is 820 x 1180). Use the matching SF Symbols or the app's own icons. Only these may differ: the names of files and folders, the starting value of "Make the file smaller", the system's font, and what a smaller window or the on-screen keyboard needs. Anything else that can't match: stop and ask Mani first (rule 4). At the end, compare a simulator screenshot of each screen with its mockup, side by side, and list every difference.

Order: **A, B, C, D.** A and B are faults: write a failing test first. Mark anything you can't reproduce or verify. Line numbers are from commit `13361462`. If something here is wrong, say so.

## Part A: The Keys button covers the file screen

**Cause, read in the code, not run:** `window_update()` in `wm_keys_ios.cc` runs for every window and takes its editor from `strip_area_ios()`, which falls back to the largest editor when there is no 3D view. In the file window that is the File Browser. Its folder list is `RGN_TYPE_TOOLS`, aligned left. So `on_left` becomes true, and `state.width` becomes the width of the folder list. The Keys button is drawn at the **bottom left, as wide as that list**, where the round close button and the "Add Folder" button also sit.

- Keys only belong in a window with a 3D view, or with another editor that uses them for painting or editing. Never in a File Browser, Preferences or another temporary window. Decide from the kind of editor, not from the window title.
- Check the floating strip (`wm_strip_ios.cc`) for the same fallback. Its errors and progress must stay visible in every window.
- When the button isn't shown, every key is let go.

## Part B: Exporting to a folder that iPadOS locks

The path in the error is the root of the app's container. Nothing can be written there, only in `Documents` and in folders the user has granted.

**How the file screen got there is not confirmed.** `BKE_appdir_folder_default()` already gives `Documents` on iPad. The likely way is the "up" arrow: `FILE_OT_parent` goes from `Documents` to the container with one tap, and nothing warns about it. Check at least:

1. The "up" arrow from `Documents` and from a granted folder.
2. A first STL export from a file that was never saved (`ED_fileselect_ensure_default_filepath()` sets only "Untitled.stl", without a folder), then a second one, and one after a failed one.
3. Paths kept from before an app update. The long ID in the container path can change, so a remembered path (recent files, recent folders, bookmarks) can point to a container that no longer exists. If such a path was inside the old `Documents`, map it to today's.

Wanted, for every save and export, in the new sheet and in the old screen:

- The starting folder can always be written to. If the remembered one can't, use `Documents`.
- "Up" stops at `Documents` and at the top of a granted folder.
- Test writing with a real attempt (create and remove a small temporary file), not only with `access()`. Do it off the main thread for granted folders, which can be slow.
- If a write still fails, the message is in plain words: "Can't save here. Choose another folder." It doesn't show the container path. The technical text stays in the log.
- In Mani's screenshot the error is shown twice, and the "Report: Error" pop-up runs off the right side of the screen. On iPad a report pop-up wraps its text and stays on the screen.

## Part C: The new save sheet

A native sheet, as in `save-sheet` and `save-replace`. It opens for **every operator that saves one file**: Save on a file that was never saved, Save As, Save Copy, all exports, and saving an image.

| Part | What it does |
|---|---|
| Title | The operator's own name, for example "Export STL" |
| Name | Filled in and selected, without the extension. The extension is shown at the right and can't be deleted by accident |
| Save in | `Documents`, shown as "Blender folder, On My iPad", then every folder the user has granted, then "Choose another folder…" |
| Choose another folder… | Opens Apple's folder picker. The chosen folder is added to the list, selected, and remembered |
| Make the file smaller | Only for `.blend`: the operator's `compress`. Starts at the value of the preference, not at the one in the picture |
| More options | Opens the file screen of Part D with the same name and folder, with the operator's settings visible. Nothing gets removed |
| Same name exists | The name field turns red, one line says so, and the button says "Replace" in red. No second question |
| Cancel, or swipe down | Cancels the operator the normal way |

- Sizes: 600 points wide, or the width of the window less 32 if that is smaller. Rows 64, buttons at least 44. Colors from `GHOST_IOSColors.hh`. It scrolls when the on-screen keyboard is open, and "Save" stays visible. Return on the keyboard saves.
- The last folder is remembered separately for `.blend` files and for exports.
- An empty name, only spaces, "/" or a leading "." can't be saved: the button is dimmed. If a folder isn't reachable any more, its row says so and is dimmed.
- With several exported files, or an operator that asks for a folder (batch export, `directory` without `filepath`), don't guess: open the file screen of Part D.
- Save on a file that already has a place saves at once, as today. If that place can't be written to any more, the sheet opens instead of an error.

### Where it goes in the code

- The best hook seems to be `EVT_FILESELECT_FULL_OPEN` in `wm_handler_fileselect_do()` (`wm_event_system.cc`): one call into a new `wm_save_sheet_ios.cc`. If that takes the operator, no window is opened. Saving is recognized by `filemode`/`check_existing`/`FILE_SAVE`; check what the operator really stores, also for Python's `ExportHelper`.
- UIKit code goes in a new `GHOST_IOSSaveSheet.{hh,mm}`. Share the folder picker with `GHOST_IOSFileAccess.mm` and the bookmarks with `fsmenu_system_ios.mm`. Don't write a second copy of either.
- On Save, set `filepath`, `directory` and `filename` as `file_sfile_to_operator_ex()` does (including `relative_path` and the property updates), run the operator's `check()`, add the folder to the recent ones, then send `EVT_FILESELECT_EXEC`.

**Traps found while reading:**

1. The `EXEC` and `CANCEL` branch assumes that a file window or a full-screen file editor is open. Without one it reaches `if (!temp_win && ctx_area->full)`. `ctx_area` can be null there, and if the 3D view is maximized it would be read **as a `SpaceFile`** and closed. The sheet needs its own way past this block. Test it with a normal and with a maximized 3D view.
2. `didGrantFileLocationAccess:` claims the folder on a background queue. "Save" must stay dimmed for a new folder until that is finished and the folder is writable. Never block the main thread for it: see `FILE_ACCESS_TESTING.md`.
3. UIKit callbacks must not run operators directly. Pass the result on as an event and handle it in the normal event loop.
4. While the sheet is open Blender keeps running. Opening another file, another save, closing the window or leaving the app must neither use a freed operator nor leave a handler behind. `WM_event_add_fileselect()` cancels an older file handler: the open sheet must close with it.
5. The dialog for unsaved images, and "Save" when quitting or opening another file, go through the same operators. After saving, whatever was waiting must continue, and Cancel must stop it.
6. After a restart, saving straight into a granted folder must work before the file screen was ever opened. Bookmarks are restored on a background queue: check that a quick save waits for it instead of failing.
7. Touches on the sheet must not reach Blender. Text entry must not disturb Blender's own text field.

## Part D: The file screen

Still needed for Open, Append, Link, Import, choosing folders, and "More options". Picture: `file-browser`.

**Why it is cramped:** the folder list and the operator's settings are both 240 wide (`prefsizex` in `space_file.cc`) and are both open. On an iPad of 820 points in portrait that leaves about 340 for the files and for a whole row of controls, less at a larger interface scale. This is calculated from the code. Measure it before and after.

- **Top row:** close, the title, and the operator's settings (only if it has any).
- **Second row:** back, up, the current folder as a wide button, new folder. The folder button opens a list: "Blender folder", the granted folders, bookmarks, recent folders, "Add a folder…". It replaces the folder list at the side in portrait.
- **Third row:** search, and "View and sort" with everything from the display and filter pop-ups.
- **Files:** rows of 60 points with icon, name, date and size. Tap selects, double tap opens. A folder opens with one tap. Thumbnails stay available.
- **Bottom row:** the name (a text field when saving), Cancel, and the operator's button. Nothing floats over it.
- The floating close and "Add Folder" buttons go away **in this window only**, since both are in the rows now. Other child windows keep their close button. Update the tests in `test_ghost_file_access.py` and `simulator_file_access.py`, which look for both by their identifiers.
- The operator's settings open over the files as a panel from the right, and close again. They don't squeeze the rest.
- Landscape: the folder list may stay at the side if the files keep at least 480 points.
- Everything can be reached at the smallest and the largest interface scale. No button is under 44 points.
- The Asset Browser and a File Browser used as a normal editor keep what they have. Files saved here open normally on a computer.

Part D is part of the approved design. If it is too large for one go, finish and report A to C first, then continue with D. Don't simplify it.

## Tests

- A: the state sent for a window with only a File Browser, only Preferences, a 3D view, and both.
- B: each way in the list, a folder that can't be written to, and a remembered path with an old container ID.
- C: the real event path from the operator to the written file, for Save, Save As, STL export and one Python exporter. Cancel, Replace, a maximized 3D view, a slow folder, a second save while the sheet is open, and opening a file while it is open. With `-fsanitize=address,undefined` where events are handled.
- D: sizes measured in portrait, landscape and at two interface scales.
- Add a simulator case for saving through the sheet to `simulator_ui_suite.py`, and say whether it was run.

## Report

Update `docs/ipad-ui/work-log.md` and the pages in `docs-site` about saving. Give Mani a short summary in plain words, say **how the export ended up in the locked folder** or that you couldn't find out, and give test steps that say what to tap. Name every changed folder.
