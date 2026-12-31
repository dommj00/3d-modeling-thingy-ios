# Step 6: Fix what Mani found in the step 5 build

Read this whole file, then `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

These are bug fixes, so **no plan approval is needed for Parts 1 to 3 and 5**. Part 4 has one stop, described there.

## Update the work log first

Mani built step 5 and tested it on the iPad in portrait on 2026-12-30.

- OK: every bar icon opens its menu or does its action, scrolling a long menu, tapping outside closes, turning the iPad with a menu open, text style.
- Not tested yet: Back rows, two 3D views, the mode buttons in the second row.
- Broken: all new icons are a red "missing icon" mark, a tall menu covers the bar and the icon that opened it, and the app freezes after scrolling long menus.

## Part 1: The new icons are never registered

Cause, confirmed in the code: `init_internal_icons()` in `interface_icons.cc` (line 940) stops at `ICON_BLANK_LAST_SVG_ITEM`. The icons of `UI_icons_ios.hh` come after that, so `BKE_icon_get()` finds nothing and `ICON_NOT_FOUND` is drawn in the error color.

- Register them too, on iOS only. Keep them at the end of the list, so the numbers of Blender's own icons stay the same.
- `svg_icon_bitmap()` (line 2317) refuses the same numbers. Fix it as well, and look for any other code that assumes SVG icons end at that marker.
- Add a test that fails with today's code: every entry of `UI_icons_ios.hh` is registered, has the right type (mono or color), and has its SVG in the generated `blf_get_icon_svg()` switch.

## Part 2: A menu never covers the button that opened it

- **From the bar:** the top of the menu or pop-over is always at the bottom edge of the bar, however long it is. The bar and the blue icon stay completely visible. If it doesn't fit, it ends at the screen's bottom margin and scrolls.
- **Submenus from the bar** cover the menu they came from, but stay below the bar too, at every level.
- **From any other button** (object list, timeline, toolbars, settings): below the button if it fits. If not, on the side with the most room, with its height limited to that side. The button stays visible.
- Pop-overs need this as much as menus. `dropdown_place_ios()` returns early for them, and Overlays is long.
- Look at the choice between up and down in `popup_block_position()`, `popup_fit_offset_ios()`, `popup_block_clip()`, and the shift for refreshed pop-ups in `popup_block_refresh()`. A pop-over must not jump when a setting in it is changed or a section is opened.
- Not affected: tool groups of the right toolbar, menus of the tab tiles, context menus at the finger, pie menus, dialogs.
- Test with plain numbers: short and tall menus, first and last icon, submenus three deep, portrait 820x1180 and landscape 1180x820, and a button near the bottom.

## Part 3: Dragging from an ordinary row doesn't scroll, and can run it

Found by reading the code. Pressing a `ButtonType::But` row puts it in `BUTTON_STATE_WAIT_RELEASE`. `button_modal_state()` counts that as modal, so on the next move `dropdown_event_ios()` clears `touch_ios` and returns false. As a result:

- A drag that starts on a row with a submenu scrolls. One that starts on an ordinary row does nothing.
- **A drag that ends on the row where it started runs that row**, for example Delete.

In a menu, waiting for the finger to lift must not count as modal. Past the drag distance the row is cancelled and the menu scrolls. Sliders, number fields, text fields and open submenus keep the finger as they do now. Check dragging from every type of row that menus have, and from buttons in pop-overs.

The current test only calls `touch_handle()`, so it can't see this. Add one that goes through the real `dropdown_event_ios()` with a row that is waiting for release.

## Part 4: The app freezes after scrolling long menus

**The cause is not known.** Part 3 may be what Mani saw, because a menu where most rows ignore a drag looks stuck, but don't assume it. Look for a real one:

1. Trace every event of a drag, from the finger landing in `GHOST_WindowIOS.mm` (`handlePan`) to the lift: who gets it, and what is left behind. Do it for a menu, a submenu and a pop-over, ending inside, outside, over the bar and over the scroll arrows.
2. Look for what can stay behind: a modal handler, `is_covered_ios`, `touch_ios`, a pressed mouse button, a timer, a button that stays active, a menu that is open but not drawn.
3. Look for endless work: `WM_event_add_mousemove()` called from drawing code (`block_region_refresh()`, `dropdown_window_check_ios()`), a refresh that asks for another refresh, or a redraw for every move.
4. Check `handler_region_menu()`: after a drag no row is active, so its first condition can switch to another bar menu while the finger is still down.

If you find a cause, fix it and add a test that fails without the fix. **If you don't, say so plainly.** Then stop and list what Mani should look at on the iPad. Don't report it as fixed because Part 3 is. Mani may also send a report from the iPad.

## Part 5: Icons for rows that have none

In a list where every other row has an icon, a row without one looks broken, such as Clear in the Object menu.

- Every row must have a fitting icon in: File, Edit, View, Select, Add, Object, Mesh, Vertex, Edge, Face, Sculpt, Mask and Face Sets, and the first level of their submenus.
- Use Blender's own icon first, then one of the 222, then a new one in the same line style. The same rules as in step 5: opposite actions differ, the trash is only for deleting.
- Other rows can stay as they are. Update `step-05-rows-without-icon.md`.
- Rows with a checkbox keep the checkbox.

## Report

Update `docs/ipad-ui/work-log.md`. Give Mani a short summary in plain words: what was fixed, what wasn't, test results, and what to test on the iPad in steps that say which icon to tap. Name every changed folder, so nothing is left out of the commit.
