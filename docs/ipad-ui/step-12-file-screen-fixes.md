# Step 12: fixes after the review of the file screen

Review of `c4765fb9` (Part D). The screen matches the approved picture. These come before the iPad build.
Write a failing test first for 1 to 7 where a test can reach it. If one can't be reproduced, say so.
"Read" means found by reading the code, "seen" means visible in the simulator screenshots.

## Can lose a file

1. **Double tap on a folder can run on a file in the next folder (read).** The first tap opens the folder.
   The second arrives as `KM_DBL_CLICK`, `interface_swipe_ios.cc` replays it as such, and the keymap runs
   `file.mouse_execute` on whatever row is now under the finger. While exporting or saving, that can
   write over that file without asking. A double tap may only open a file if both taps were on the same
   file in the same folder. After a folder opened, the second tap does nothing.
2. **Double tap on an existing file while saving (read).** It saves over that file before "Replace" can be
   seen. When the screen saves (`FILE_CHECK_EXISTING`), a double tap only picks the name, as one tap does.
   Writing over a file always takes the red "Replace" button. Opening with a double tap stays.

## Doesn't do what it says

3. **"More options" opens with the options closed (seen and read).** The sheet sets `hide_props_region` to
   false, but `file_refresh()` always hides the settings on the file screen. Coming from "More options" the
   panel must be open. For Open, Import and the rest it starts closed.
4. **"Add a folder…" only adds a line to the menu (read).** After picking a folder in Apple's picker, the
   screen should go to that folder once it is claimed. If it can't be claimed, say so in plain words.
5. **A test file is written on every pass of the main loop (read).** `state_of()` calls
   `ED_file_place_writable_ios()`, which creates and deletes a file in Documents and its subfolders each
   time. Test once when the folder changes, and again after an action that needs it.
   Also don't rebuild the menus and lay out the native rows when nothing changed.

## Other lists

6. **A quick second flick can press things in the object list and the settings.** Use the same double-click
   fix there. A real double tap must still work, such as renaming in the object list.
7. **The folder list of a File Browser used as an editor is 72 points wide.** Apply
   `ED_toolbar_width_ios()` only to real toolbars. Check that no toolbar changes width.

## Looks

8. **The settings panel**, picture `mockups/settings-panel` (`.html` has the exact values; 1 CSS px is
   1 point). 400 points wide, or the window less 44 if that is smaller. Every row 44 high with 8 between,
   text 17, 14 points of space above the first row, a 1 point line at the left. All settings stay
   Blender's own and work for every operator, also Python exporters. Scaling the rows of this panel's
   layout is probably enough: don't write a second native version, and change no other panel.
   The box around "Load UI" is cut off at the top now (seen), the picture has no box.
   Pop-up lists opened from the panel must fit on the screen.
9. **"File exported successfully" covers half of the title (seen).** On the file screen, show messages
   below the top rows.
10. **"Open" looks ready when no file is picked (seen).** Dim it until there is something to open.
    Operators that choose a folder keep it enabled.

## Check in the simulator

- `save-sheet` and `file-screen` cases, portrait and landscape, with the changes above added to them.
- By hand, in touch mode: double tap on a folder whose next folder has a file in the same row, while
  exporting. That file must not change. Make a new folder and type its name. Long press on a file: the
  menu opens and Rename works.
- Screenshots of the settings panel for Export STL, Import OBJ and Open, portrait and landscape.
  Keep them outside the repository.

Run the full test suite once at the end, update the work log and, where the text changed, `docs-site`.
No git commands and no iPad device builds.
