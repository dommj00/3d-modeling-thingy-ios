/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 *
 * The on-screen keyboard of the iPad types into a hidden native field, and Blender draws its own.
 * Blender's text is the one that counts. Every change of the native field is kept here as a change
 * at Blender's cursor, and announced with a key press without text, so it takes its turn between
 * taps and other keys. When Blender moves its cursor or changes the text by itself, it shows that
 * to the native field, unless the field has changes that Blender has not taken yet.
 *
 * Positions are byte offsets of UTF-8 text, as Blender counts them.
 */

#pragma once

#include <algorithm>
#include <cstring>
#include <string>

struct GHOST_IOSTextEdit {
  enum class Kind {
    /** `text` replaces the selection, or goes in at the cursor. */
    Insert,
    /** The selection is deleted, or the character before the cursor. */
    Backspace,
    /** `text` replaces what is from `start` to `end`. */
    Replace,
    /** Only the selection changes, to `start` and `end`. */
    Select,
  };
  Kind kind = Kind::Insert;
  int start = 0, end = 0;
  std::string text;
};

/** For a field of one line: no line breaks or other control characters. */
inline void GHOST_IOSTextEdit_one_line(GHOST_IOSTextEdit &edit)
{
  const auto is_control = [](const char c) {
    return (static_cast<unsigned char>(c) < 32) || c == 127;
  };
  edit.text.erase(std::remove_if(edit.text.begin(), edit.text.end(), is_control), edit.text.end());
}

/**
 * The part of Blender's text that a change is about.
 *
 * \param str: Blender's text.
 * \param pos: Its cursor, used while nothing is selected.
 * \param selsta, selend: Its selection, which becomes the part to change.
 */
inline void GHOST_IOSTextEdit_place(
    const GHOST_IOSTextEdit &edit, const char *str, const int pos, int *selsta, int *selend)
{
  const int len = int(strlen(str));
  /* Never inside a character. */
  const auto boundary = [&](int at) {
    at = std::clamp(at, 0, len);
    while (at > 0 && at < len && (str[at] & 0xc0) == 0x80) {
      at--;
    }
    return at;
  };
  int start = *selsta, end = *selend;
  if (start == end) {
    start = end = pos;
  }
  if (edit.kind == GHOST_IOSTextEdit::Kind::Replace || edit.kind == GHOST_IOSTextEdit::Kind::Select)
  {
    start = edit.start;
    end = edit.end;
  }
  start = boundary(start);
  end = std::max(start, boundary(end));
  if (edit.kind == GHOST_IOSTextEdit::Kind::Backspace && start == end && start > 0) {
    start = boundary(start - 1);
  }
  *selsta = start;
  *selend = end;
}

#ifdef __OBJC__
#  import <Foundation/Foundation.h>

/** Byte offset of a position of the native field, which counts UTF-16 units. */
inline int GHOST_IOSText_offset(NSString *text, NSUInteger index)
{
  index = std::min(index, text.length);
  if (index > 0 && index < text.length && CFStringIsSurrogateLowCharacter([text characterAtIndex:index]))
  {
    index--;
  }
  return int([[text substringToIndex:index] lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);
}

/** And the other way around. */
inline NSUInteger GHOST_IOSText_index(const char *str, int offset)
{
  const int len = int(strlen(str));
  offset = std::clamp(offset, 0, len);
  while (offset > 0 && offset < len && (str[offset] & 0xc0) == 0x80) {
    offset--;
  }
  NSString *before = [[NSString alloc] initWithBytes:str
                                              length:offset
                                            encoding:NSUTF8StringEncoding];
  const NSUInteger index = before.length;
  [before release];
  return index;
}

inline std::string GHOST_IOSText_utf8(NSString *text)
{
  const char *utf8 = text.UTF8String;
  return utf8 ? utf8 : "";
}

/** What was done to get from `before`, with `selection`, to `after`. */
inline GHOST_IOSTextEdit GHOST_IOSTextEdit_between(NSString *before,
                                                   const NSRange selection,
                                                   NSString *after)
{
  GHOST_IOSTextEdit edit;
  const NSUInteger from = std::min(selection.location, before.length);
  const NSUInteger to = std::min(NSMaxRange(selection), before.length);
  const NSUInteger rest = before.length - to;
  /* Typing, pasting, cutting and dictating replace the selection. */
  if (after.length >= from + rest && (to > from || after.length > from + rest) &&
      /* Not `hasPrefix`, which is false for an empty string. */
      [[after substringToIndex:from] isEqualToString:[before substringToIndex:from]] &&
      [[after substringFromIndex:after.length - rest] isEqualToString:[before substringFromIndex:to]])
  {
    edit.text = GHOST_IOSText_utf8(
        [after substringWithRange:NSMakeRange(from, after.length - from - rest)]);
    return edit;
  }
  /* Delete takes one character. */
  if (from == to && from > 0) {
    NSUInteger last = from - 1;
    if (last > 0 && CFStringIsSurrogateLowCharacter([before characterAtIndex:last])) {
      last--;
    }
    if ([after isEqualToString:[before stringByReplacingCharactersInRange:NSMakeRange(last, from - last)
                                                              withString:@""]])
    {
      edit.kind = GHOST_IOSTextEdit::Kind::Backspace;
      return edit;
    }
  }
  /* Anything else: the part between what both begin and end with. */
  const NSUInteger shortest = std::min(before.length, after.length);
  NSUInteger first = 0;
  while (first < shortest && [before characterAtIndex:first] == [after characterAtIndex:first]) {
    first++;
  }
  if (first > 0 && CFStringIsSurrogateHighCharacter([before characterAtIndex:first - 1])) {
    first--;
  }
  NSUInteger same = 0;
  while (same < shortest - first && [before characterAtIndex:before.length - same - 1] ==
                                        [after characterAtIndex:after.length - same - 1])
  {
    same++;
  }
  if (same > 0 && CFStringIsSurrogateLowCharacter([before characterAtIndex:before.length - same])) {
    same--;
  }
  edit.kind = GHOST_IOSTextEdit::Kind::Replace;
  edit.start = GHOST_IOSText_offset(before, first);
  edit.end = GHOST_IOSText_offset(before, before.length - same);
  edit.text = GHOST_IOSText_utf8(
      [after substringWithRange:NSMakeRange(first, after.length - same - first)]);
  return edit;
}
#endif

/** The oldest change of the native field that Blender has not taken. \return false if none. */
bool GHOST_IOSTextInput_take(void *ghostwin, GHOST_IOSTextEdit &r_edit);
/** Blender's text and selection, shown to the native field. */
void GHOST_IOSTextInput_show(void *ghostwin, const char *text, int selsta, int selend);
