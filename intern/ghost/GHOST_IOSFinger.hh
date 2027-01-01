/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * What the iPad tells Blender about a finger, beyond the mouse events a finger becomes.
 *
 * A finger is no tablet, so the tablet data of its events is free to say so: the mode stays
 * #GHOST_kTabletModeNone and the pressure is one of the values below. That travels with each event,
 * in order. Events of a mouse, trackpad or Pencil never have these values.
 */

#pragma once

#include <cstdint>

/** A left button event of a finger that acts where it is (touch mode). */
constexpr float GHOST_IOS_FINGER = -1.0f;
/** The release when iPadOS took the finger away: nothing was lifted on purpose. */
constexpr float GHOST_IOS_FINGER_CANCELLED = -2.0f;
/** A pointer move: the finger has been resting here long enough to pick something up. */
constexpr float GHOST_IOS_FINGER_HELD = -3.0f;

/** Goes up each time a finger lands while no other one is down. */
uint64_t GHOST_IOSFinger_downCount();
/** Whether a finger or the Pencil is on the screen. */
bool GHOST_IOSFinger_isTouching();
/**
 * Set while Blender scrolls, or drags a value, with the finger that is down. A second finger then
 * ends that drag.
 */
void GHOST_IOSFinger_setClaimed(bool claimed);
/**
 * Whether a finger, the Pencil or a mouse holds the left button right now. Events still waiting to
 * be handled have happened already, so a release can be among them.
 */
bool GHOST_IOSPointer_isLeftDown();
