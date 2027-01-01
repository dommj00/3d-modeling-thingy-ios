# Step 9: Finger scrolling and more room

Read this whole file, then `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

**Order of work**

1. Update the work log (below).
2. Write one plan for all parts, and **stop for approval**. Part C needs the most care.
3. After approval, build all parts. Mani wants one iPad build.

These are the last changes for now. **Nothing gets removed**, except that the scroll bars, the bottom bar and the round wrench button are not shown.

## Update the work log first

Mani built step 8 and tested it on the iPad in portrait on 2026-12-31.

- OK: Character Mode "works well", and the toolbar has the right size. His screenshot shows the three new buttons dimmed without a selection, the small tick, and no see-through strip.
- Broken: the list beside the toolbar is still too wide, and a scroll bar covers the right side of the toolbar.
- Not mentioned: Duplicate, Mirror, Delete with undo, Edit Mode, landscape.

## Part A: The list beside the toolbar

It is about 155 points wide and must be 78, as in `docs/ipad-ui/mockups/character-on-tools.webp.b64`.

Cause, from reading the code: step 8 fixed the smallest width, but `block_func_POPUP()` then calls `block_bounds_set_text(block, 3.0f * UI_UNIT_X)`. `block_bounds_calc_text()` makes every button as wide as the longest name in the text size of menu rows, plus three units. With "Breakdowner" that is about 155 points.

- The width of these lists doesn't depend on the names. Long names use two lines or get smaller, as in the toolbar.
- Only for these lists. All other menus keep their width.
- Step 8's tests missed this because they never ran the real width code. Add one that does, with the longest names of every mode.

## Part B: No scroll bars

- **Right toolbar:** no scroll bar, also when it is longer than the screen. A finger scrolls it. A swipe must not pick a tool.
- A bar that is as high as its buttons can't be scrolled at all. In the screenshot it has a scroll bar although everything fits.
- **Left panel** (object list, setting tabs, all settings): no scroll bars, see Part C.
- Without a bar, nothing shows that there is more. Propose something small, such as a thin line that is only there while scrolling. It must not take touches or space.
- The space that was kept free for scroll bars goes to the content.
- Other editors keep their scroll bars.

## Part C: Scrolling with one finger in the left panel

Swiping up or down anywhere in the object list, the setting tabs or the settings scrolls what is under the finger. It follows the finger, and goes on a little after a quick swipe. A touch stops it. Two fingers keep scrolling as today. Pencil: propose what fits, it is used for precise work.

What one finger does today must stay possible:

| Where | Swipe up or down | How the old action works now |
|---|---|---|
| Number fields and sliders | Scrolls | Swipe left or right changes the value |
| Buttons, checkboxes, menus, section titles | Scrolls, and uses nothing | Tap |
| Section titles, dragging to reorder | Scrolls | Drag the dotted handle at the right |
| Objects and collections, dragging to move or reorder them | Scrolls | Hold still for a moment, then drag |
| Eyes, cameras and checkboxes, several in one drag | Scrolls | Hold still for a moment, then drag |
| Box select in the list | Scrolls | Hold still for a moment on an empty spot, then drag |
| Lists inside the settings, such as materials | Scrolls the settings. The list itself if it is longer than its box | Tap |
| Curves, color wheel, color ramp, previews, text being edited | They keep the finger | As today |
| Edges between editors | As today | As today |

- What happens is decided by the first movement and doesn't change until the finger is lifted.
- Holding shows clearly that something was picked up.
- **Reordering:** Mani wants to hold a row and drag it to another place in the list. Objects can only be reordered when the list's sorting is "Custom" (`sort_method`, `collection_drop_init()` in `outliner_dragdrop.cc`), and collections have their own rule. Propose how holding and dragging reorders both without looking for a setting first, for example "Custom" as the iPad's default. Say what happens to files that are saved with "Alphabetical", and to the order that is shown before the first drag. A line shows where the row will land. The list scrolls when the row is held near its top or bottom.
- A tap must feel as quick as now. Nothing may happen on touch-down that a swipe would have to take back, such as opening a menu or a section.
- Double tap to rename, the two-finger hold and the three-dot button keep working.
- **The finger must never get lost.** Steps 5 and 6 had a freeze from a handler that kept all events. Say in the plan which handler gets each event, and what happens when the panel is closed, the iPad is turned, a file is opened, a second finger lands, or the app goes to the background in the middle of a swipe.
- The same rule is already used for menus (`touch_handle`) and tab tiles (`tab_tile_swipe_ios`). Reuse it instead of writing a third one.
- Only on the iPad, and only with a finger. A mouse or trackpad works as before.

## Part D: Less space between the rows of the object list

- Rows go from about 43 to **36 points** high (`ROW_HEIGHT_UNITS_IOS` and `ROW_HEIGHT_POINTS_MIN_IOS` in `outliner_rows_ios.hh`). Icons and text keep their size.
- The eye, camera, arrow and three-dot buttons keep a touch area of at least 36 x 36 points without overlapping.
- More rows are visible at the same panel height.

## Part E: No bottom bar

- The bar at the bottom of the screen (touch hints, statistics, version) is hidden, always, not only in Character Mode. Its space goes to the editors, down to the edge of the screen. Keep the iPad's own home indicator in mind.
- It must not change files: a file that is saved here still has the bar on desktop, and a desktop file with it opens without it here. Don't use `SCREEN_COLLAPSE_STATUSBAR` for this if that is saved with the file.
- **Messages and progress still have to be seen**: errors, "file saved", and the progress and cancel button of a render or bake. Show them only while there is something, small, without covering the toolbar or taking space for good. The icon bar already has a place for them (`ED_icon_bar_region_poll_ios`, `draw_bar` in `space_topbar_ios.py`), but that has no room in portrait. Propose the place.
- Tools that show their keys or values there while they run, such as moving or the knife, still show the values that matter, in the header of the 3D view as Blender does.
- Way back: "Show Status Bar" stays in the Window and Help menu and brings it back until it is turned off again. Hidden is the default for everyone, also with saved settings.

## Part F: No wrench button

The round button with the wrench and screwdriver (`GHOST_IOSModifierBelt.mm`) isn't shown any more. It opens Help, Touch or Cursor, Shift, Ctrl, Alt, Cmd, Esc and Return. For some of these it is the only way without a keyboard, so they need another place:

- **Window and Help menu:** a "Finger Control" choice, Touch or Cursor (Python already has `_ios_touch_mode`), the user guide if it isn't there yet, and "On-Screen Keys", off by default, which brings the button back with everything it does today. The app remembers the choice, not the file. The remembered corner stays.
- **Esc and Return:** some tools run until they are confirmed, such as the Knife, and without these keys Mani would be stuck in them. While such a tool runs, show two small buttons, "Cancel" and "Done", which do what Esc and Return do. They go away when the tool ends. Propose the place, where they cover neither the toolbar nor the work, and how to know that a tool is waiting: they must not flash up during an ordinary drag, and must never stay behind. Not needed with a hardware keyboard.
- No key may stay pressed when the button is hidden while one is held or locked.
- List what still needs Shift, Ctrl or Alt when modelling and sculpting with a finger, and what does the same without them, such as the select modes in the header. Don't build anything for it, only list it.
- Update the pages in `docs-site` that send people to the wrench, and the texts in the app that mention it.

## Tests

- Part A as described.
- Part C with the real event code, like `test_menu_events_ios_runtime.py`, also with `-fsanitize=address,undefined`: every row of the table, starting on every kind of button, small and quick finger movements, and each interruption.
- Rows, header and panel in portrait and landscape, and with the interface scale smaller and larger.
- Part F: the setting is remembered, the button returns, and Cancel and Done with the Knife, a box select, a move, and a file opened while they are shown.
- Part E: files in both directions, two windows, full screen, a message, a running job.

## Report

Update `docs/ipad-ui/work-log.md`. Give Mani a short summary in plain words, and test steps that say what to tap. Name every changed folder.
