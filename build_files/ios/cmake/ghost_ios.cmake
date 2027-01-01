# SPDX-FileCopyrightText: 2026 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

list(APPEND SRC
  intern/GHOST_ContextIOS.hh
  intern/GHOST_ContextIOS.mm
  intern/GHOST_EventTouch.hh
  intern/GHOST_IOSFileAccess.hh
  intern/GHOST_IOSFileAccess.mm
  intern/GHOST_IOSFileDrop.hh
  intern/GHOST_IOSFileDrop.mm
  intern/GHOST_IOSFileDropLoad.mm
  intern/GHOST_IOSInputTuning.hh
  GHOST_IOSFileScreen.hh
  intern/GHOST_IOSFileScreen.mm
  GHOST_IOSSaveSheet.hh
  intern/GHOST_IOSSaveSheet.mm
  intern/GHOST_IOSEventHold.hh
  intern/GHOST_IOSKeyLayout.hh
  intern/GHOST_IOSColors.hh
  intern/GHOST_IOSModifierBelt.hh
  intern/GHOST_IOSModifierBelt.mm
  intern/GHOST_IOSModifierLatch.hh
  GHOST_IOSNumberPad.hh
  intern/GHOST_IOSNumberPad.mm
  GHOST_IOSFinger.hh
  GHOST_IOSKeys.hh
  GHOST_IOSStrip.hh
  GHOST_IOSTextInput.hh
  intern/GHOST_IOSStrip.mm
  intern/GHOST_IOSPencilContact.hh
  intern/GHOST_IOSSettingsLocation.hh
  intern/GHOST_IOSSettingsLocation.mm
  intern/GHOST_IOSTouchMode.hh
  intern/GHOST_IOSTouchMode.mm
  intern/GHOST_IOSTrackpadPinch.hh
  intern/GHOST_IOSVirtualPointer.hh
  intern/GHOST_IOSVirtualPointer.mm
  intern/GHOST_IOSVirtualPointerState.hh
  intern/GHOST_SystemIOS.hh
  intern/GHOST_SystemIOS.mm
  intern/GHOST_SystemPathsCocoa.hh
  intern/GHOST_SystemPathsIOS.mm
  intern/GHOST_WindowIOS.hh
  intern/GHOST_WindowIOS.mm
)

add_definitions(
  -DGHOST_PLATFORM_SYSTEM_HEADER=\"GHOST_SystemIOS.hh\"
  -DGHOST_PLATFORM_SYSTEM_CLASS=GHOST_SystemIOS
  -DGHOST_PLATFORM_SYSTEM_NAME=\"IOS\"
)
