#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Typing with the on-screen keyboard: Blender's text field and the hidden field of UIKit must hold the same text,
cursor and selection. Runs the real methods of the window and the real text editing of Blender together."""
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
REPOSITORY = HERE.parents[2]
GHOST = REPOSITORY / 'intern' / 'ghost'
WINDOW = GHOST / 'intern' / 'GHOST_WindowIOS.mm'
HANDLERS = REPOSITORY / 'source' / 'blender' / 'editors' / 'interface' / 'interface_handlers.cc'
HEADER = GHOST / 'GHOST_IOSTextInput.hh'
COMPILER = shutil.which('clang++')


def cut(path, start, end='\n}\n'):
    text = path.read_text(encoding='utf-8')
    begin = text.rindex('\n' + start) + 1
    return text[begin:text.index(end, begin) + len(end)]


def cut_optional(path, start):
    return cut(path, start) if '\n' + start in path.read_text(encoding='utf-8') else ''


def program(scenarios):
    methods = [cut(WINDOW, start) for start in (
        '- (void)handleKeyboardEditChange:', '- (void)generateKeyboardReturnEvent\n',
        '- (void)generateKeyboardCompletionEvent:(GHOST_TKey)key\n{', '- (void)handleKeyboardEditEnd:',
        '- (void)handleDoneButton', '- (void)handleCancelButton',
        '- (void)setupKeyboard:(const GHOST_KeyboardProperties &)keyboard_properties\n{',
        '- (void)applyKeyboardSelection:(const GHOST_KeyboardProperties &)keyboard_properties\n{',
        '- (GHOST_TSuccess)popupOnscreenKeyboard:(const GHOST_KeyboardProperties &)keyboard_properties\n{',
        '- (GHOST_TSuccess)hideOnscreenKeyboard\n{', '- (const char *)getLastKeyboardString')]
    methods += [cut_optional(WINDOW, start) for start in (
        '- (BOOL)textField:', '- (void)textFieldDidChangeSelection:', '- (NSRange)keyboardSelection',
        '- (void)rememberKeyboardText', '- (void)generateTextEdit:', '- (bool)takeTextEdit:',
        '- (void)showBlenderText:', '- (void)applyKeyboardKind\n', '- (void)useNumberPad:',
        '- (void)handlePadButton', '- (void)numberPadInsert:', '- (void)numberPadDelete\n', '- (void)numberPadDone\n',
        '- (void)numberPadUndo\n', '- (void)numberPadKeyboard\n')]
    declarations = [method.split('\n{')[0] + ';' for method in methods if method]
    blender = [cut(HANDLERS, start) for start in (
        'static bool textedit_delete_selection(', 'static void textedit_set_cursor_select(',
        'static bool textedit_insert_buf(', 'static bool textedit_delete(Button *but,')]
    blender += [cut_optional(HANDLERS, start) for start in (
        'static bool textedit_keyboard_change_ios(', 'static void textedit_keyboard_show_ios(')]
    editing = cut(HANDLERS, 'static int do_but_textedit(\n')
    selecting = cut(HANDLERS, 'static int do_but_textedit_select(\n')
    end = cut(HANDLERS, 'static void textedit_end(bContext *C, Button *but, HandleButtonData *data)\n{')
    start = end.index('  GHOST_ISystem *ghost_system = GHOST_ISystem::getSystem();')
    end_block = end[start:end.index('  if (but) {\n    if (but_is_utf8(but))')]
    drain = end[end.index('ED_workspace_status_text(C, nullptr);') + len('ED_workspace_status_text(C, nullptr);'):start]
    header = HEADER.read_text(encoding='utf-8').replace('#pragma once', '') if HEADER.exists() else ''
    functions = ''.join(cut_optional(WINDOW, start) for start in (
        'bool GHOST_IOSTextInput_take(', 'void GHOST_IOSTextInput_show('))
    functions = functions.replace('static_cast<GHOST_WindowIOS *>(static_cast<GHOST_IWindow *>(ghostwin))->rootWindow',
                                  'ui_window')
    ivars = ''
    text = WINDOW.read_text(encoding='utf-8')
    if '/* What the native field last held.' in text:
        begin = text.index('  /* What the native field last held.')
        ivars = text[begin:text.index('\n\n', begin)]
    source = (HERE / 'text_input_ios_runtime.mm').read_text(encoding='utf-8')
    for marker, value in (
            ('GHOST_HEADER', header), ('GHOST_IVARS', ivars), ('GHOST_DECLARATIONS', '\n'.join(declarations)),
            ('GHOST_METHODS', ''.join(methods)), ('GHOST_FUNCTIONS', functions),
            ('BLENDER', ''.join(blender) + 'static int do_but_textedit_select(bContext *C, Block *block, '
             'Button *but, HandleButtonData *data, const wmEvent *event);\n' + editing +
             selecting.split('  switch (event->type) {\n    case TIMER:')[0] + SELECT),
            ('END_BLOCK', drain + end_block), ('SCENARIOS', scenarios)):
        source = source.replace(f'/* @{marker}@ */', value)
    return source


# `do_but_textedit_select` without the scrolling of text boxes, which needs a window.
SELECT = r'''
  switch (event->type) {
    case MOUSEMOVE: {
      textedit_set_cursor_select(but, data, float2(event->xy));
      retval = WM_UI_HANDLER_BREAK;
      break;
    }
    case LEFTMOUSE:
      if (event->val == KM_RELEASE) {
        button_activate_state(C, but, BUTTON_STATE_TEXT_EDITING);
      }
      retval = WM_UI_HANDLER_BREAK;
      break;
@SELECT_REST@
'''


def select_rest():
    text = cut(HANDLERS, 'static int do_but_textedit_select(\n')
    return text[text.index('    default: {\n      break;\n    }\n  }\n\n  if (retval == WM_UI_HANDLER_BREAK)'):]


SCENARIOS = r'''
    UITextField *field = ui_window->text_field;
    scenario = "the keyboard's cut, copy and paste buttons come back after the pad";
    NSArray *leading = field.inputAssistantItem.leadingBarButtonGroups;
    NSArray *trailing = field.inputAssistantItem.trailingBarButtonGroups;
    begin("2");
    EXPECT(std::to_string(field.inputAssistantItem.leadingBarButtonGroups.count), "0");
    done();
    begin("Cube", ButtonType::Text);
    EXPECT(std::to_string([field.inputAssistantItem.leadingBarButtonGroups isEqual:leading]), "1");
    EXPECT(std::to_string([field.inputAssistantItem.trailingBarButtonGroups isEqual:trailing]), "1");
    done();
    begin("3");
    [ui_window numberPadKeyboard];
    EXPECT(std::to_string([field.inputAssistantItem.leadingBarButtonGroups isEqual:leading]), "1");
    [ui_window handlePadButton];
    EXPECT(std::to_string(field.inputAssistantItem.trailingBarButtonGroups.count), "0");
    [ui_window numberPadKeyboard];
    EXPECT(std::to_string([field.inputAssistantItem.trailingBarButtonGroups isEqual:trailing]), "1");
    done();

    scenario = "a number field starts with the pad, a name with the full keyboard";
    begin("2");
    EXPECT(std::to_string(field.inputView != nil), "1");
    EXPECT(std::to_string(field.inputAccessoryView == nil), "1");
    done();
    begin("Cube", ButtonType::Text);
    EXPECT(std::to_string(field.inputView == nil), "1");
    EXPECT(std::to_string(field.inputAccessoryView != nil), "1");
    EXPECT(std::to_string(ui_window->toolbar->number), "0");
    done();

    scenario = "typing on the pad replaces the selection, and deletes";
    begin("6");
    [ui_window numberPadInsert:@"1"]; [ui_window numberPadInsert:@"."]; [ui_window numberPadInsert:@"5"];
    [ui_window numberPadDelete]; [ui_window numberPadInsert:@"2"]; run();
    [ui_window numberPadDone]; run();
    EXPECT(committed, "1.2");

    scenario = "Undo on the pad";
    begin("6");
    [ui_window numberPadInsert:@"9"]; run();
    [ui_window numberPadUndo]; run();
    EXPECT(committed, "<cancelled>");

    scenario = "the full keyboard gets Blender's text, and 123 goes back";
    begin("6");
    [ui_window numberPadInsert:@"0"]; [ui_window numberPadInsert:@"."]; [ui_window numberPadInsert:@"5"];
    run();
    ui_window->text_field_stale = true; /* As after a key of a hardware keyboard. */
    [ui_window numberPadKeyboard];
    EXPECT(std::to_string(field.inputView == nil), "1");
    EXPECT(std::to_string(ui_window->toolbar->number), "1");
    EXPECT(shown(), "0.5");
    type("*3"); run(); SAME();
    [ui_window handlePadButton];
    EXPECT(std::to_string(field.inputView != nil), "1");
    [ui_window numberPadDone]; run();
    EXPECT(committed, "0.5*3");

    scenario = "the Tab key of the keyboard is Tab to Blender, and types nothing";
    begin("6");
    [ui_window numberPadKeyboard];
    type("\t");
    EXPECT(std::to_string(queue.size() == 2 && queue.front().type == EVT_TABKEY), "1");
    queue.clear();

    scenario = "the field reached with Tab keeps the full keyboard, the next one tapped does not";
    ui_window->field_info.from_tab = true;
    begin("7");
    EXPECT(std::to_string(field.inputView == nil), "1");
    done();
    ui_window->field_info.from_tab = false;
    begin("8");
    EXPECT(std::to_string(field.inputView != nil), "1");
    done();

    scenario = "change the last digit";
    begin("0.388237");
    EXPECT(selected(), "0.388237");
    tap(8); run(); SAME(); CURSOR(8);
    erase(); type("8"); run(); SAME();
    done();
    EXPECT(committed, "0.388238");

    scenario = "change a digit in the middle";
    begin("0.388237");
    tap(5); run(); CURSOR(5);
    erase(); run(); SAME(); type("9"); run(); SAME();
    done();
    EXPECT(committed, "0.389237");

    scenario = "delete one digit";
    begin("0.388237");
    tap(4); run();
    erase(); run(); SAME();
    done();
    EXPECT(committed, "0.38237");

    scenario = "replace everything after the first tap";
    begin("0.388237");
    type("2"); type("."); type("5"); run(); SAME();
    done();
    EXPECT(committed, "2.5");

    scenario = "quick keys right after moving the cursor, before Blender has seen the tap";
    begin("0.388237");
    tap(2); type("7"); type("7"); type("1"); run();
    EXPECT(std::string(but.editstr), "0.771388237");
    SAME(); CURSOR(5);
    done();
    EXPECT(committed, "0.771388237");

    scenario = "typing and tapping in turn without waiting";
    begin("abcdef", ButtonType::Text);
    tap(1); run(); type("1"); type("2"); tap(6); run(); type("3"); run(); SAME();
    done();
    EXPECT(committed, "a12bcd3ef");

    scenario = "cursor moved with the space bar, then cut and paste";
    begin("Cube.001", ButtonType::Text);
    slide_cursor(4); run(); EXPECT(std::to_string(but.pos), "4");
    type("s"); run(); SAME();
    [ui_window->text_field moveSelection:0 to:5]; run(); SAME();
    erase(); run(); SAME();
    slide_cursor(4); type("Big cube"); run(); SAME();
    done();
    EXPECT(committed, ".001Big cube");

    scenario = "drag selects a part";
    begin("0.388237");
    drag(2, 5); run(); SAME(); EXPECT(selected(), "388");
    type("1"); run(); SAME();
    done();
    EXPECT(committed, "0.1237");

    scenario = "double tap selects a part";
    begin("12.5*cm", ButtonType::Num);
    tap(1); run(); double_tap(1); run(); SAME(); EXPECT(selected(), "12");
    type("30"); run(); SAME();
    done();
    EXPECT(committed, "30.5*cm");

    scenario = "a degree sign and an emoji in a name";
    begin("A\xc2\xb0\xf0\x9f\x8e\x88Z", ButtonType::Text);
    EXPECT(selected(), "A\xc2\xb0\xf0\x9f\x8e\x88Z");
    tap(3); run(); SAME(); CURSOR(4);
    type("b"); run(); SAME();
    tap(2); run(); CURSOR(2); erase(); run(); SAME();
    drag(1, 2); run(); SAME(); EXPECT(selected(), "\xf0\x9f\x8e\x88");
    type("\xc2\xb0"); run(); SAME();
    slide_cursor(3); run(); erase(); run(); SAME();
    done();
    EXPECT(committed, "A\xc2\xb0Z");

    scenario = "an emoji is deleted by the keyboard";
    begin("x\xf0\x9f\x8e\x88y", ButtonType::Text);
    tap(2); run(); CURSOR(3); erase(); run(); SAME();
    done();
    EXPECT(committed, "xy");

    scenario = "a change away from the cursor, as dictation and suggestions make";
    begin("teh cube", ButtonType::Text);
    tap(8); run(); [ui_window->text_field replace:NSMakeRange(0, 3) with:@"the"]; run(); SAME();
    done();
    EXPECT(committed, "the cube");

    scenario = "lines stay in a text box and are dropped elsewhere";
    begin("ab", ButtonType::TextBox);
    tap(1); run(); type("\n"); run(); SAME();
    done();
    EXPECT(committed, "a\nb");
    begin("ab", ButtonType::Text);
    tap(1); run(); type("x\ny"); run(); SAME();
    done();
    EXPECT(committed, "axyb");

    scenario = "cancel";
    begin("0.388237");
    tap(8); run(); erase(); type("9"); run();
    [ui_window handleCancelButton]; run();
    EXPECT(committed, "<cancelled>");

    scenario = "closed with the keyboard's own key";
    begin("0.388237");
    tap(8); run(); erase(); type("9");
    [ui_window handleKeyboardEditEnd:ui_window->text_field]; run();
    EXPECT(committed, "0.388239");

    scenario = "tap outside the field, with keys still waiting";
    begin("0.388237");
    tap(8); run(); erase(); type("9");
    mouse(LEFTMOUSE, KM_PRESS, 2, 100); run();
    EXPECT(committed, "0.388239");

    scenario = "a key while a finger drags";
    begin("abc", ButtonType::Text);
    mouse(LEFTMOUSE, KM_PRESS, 3); run(); type("d"); run();
    done();
    EXPECT(committed, "abcd");

    scenario = "keys from a hardware keyboard leave the native field alone (#69)";
    begin("abc", ButtonType::Text);
    ui_window->text_field_stale = true;
    /* The tap moves Blender's cursor, and nothing is written to the native field. */
    tap(1); run(); CURSOR(0);
    done();
    EXPECT(committed, "abc");
'''


@unittest.skipUnless(COMPILER and platform.system() == 'Darwin', 'requires clang and Foundation')
class TextInputTests(unittest.TestCase):
    def test_both_copies_of_the_text_stay_the_same(self):
        with tempfile.TemporaryDirectory(prefix='blender-text-input-') as directory:
            root = Path(directory)
            (root / 'main.mm').write_text(program(SCENARIOS).replace('@SELECT_REST@', select_rest()), encoding='utf-8')
            build = subprocess.run([COMPILER, '-std=c++20', '-w', '-g', '-fsanitize=address,undefined',
                                    '-fno-sanitize-recover=all', str(root / 'main.mm'), '-framework', 'Foundation', '-framework', 'CoreGraphics',
                                    '-o', str(root / 'main')], capture_output=True, text=True, timeout=300)
            self.assertEqual(build.returncode, 0, build.stderr)
            result = subprocess.run([str(root / 'main')], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout[:5000] + result.stderr[:3000])


if __name__ == '__main__':
    unittest.main()
