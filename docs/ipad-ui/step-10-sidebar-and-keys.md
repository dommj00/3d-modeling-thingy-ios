# Step 10: Sidebar and Keys

Read this whole file, then `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

**Order of work**

1. Update the work log (below).
2. Write one plan for both parts, and **stop for approval**.
3. After approval, build both. Mani wants one iPad build.

Pictures, base64 of a WebP: `sidebar-small`, `sidebar-open`, `keys-object`, `keys-sculpt` (`.webp.b64`) in `docs/ipad-ui/mockups/`. `layout.html` there has the source of the whole mockup. Sizes below are points on the screen in portrait, 820 x 1180.

The code notes below come from reading, not from running it. **Check each one, and say in the plan where it is wrong.** The list beside the toolbar was missed twice because a step file named the wrong function and the test followed it. Tests must take the path the app takes, and must fail with the current code first.

## Update the work log first

Mani built the last fixes and tested them on the iPad in portrait on 2026-12-31: "Everything works as expected. The dropdown menu is not as wide." So the tool lists, editing numbers, and all of step 9 are OK. Landscape was not mentioned.

## Part A: Sidebar of the 3D view

Today it is a black strip over the full height with sideways names (`panel_category_tabs_draw_all()` in `interface_panel.cc`), also when it is open and has only a few settings.

### Look

- **Tabs:** a rounded bar like the toolbar, 64 wide, 6 left of it, with the same top edge. Each tab is 56 x 52 with an icon (20) above an upright name (11). The open tab is blue. Below the tabs is a small ">" (36 high) that hides the sidebar. The bar ends there.
- **Open:** a second rounded bar, 288 wide, 6 left of the tabs. The name of the tab on top (15, bold), then the sections as grey cards like in the settings on the left. It ends after its last section. If it doesn't fit, it ends 8 above the bottom of the view and scrolls.
- **The space below and beside both bars belongs to the 3D view**: the grid is visible there, and touches there reach the view. Both are in one region today, so check drawing and hit testing (`area_query.cc`, `region->overlap`).
- Colors, corners, text sizes and cards are the ones already used for the toolbar and the settings. Reuse `ED_toolbar_ios.hh`, the tab tiles and the text roles rather than new values.
- Names that are too long use two lines or get smaller, as in the toolbar.
- Icons: Item, Tool, View and Animation have their own. Tabs of add-ons get a general icon and keep their name. Many tabs scroll.
- The small arrow beside the toolbar that opens the sidebar stays, in the same style: 28 x 44, rounded on the side away from the toolbar.

### How it works

- Tapping a tab opens it. Tapping the open tab goes back to only the tabs. ">" hides everything. The arrow, and Sidebar in the View menu, bring back the tabs.
- Opening a tab in portrait closes the layers panel, as today (`screen_layers_panel_ios.cc`). **Only the tabs don't need that**, so they can be shown together with the layers panel.
- One finger scrolls it, with the rules of step 9: no scroll bar, a swipe uses nothing, sideways changes a number, holding a section's handle reorders it.
- With Character Mode on, the Animation tab isn't there. It comes back with Character Mode off. If it was open, the first tab is open instead. Nothing in the file changes.
- The view gizmo and the buttons for zoom and pan stay clear of both bars, as they do today. The lists beside the toolbar open above the sidebar.
- **Files don't change for desktop.** The saved width of the region stays what it was unless the user changes it here. Look at how the toolbar does it (`WIDTH_IS_CHOSEN`).
- All sections and settings stay. Sidebars of other editors may stay as they are. Say in the plan which of them would get this look for free.

## Part B: Keys

The round button that step 9 hid comes back as a rounded square, with better names. The code is `GHOST_IOSModifierBelt.mm`.

### Look

- **Button:** 72 wide and 68 high including its border of 4, 8 from the right and from the bottom of the 3D view, directly below the toolbar and as wide as it. Icon (Command sign) above "Keys". Blue while open.
- **Open:** a rounded panel left of it, 6 away, with 3 x 2 keys of 108 x 60. Each key says **what it does** (14, semibold), and below it the Mac sign and name of the key (11, grey). Two lines for long names.
- The toolbar ends above the button, 8 away, and scrolls if it doesn't fit.
- It keeps above the timeline when that is shown, and follows the 3D view. Without a 3D view: the bottom right of the largest editor.

### Keys

Top row Shift, Control, Option. Bottom row **Undo** (Command Z), **Cancel** (Esc), **Done** (Return). **Command is left out**, Mani decided that. Undo does the same as the Undo icon in the bar on top, and is dimmed with it.

What Shift, Control and Option say depends on what they do at that moment. Starting point, from Blender's own keys:

| | Shift | Control | Option |
|---|---|---|---|
| Object Mode, a select tool | Add to selection | Remove | Pick from list |
| Edit Mode of a mesh, a select tool | Add to selection | Select path | Edge loop |
| Sculpt Mode, a brush | Smooth | Invert brush | Mask |
| Weight and vertex paint, a brush | Smooth | Invert brush | only the key's name |
| While something is being moved, turned or scaled | Precise | Snap | only the key's name |
| Knife | Midpoint | No snapping | only the key's name |

- **A name must always be true.** Check each one against `blender_default.py` and the running tool, also for other tools and modes. Where a key does nothing, or something that has no short name, show only the key's name, larger. Never guess.
- **"Remove" in Object Mode isn't true for a tap yet.** With box, circle and lasso, Control takes away. A tap with Control selects by the object's center. Make a tap with this on-screen key take the object out of the selection, without changing what Control does on a real keyboard. If that isn't clean, say so in the plan.
- Knife: Control ignores snapping, and Shift snaps to midpoints. Changing a name while a tool runs must not move the keys.
- The names can be translated and come from Blender. The button is a native view, so propose how they get there, for example like the state of the floating strip (`wm_strip_ios.cc`).

### How it works

- As before: tap for the next touch (blue outline), tap twice to keep it on until the next tap (solid blue, "Shift · on"), or hold it. Pencil and finger both. `GHOST_IOSModifierLatch.hh` stays as it is.
- Closing the panel, changing the mode, opening a file, leaving the app or connecting a keyboard lets go of every key.
- Whether it was open is remembered. It isn't dragged to other corners any more. If the toolbar is on the left, it is at the bottom left.
- It is **shown by default**, also for Mani, whose app may have "off" saved for On-Screen Keys. The switch in the Window and Help menu stays and hides it. It hides by itself while a keyboard is connected, as before.
- Touches on the button and the keys never reach Blender, and don't count as a finger on the view (see the two strip bugs in the work log). A key that is held with one finger while another one draws must still work: that is what it is for.
- The floating Cancel and Done stay. While the Keys panel is open they aren't shown a second time.
- Touch or Cursor and the user guide stay in the Window and Help menu.
- Update the pages in `docs-site` that explain the wrench.

## Tests

- Part A with the real layout, drawing sizes and hit testing: each tab, few and many sections, only the tabs, portrait and landscape, a smaller and a larger interface scale, both bars' ends measured in points, a touch below each bar and between them reaching the view, files in both directions, Character Mode on and off with Animation open.
- Part B: every name in the table against the real key maps, one touch, kept on and held, two fingers, each way of letting go, and the toolbar's height with and without the button.
- With `-fsanitize=address,undefined` where events are handled.

## Report

Update `docs/ipad-ui/work-log.md`. Give Mani a short summary in plain words, the measured sizes, and test steps that say what to tap. Name every changed folder.
