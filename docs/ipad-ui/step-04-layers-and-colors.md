# Step 4: Friendlier layers list, new colors, Visibility menu fix

Read this whole file, then `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

**Order of work**

1. Update the work log (below).
2. Write the plan for Part A and **stop for approval**. The list is drawn by shared C++ code, so the approach matters.
3. After approval, build Parts A, B and C together. Mani wants one iPad build for all three.

## Update the work log first

Mani tested step 3 on the iPad on 2026-12-30 and everything passed: the grid at launch, tapping tabs, tabs following the selected object, rotation, the narrow column and back, dimming while searching "bevel", and hiding and restoring a tab. Close the settings grid item. Swiping a scrolling grid was not tested. Record the Visibility menu problem in Part C.

## Mockup

The two pictures are stored as text, because this repo keeps image files in Git LFS and this checkout skips LFS. Decode them into your scratch folder, not the repo, and look at them:

```sh
for f in layers-list layers-filter; do base64 -D -i docs/ipad-ui/mockups/$f.webp.b64 -o "$TMPDIR/$f.webp"; done
```

- `layers-list`: the approved list. The red outline only marks the area.
- `layers-filter`: the filter menu.
- `docs/ipad-ui/mockups/layout.html`: source with sizes, colors, icons and menu contents. It needs a special viewer, so read it as text.

## Part A: The layers list

This is the Outliner in the iPad layers panel. **The main rule still applies: every option and command below exists today and must stay reachable, with the same effect.** `scripts/startup/bl_ui/space_outliner.py` is the full list of what must remain.

### Header, first row

| Control | What it does |
|---|---|
| **Layers ▾** (left, bold) | Opens `display_mode`, with each mode's icon, name and a short plain description. The title shows "Layers" for View Layer, otherwise the mode's name |
| New collection | `outliner.collection_new`, in View Layer mode as today |
| Filter (funnel) | Opens the filter menu |
| More (three dots) | See below |
| Hide (◀) | The existing panel button, only in the panel |

Mode-specific controls stay for the other modes: Purge, filter by ID type, sync selection, override view mode, and the keying set tools with the Edit menu.

The editor type menu moves from the front of the header into **More > Change Editor**, for the panel's Outliner only. Outliners elsewhere keep it where it is.

### Header, second row

The search field, at full width. It is hidden only where Blender hides it today.

### Rows

- About **44 points high**, never less than 40, with icon, name, indent and arrow sized to match.
- The active item is solid blue (`#3563c9`) with white text and icon, with rounded corners if the drawing allows it. Other selected items must look different from the active one, as they do now.
- The **active row shows a three-dot button** that opens the same menu as a long press on that item (`outliner.operation`). Long press keeps working.
- The eye, camera and other columns keep their meaning, with touch areas at least 36 points wide while up to three are on. With more columns on they may shrink. The name always keeps a readable width.
- Hidden or excluded items stay dimmed.

### Menus

- **Filter:** same options, grouped under headings: buttons beside each item, order, what shows in the list, search, following your selection, extra columns. The restriction toggles get names next to their icons.
- **More:** new collection, paste, the View menu, asset and library override menus, Change Editor, and Area. Asset and override entries keep their existing conditions.
- **Item menu:** add Rename at the top. Everything else stays, and the most used commands come first.

### Must keep working

Tap to select, extend and box selection, drag to reorder and parent, double-tap to rename, dragging over eyes to toggle several, opening and closing with Shift for all, scroll to active, linked and override items, the sequencer and Data API modes, and very long lists without slower scrolling.

### Known facts, check before relying on them

- Row height is `UI_UNIT_Y`, used directly about 62 times in `outliner_draw.cc` and also in the drag and drop, edit, select, tools, tree and utils files. Drawing, hit testing, box select, drag targets, scrolling and total height must all use the same value. One missed use means taps land on the wrong row.
- The Outliner has only a header and a main region. A second header row needs a new region or a taller header. Saved layouts do not have a new region, so it must also appear in existing layouts and files, and files must stay normal on desktop.
- The hidden panel keeps this editor whole (step 2). New regions and settings must survive hiding and showing.
- Other Outliners on iPad, such as the extra one in Scripting, may use the same taller rows. Say in the plan what you recommend.

### The plan

Give Mani, in plain language: how rows get taller and what could go wrong, how the search row is added, what cannot match the mockup, and any choice he must make. Put technical details in a separate section for the planning chat. **Stop there.**

## Part B: Colors

Make the mockup's colors the default look on iPad. **Desktop defaults do not change.**

| Use | Color |
|---|---|
| Top bar, toolbar, headers, panel background, menus | `#1b1c1f` |
| Buttons, tab tiles, tool buttons, sub-panels, search and text fields | `#2b2d31` |
| Number fields, pressed or raised controls | `#44474f` |
| 3D view background | `#2b2d31` |
| 3D view grid | `#565a63` |
| Selected and active | `#3563c9` |
| Text | `#f2f3f5` |
| Secondary text | `#c4c7ce` |
| Outlines and dividers | `#3d4047`, and `#5a5e68` around pop-ups |

- Buttons on `#2b2d31` surfaces need a visible edge or a lighter shade. Nothing may disappear into its background.
- Round corners more than now, close to the mockup's 10 points on tiles and buttons, without making small fields look like pills.
- Keep meaningful colors: axis red, green and blue, object and data icon colors, orange selection, errors and warnings, keyframes, node types and sockets.
- Apply the same shades to every editor's background, header and lists, so no area keeps the old gray.
- Text contrast is at least 4.5:1, also for dimmed text where it must be read.

**How:** prefer applying iPad overrides to the default theme in a new `*_ios` file, where `BKE_blendfile_userdef_from_defaults` copies `U_theme_default`. Preferences > Themes > Reset (`resources.cc:1104`) must also give the iPad colors. The built-in Blender Dark and Light presets stay available and unchanged.

**Saved preferences:** the theme is stored in them, so Mani's iPad may keep the old one. Apply the new colors once if the saved theme still equals Blender's default. Leave a customized theme alone. Record that it was done with a preference bit that older versions cleared, and check that in the versioning code, as in step 2. If he later picks Blender Dark, it must stay.

**Tests:** desktop defaults unchanged, iPad values as in the table, the one-time change applied once, a customized theme untouched, and the contrast rule for the main text and background pairs.

## Part C: Visibility menu position

In Mani's screenshot the "Visibility" tile's menu opens far below the tile, near the bottom of the screen, and its last entries are cut off behind a scroll arrow. It should open right next to the tile and stay on screen.

Find the cause before changing anything. Start with how the popover gets its position from the button (`interface_region_popover.cc`, around `block_to_window_fl`), and how `tab_tiles_block_ios` creates that button in a layout and then moves its rectangle. Check whether it also happens after scrolling the grid and in landscape. Add a test if the rule can be tested without a window.

## Out of scope

The settings below the grid, the top bar's contents, Preferences layout, toolbar grouping, and new artwork for icons.

## Checks after building

1. Rules that need no window go in testable headers, also run with `-fsanitize=address,undefined`. Cover row hit testing at the top, middle and end of a scrolled list.
2. Compile every changed C++ file for iPad and desktop.
3. Load the Python through `bl_ui/__init__.py`, and draw each Outliner display mode's header and menus with the `bpy` stand-in if it can support that.
4. Compare against `space_outliner.py` before your change and list where each option and command is now. Nothing may be missing.
5. Run the full suite. The baseline is 533 passed, 0 failed.

## Finish

Update the work log, then give Mani a short summary and at most ten things to check on the iPad. **Stop there.**
