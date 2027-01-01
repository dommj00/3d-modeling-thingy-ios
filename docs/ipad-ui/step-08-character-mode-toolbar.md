# Step 8: Character Mode and a smaller toolbar

Read this whole file, then `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

**Order of work**

1. Update the work log (below).
2. Write one plan for Parts A, B and C, and **stop for approval**.
3. After approval, build all parts. Mani wants one iPad build.

**Nothing gets removed.** Character Mode hides the timeline until it is turned off.

## Update the work log first

Mani built steps 6 and 7 and tested them on the iPad in portrait on 2026-12-30: "everything works pretty smoothly", and the menus are good. His screenshot shows all icons, the Object menu below the bar, and the Material tab open with a plain dot. The dot may mean the thumbnail failed; he has not said if there is an error file. Unconfirmed: the large Preview, Render Image, two 3D views, and landscape.

## Mockup

Approved by Mani. Decode the pictures into your scratch folder, not the repo:

```sh
for f in character-off character-on-tools character-menu; do base64 -D -i docs/ipad-ui/mockups/$f.webp.b64 -o "$TMPDIR/$f.webp"; done
```

- `character-off`: the timeline at the bottom, the short toolbar.
- `character-on-tools`: the timeline hidden, the list of select tools open.
- `character-menu`: the switch in the Workspace and Scene menu.
- `layout.html`: source, updated for this step.

## Part A: Character Mode

- A switch named **Character Mode**, first in the Workspace and Scene menu, with its own icon and an On/Off pill as in the mockup. Tapping it changes the layout at once.
- **On:** the timeline is hidden, in every workspace. Its space goes to the editor above it. **Off:** it comes back with its size, settings and scroll position.
- **That is the only change for now.** More will be added later, so keep the check for "is it on" in one place.
- Off by default. The choice belongs to the app, not to a file, and stays after a restart.
- "The timeline" is an editor in Timeline mode (`SACTCONT_TIMELINE`). A dope sheet, graph editor or other animation editor stays. Say in the plan which built-in workspaces have a timeline, and what the screen looks like without it.
- A timeline that Mani opens himself while the mode is on must not vanish under his finger. Propose what happens.
- If the timeline is the only editor on a screen, it stays.
- Playback and keyframes keep working. The buttons in the timeline have no other place while it is hidden, which is fine: turning the mode off brings them back.
- **Files stay normal on desktop**, as with the layers panel. A file that is saved while the timeline is hidden must not lose it: not on desktop, not in a new window, not after New, Open or changing the workspace. Look at how `BKE_layers_panel_ios.hh` and `screen_layers_panel_ios.cc` do this, and reuse what fits.
- It must work together with the layers panel, open or hidden, in any order, and with rotation, a maximized editor and full screen.

## Part B: The right toolbar

- **Size:** buttons about 64 points wide and 60 high, so nearly square. They are about 96 wide today. Icons about 24 points, names about 11. The touch area is the whole button.
- Names must stay readable. A long one, such as Breakdowner, may use two lines or get a bit smaller, but is not cut off. `TEXT_WIDTH_MIN` in `space_toolsystem_ios.py` hides names below a width of 75, so check it.
- **Length:** the dark bar ends just after the last button, with rounded corners and a small gap to the edge of the screen and to the row above. The 3D view and its grid are visible below it, and to its right.
- **Below the bar the 3D view works normally:** tapping, drawing, sculpting and all gestures.
- If the buttons don't fit, the bar ends at the bottom of the view and scrolls, as today. Think of Sculpt Mode and landscape.
- Cause of the full-length bar: step 4 made `regions.sidebars.back` opaque (`BKE_theme_ios.hh`). The sidebar and the settings tabs use the same color and must stay opaque.
- The width must also change for people who already have the wider toolbar saved, once, without undoing a width they choose later.
- The navigation gizmo and other things in the corner of the 3D view must not end up below the bar.
- Other editors with a toolbar get the same style.

### New buttons at the end

**Duplicate, Mirror and Delete**, in their own group after the last tool, as in the mockup: yellow, yellow and red icons.

- These are actions, not tools. A tap does it once, and the active tool stays what it was. They are never shown as selected.
- Dimmed when nothing is selected or the mode has no such action.
- **Duplicate:** the same as Duplicate in the menu of the current mode. The copy must not jump to the finger: propose how it moves after the tap, since the finger is on the toolbar.
- **Mirror:** needs an axis. Propose a small list with X, Y and Z, like a tool group.
- **Delete:** in Object Mode the same as Delete in the Object menu. In Edit Mode it needs a choice, so open the same list as the Delete menu there. One Undo brings everything back.
- List in the plan which modes get which buttons. Leave a button out of a mode where it makes no sense, such as painting.
- With two 3D views, they work on the view that the toolbar belongs to.

## Part C: The list of tools beside the toolbar

This is what opens from a button with a corner arrow.

- **Width:** the same buttons as in the toolbar, so the list is about 78 points wide. It became as wide as a menu in step 5, because `dropdown_min_width_ios()` doesn't leave out fly-outs (`BLOCK_POPUP_HOLD`).
- Icon and name are centered in every button, also in the blue one. The tick pushes them to the left today and isn't in the mockup.
- **Don't change which tool is marked.** Mani wants that as it is.
- **Drawing fault:** a thin strip around the blue button is see-through. The 3D view and parts of the navigation gizmo are visible there. It should be the black of the list.

## Tests

- Character Mode: on and off in every built-in workspace, saving and opening a file in both states, two windows, with the layers panel in both states, portrait and landscape. After off, the layout equals the one before on.
- Toolbar: its length for every mode in 820x1180 and 1180x820, taps just below and beside it, scrolling when it is full.
- The new buttons: in every mode, with and without a selection, undo, and the active tool afterwards.

## Report

Update `docs/ipad-ui/work-log.md`. Give Mani a short summary in plain words, and test steps that say which icon to tap. Name every changed folder.
