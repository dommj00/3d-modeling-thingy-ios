# Step 13: Number pad for number fields

Read this whole file, then the end of `docs/ipad-ui/work-log.md`. The roles, rules and environment in `docs/ipad-ui/step-01-audit.md` still apply (no git commands, targeted edits, `*_ios` files, no iPad builds). Its "read-only" limit does not.

Add to the work log: Mani tested step 12 on the iPad on 2027-01-01: "Everything works perfectly." Typing on a hardware keyboard was not mentioned.

Mani wants a number pad instead of the full keyboard when a number field is edited. **The mockup is approved:** `docs/ipad-ui/mockups/number-pad.html` has every value (1 CSS pixel = 1 point, each screen is 820 x 1180), `number-pad.webp.b64` is the picture. In the real app the field is in the Item panel, with the pad beside it. Build it as drawn. If something can't match, stop and ask Mani first.

The notes about the code come from reading commit `43e7abb4`, not from running it. If one is wrong, say so. Tests must take the path the app takes and fail with the current code first.

## What it does

| Key | Does |
|---|---|
| 0 to 9, `.`, `−` | Types at Blender's cursor, or replaces the selection. `−` types `-` |
| ⌫ | Deletes the selection or one character. Holding it repeats |
| **Done** | Keeps the value and closes the pad |
| **Undo** | Brings back the value from before the edit and closes the pad. It is what Cancel does today (Escape), with another name. It is not Blender's undo, and adds no undo step |
| Keyboard | The pad goes away and the full keyboard comes up. The text typed so far, the cursor and the edit stay |
| **123**, above the full keyboard | The other way around. Only for number fields |

- It opens for every field that edits a number (`is_num_but` in `textedit_begin()`), in every editor, menu, dialog and window. Text, names, search and text boxes keep the full keyboard, without "123".
- Each number field starts with the pad, also after the full keyboard was used for the one before. Going to the next field with Tab on the full keyboard keeps the full keyboard.
- Tapping outside the pad and the field keeps the value, as today. Tapping another number field keeps the value and edits that one: the pad must not flash closed and open.
- Dragging a field sideways still changes its value without a pad.
- A hardware keyboard still types into the field while the pad is open, also mixed with taps on the pad. Return and Escape work as today.
- Expressions, units and drivers must keep working through the full keyboard. **No Blender feature goes away.**

## Look

- Colors from `GHOST_IOSColors.hh`; the digit keys are `0x3a3d43`. Pad 278 wide, 10 around, 6 between, keys 54 high, corners 16 and 10.
- A key gets lighter while pressed. Every key has an accessibility label ("Delete", "Minus", "Full keyboard") and an identifier for tests.
- **Above the full keyboard**, the bar gets the app's colors and buttons, as drawn: for a number field "Undo", "123", the value, "Done". For text fields "Cancel" stays, with the same new look. The name and the value stay readable when they are long.
- The full keyboard is always dark (`UIKeyboardAppearanceDark`). Its keys are Apple's and stay as they are.

## Where it opens

- **It never covers the field being edited.** It goes beside the panel, menu or dialog that holds the field, 8 away: to the left if it fits, otherwise to the right, otherwise below or above the field. For a field in a header or a bar: below the bar, or above it if the bar is at the bottom.
- Up and down: as close to the field as fits in the window, clear of the view gizmo and the zoom, pan, camera and grid buttons if there is room. In the picture it is right below those buttons.
- It stays inside the safe area, also in a small window, in landscape and on an iPhone.
- It stays where it is for the next field, unless it would cover it. After turning the iPad or resizing the window it is placed again.
- It is above everything Blender draws, and above the Keys window if they meet.

`GHOST_KeyboardProperties` has the rectangle of the field, but not that of the panel around it. That one has to be added.

## Code notes

- `textedit_begin()` in `interface_handlers.cc` always asks for `ascii_keyboard_type`, and `setupKeyboard:` in `GHOST_WindowIOS.mm` ignores the type. `decimal_numpad_keyboard_type` exists and nothing on iOS uses it. Apple's own decimal pad is not what Mani wants: on an iPad it is full width or a popover, without Done and minus.
- **Typing:** the simplest safe way is probably `generateTextEdit:` with `Insert` and `Backspace` (`GHOST_IOSTextInput.hh`). Those work at Blender's own cursor and take their turn with other input. Keys held in the Keys window then don't change what a digit does. Don't type through the hidden native field: its copy is out of date once a hardware key was used (`text_field_stale`).
- **Changing to the full keyboard:** the native field must first have Blender's current text and selection, also when `text_field_stale` is set. `showBlenderText:` returns early in that case. Edits that are still waiting must not be lost.
- **Showing no keyboard:** an empty `inputView` on the hidden `text_field` keeps the edit, hardware keys and `onscreen_keyboard_active` as they are. Then `reloadInputViews` changes between the two. The bar belongs to the full keyboard only. Check that iPadOS shows no leftover shortcut bar, and that nothing in between ends the edit: `handleKeyboardEditEnd:` sends Return.
- **Done and Undo** can use `handleDoneButton` and `handleCancelButton`.
- **Touches on the pad must never reach Blender**, or Blender sees a tap outside the field and ends the edit. The Keys window has the same need: see every use of `GHOST_IOSModifierBelt_containsView`, and `beganOnStrip:`. That goes for a finger, the Pencil, a mouse or trackpad, and the on-screen pointer. Gaps between keys count as the pad. Menus that close when the pointer leaves them must stay open.
- The pad closes whenever the edit ends for any reason: a closed window, an opened file, the app in the background, a field that goes away.
- New code goes in its own `GHOST_IOSNumberPad.{hh,mm}`.
- `test_every_blender_field_uses_the_full_expression_keyboard` describes the old behavior. Change it to the new rule, don't just delete it.

## Check in the simulator

Add a case `number-pad` to `simulator_ui_suite.py`, portrait and landscape:

1. Location X in the Item panel: `-2.5` and Done gives -2.5 in the unit of the scene. Again with Undo: the value is exactly what it was, and no undo step is added.
2. `1`, `.`, `5`, ⌫, `2`, Done gives 1.2. The first digit replaces the old value.
3. Type `0.5`, go to the full keyboard, type `*3`, back with "123", then Done: 1.5.
4. A tap outside keeps the value. A tap on Location Y goes on there.
5. A field in the settings on the left, one in the top bar (brush size), one in a dialog and one in a menu: the field is never covered, and the dialog or menu stays open.
6. A whole number field and an angle. Type `.` in the whole number field: Blender decides what it means, as today.
7. A hardware key, then a pad key, then the full keyboard: nothing lost or doubled.
8. A name field opens the full keyboard, without "123".
9. Turning the iPad while the pad is open.

Save screenshots of 1, 3 and 5 outside the repository, and compare the first two with the mockup, side by side. List every difference.

Run the full test suite once at the end, and the `file-screen`, `save-sheet` and `modifier-belt` cases, because they share the code for touches and keys. Update the work log and `docs-site`. No git commands and no iPad device builds.
