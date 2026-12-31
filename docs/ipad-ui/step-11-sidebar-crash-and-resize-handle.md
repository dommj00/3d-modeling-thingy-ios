# Step 11: Sidebar crash, arrow, scroll bar, resize handle

Read this whole file, then the step 10 part of `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

Mani tested step 10 on the iPad in portrait on 2026-12-31. Add it to the work log: **the app crashes when he taps any tab of the sidebar.** The arrow doesn't look like the mockup. A long light line stays beside the arrow. The Keys button is there and has the right colors. The rest of step 10 was not mentioned.

Do the parts in this order. **Part A comes first.** Reproduce each fault with a failing test before fixing it. If something here is wrong, say so.

## Part A: The crash

**The cause is known**, from the crash log of the iPad (2026-12-31 14:10, `SIGSEGV` on the main thread; the log marks another thread, that one only waits):

```
panel_categories_tab_is_mouse_over
handler_panel_region
region_handler
wm_handlers_do_intern
wm_event_do_handlers
```

`panel_categories_tab_is_mouse_over()` in `interface_panel.cc` looks up the block "panel_category_tabs" with `block_name_map.lookup_as()`. The sidebar of step 10 calls its block "panel_category_tabs_ios" and never makes the old one. `Map::lookup_as()` must not be used with a missing key: it reads a null pointer in a release build. A small program with the real `BLI_map.hh` crashes the same way. **So any press on the sidebar crashes, not only one on a tab.**

Mani sent two logs of the same build, 14:10 and 14:14. The stack of the main thread is identical in both, down to the offsets. He got there in two ways, **test both**:

1. He pulled the arrow out and **the tabs got stuck partway**. Then it crashed.
2. The whole bar of tabs came out. Then it crashed when he tapped any of the tabs.

Being stuck partway is a fault of its own, which the crash fix doesn't solve. The cause is not confirmed. Likely it is the width that follows the finger while the arrow is dragged, or the operator that keeps running (Part C). The bar must only ever be hidden, 64 wide with the tabs, or open. Test a slow drag, a short drag, a drag back, and a finger lifted halfway.

- Don't solve it by using the old name: then the desktop code for a tap on the open tab runs too, which narrows the region and changes its saved width. The sidebar with two bars must skip all of the desktop's handling of tabs in `handler_panel_region()`.
- `panel_category_show_tab()` has the same lookup. Check everything that reaches it, such as the search in the sidebar and the period key.
- Make both lookups safe for a missing block (`lookup_default`), and search for the same mistake with other blocks that the iPad code replaced.
- The failing test must send a real press through `region_handler()`, on a tab, on the title, on a section and on ">".

These two faults are real as well and come right after it. The first was run through the real code:

1. **A tap on the arrow saves a width of zero.** The arrow is an action zone, so a tap starts `region_scale_invoke()` in `screen_ops.cc`. It calls `ED_sidebar_resize_begin_ios()`, which sets `sizey` to `WIDTH_IS_CHOSEN`. Right after that, `region_scale_invoke()` sets `sizex` to 0 because the region is hidden. The tap then shows the tabs, and a tap on a tab opens the sidebar with `ED_sidebar_width_ios()` from that 0. Measured with the test of step 10: **1 point wide instead of 358**, with -69 points for the sections.
2. **The settings are laid out before the region gets its new width.** `wm_draw_area_offscreen()` in `wm_draw.cc` runs `ED_region_do_layout()` first and `ED_area_update_region_sizes()` after it. After a tap on a tab, the sections are laid out for a region that is still 64 wide, so with a negative width, and are then drawn in one of 358.

Wanted:

- A tap on the arrow only shows the tabs. It changes no saved width or height, and starts no resizing. Dragging the arrow does the same as a tap.
- Changing the width by dragging the edge of the open sidebar keeps working, and never gives a width that is too small for the sections.
- The sections are never laid out or drawn with a width below a sensible minimum. Check the toolbar and every other place where step 10 changes a size after the layout.
- **Repair what is saved.** Files and the startup file that Mani saved since step 10 can have the zero width. They open with the default width.
- Go on looking after these three: run a tap on every tab, on ">" and on the arrow through the **real handlers, layout and drawing**, with `-fsanitize=address,undefined`. Do it with the layers panel open and closed (in portrait a tab closes it, which frees two editors while the tap is still being handled), with Character Mode on and off, and repeated quickly. The tests of step 10 called the layout by itself and never tapped or drew a tab, that is how this got through.
- Look at what the drawing code of step 10 does with the title, the tabs, and a region that is resized between layout and drawing, also on Metal (sizes of zero or less, scissors).

## Part B: The arrow

- It is see-through with square corners because the new drawing never runs. `region_draw_azone_tab_arrow()` passes the region that is being **drawn** to `ED_sidebar_arrow_draw_ios()`, not `az->region`. The first is the 3D view, so it returns false and the old arrow is drawn in the new size.
- It must look like `sidebar-small` and `resize-handle` in the mockups: solid `1b1c1f`, 28 x 44, corners of 10 on the left, touching the toolbar, with the same arrow icon as in the menus. It doesn't cover the view gizmo: move the gizmo if they meet.
- Check that nothing of it is see-through where it is drawn over the 3D view (viewport and overlay have different color spaces).
- **Toolbar corners:** they look square in the screenshot although the code asks for 14. Find out why, and check the bars of the sidebar for the same fault.

## Part C: The line and the scroll bar

- The long light line beside the arrow is `screen_draw_region_scale_highlight()`. It is drawn while `SCREEN_OT_region_scale` runs. It was still there with no finger on the screen, so **that operator can stay running after a tap**: probably the finger was already lifted when it started, so it waits for a release that never comes. It then also takes the next touch. Make sure that it always ends, for the arrow and for every edge, also when the app is left or a second finger lands. The same for `SCREEN_OT_area_move`.
- The toolbar shows its scroll bar again, over the right side of the buttons. `toolbar_layout()` turns it off, but `ED_region_panels_init()` turns it on again when the sizes are updated after the layout. Turn it off where it can't come back, for the toolbar, the sidebar, the object list and the settings.

## Part D: Resize handle of the layers panel

Picture: `resize-handle.webp.b64` in `docs/ipad-ui/mockups/`.

- **No grey gap** between the layers panel and the 3D view: they touch. No light line either. Only this edge changes, the one between the object list and the settings stays.
- **A handle** in the middle of that edge, half on each side: 6 x 48, corners of 3, `c4c7ce`, with a border of 2 in `1b1c1f`. Blue (`6ea8fe`) while it is dragged. It is only there while the panel is open, in portrait and landscape.
- It can be touched in an area of 32 x 88 around it. Dragging it resizes the panel, following the finger. The rest of the edge can be dragged as today. The handle comes before what is below it, and a tap on it does nothing.
- The panel can't get so narrow that its buttons are cut off, and the 3D view keeps at least 300 points. In the first screenshot of Mani the icons at the right of the object list are cut off: check the width of the rows for each width.
- The width is remembered, as today, for portrait and landscape separately if it is that way now.
- Rounded corners of the editors must not leave grey notches where the two meet.
- Files don't change for desktop: border width and theme stay as they are in the preferences.

## Report

Update `docs/ipad-ui/work-log.md`. Say plainly **whether you reproduced the crash of the log**, and whether you found others. Then short test steps that say what to tap, and every changed folder.
