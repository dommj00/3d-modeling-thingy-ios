# Step 3: Settings tabs as a four-across grid

Read this whole file, then `docs/ipad-ui/work-log.md` and section C of `docs/ipad-ui/audit.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

The design and the approach (audit option 1) are both approved, so **no separate plan is needed. Build it.** Stop and ask only if something cannot match this file, or if generated files would force a full build.

## First, update the work log

Mani tested step 2 on the iPad on 2026-12-30 and everything passed:

- panel on the full left edge at launch;
- hide and show five times, and with the arrow, keeping the tab and scroll position;
- rotating back and forth;
- panel and sidebar swapping in portrait;
- panel on the left in UV Editing, Shading and Animation, also after hide and show;
- an opened file keeping the iPad layout, and File > New > General loading a fresh one.

Mark the matching audit items closed. Leave as unconfirmed what he was not asked to test: dragging the panel's width, dragging the sidebar open, Load UI ticked, Open Recent, the Files app, Scripting's extra Outliner, and Geometry Nodes.

## The design

In the Properties editor on iPad, from top to bottom:

1. The header, with search, as today.
2. The tab grid: **four across**, icon above name, the selected tab in blue with a white icon and name.
3. The selected tab's settings, using the **full width** of the editor.

Tiles are rounded, separate, evenly sized, and close together (about 4 points apart), on the panel's dark background. Icons keep their current colors when not selected. Aim for tiles about 52 points high, and never less than 44. The last row fills from the left.

## Must hold

- **Live list:** built from the same enum Blender uses, in the same order, updating when the selection changes. Never hard-coded. Separators do not take a cell.
- **Same behavior:** tapping a tab opens the same settings as today. The Data tab keeps its changing icon.
- **Search:** tabs without a match are dimmed as today. The results are numbered with separators included, so keep the original index for each tab.
- **Visible tabs menu:** `PROPERTIES_PT_visibility` stays reachable, also when every tab is hidden. Put it in the grid's last cell or in the header.
- **Names:** use Blender's translated names. The one exception is "Compositor & Effects", shown as "Compositor". Its tooltip keeps the full name. No name is cut off at the panel's normal width in portrait or landscape.
- **Other platforms:** unchanged. Guard every hook with `#if OS_IOS` or `sys.platform == "ios"`.

## Size rules

- **Too narrow:** when four readable columns do not fit, use the current single column of icons on the left. This covers a panel the user dragged narrow, and the Properties editors in Rendering and Compositing in portrait. Choose the width from measured names, and avoid flickering between the two at the limit.
- **Too tall:** the grid takes at most about half of the Properties editor's height. Beyond that it scrolls, and the selected tab is scrolled into view when the tab changes. It must never hide itself for lack of room, and the settings must always keep a usable height.
- **Row count changes:** when the selection changes the number of rows, the grid resizes in the same redraw, without a blank or half-drawn frame. It must not trigger refreshes in a loop.

## Implementation notes

These come from the audit and from reading the code. Check them before relying on them.

- The tab strip is the `RGN_TYPE_NAV_BAR` region. Override its alignment and height only while placing regions (`region_rect_recursive` in `area.cc`). **Do not write the change into the saved region**, so files stay normal on desktop.
- `area.cc:1846` marks a top region too small when its height is 0, so the first layout needs a height before the tabs have been drawn. Work it out from `ED_buttons_tabs_list`, not from the previous draw.
- Do not use `ButtonType::Tab`. `block_align_but_to_region` (`interface_align.cc:325`) moves every such button to the region's edge, which stacks the rows. The audit suggests `ButtonType::Row`.
- `tool_is_stacked_ios` draws icon above name only from 2.2 units high and only for tools. Extend it for these tiles without changing the toolbar, and check the threshold against the tile height.
- `buttons_navigation_bar_region_draw` turns on the vertical-bar layout and turns off vertical scrolling. Both need to differ for the grid.
- Check code that treats this region as a vertical strip on the left, including `area.cc:1414`, `resources.cc:202` and `:1472`, `interface_handlers.cc:2257`, and swiping across tabs. Swiping over the grid should scroll it when it can scroll, and must not switch tabs by accident.
- Hiding and showing the layers panel, and Blender's own option to hide this region, must keep working.

## Out of scope

The object list, tool names, corner tap, top bar, Preferences, colors elsewhere, and the settings themselves.

## Tests

1. Put the rules that need no window in a testable header, as in step 2: columns, rows, tile size, height limit, the narrow fallback, and mapping cells to original tab numbers.
2. Cover 1, 4, 5, 14, 15 and 21 tabs, no tabs, portrait and landscape panel sizes, and search results with separators.
3. Run those tests with `-fsanitize=address,undefined` as well.
4. Compile every changed C++ file for iPad and desktop.
5. Load the Python through `bl_ui/__init__.py`, as in step 2.
6. Run the full suite. The baseline is 516 passed, 0 failed.

If you can render the grid off screen without a full app build, do so and look at it. The last attempt compiled cleanly and still drew blank. If you cannot, say so plainly.

## Finish

Update `docs/ipad-ui/work-log.md`: what changed and why, files, test results, audit items closed, known limits, and what is not confirmed on iPad.

Then give Mani a short summary and at most eight things to check on the iPad. **Stop there.**
