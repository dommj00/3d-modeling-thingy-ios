/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup gpu
 *
 * What happens on the iPad when the GPU stops a command buffer with an error. Only Metal is used
 * here, so it can be tested without Blender.
 */

#pragma once

#include <mutex>
#include <string>

#include <Metal/Metal.h>

namespace blender::gpu {

/**
 * The signal at the end of a command buffer never comes if the GPU stops it with an error, and
 * whoever waits for it, waits forever. This gives the signal when the command buffer is finished,
 * whether it succeeded or not. Never earlier, the GPU may still use its memory.
 */
inline void mtl_signal_when_finished_ios(id<MTLCommandBuffer> cmd_buf,
                                         id<MTLEvent> event,
                                         const uint64_t value)
{
  if (![event conformsToProtocol:@protocol(MTLSharedEvent)]) {
    return;
  }
  id<MTLSharedEvent> shared_event = static_cast<id<MTLSharedEvent>>(event);
  [cmd_buf addCompletedHandler:^(id<MTLCommandBuffer> /*cb*/) {
    /* The GPU can give the next signal between the check and the change, which then goes back to
     * this value. The handler of that next command buffer puts it right. */
    static std::mutex mutex;
    std::scoped_lock lock(mutex);
    if (shared_event.signaledValue < value) {
      shared_event.signaledValue = value;
    }
  }];
}

/** The same for each time that an error happens. */
inline std::string mtl_failure_kind_ios(NSError *error)
{
  return std::string(error.domain.UTF8String) + " " + std::to_string(error.code);
}

/** Code, description, and the encoders if Metal knows which one it was. */
inline std::string mtl_failure_text_ios(NSError *error)
{
  std::string text = "GPU error " + mtl_failure_kind_ios(error) + ": " +
                     error.localizedDescription.UTF8String + "\n";
  NSError *underlying = error.userInfo[NSUnderlyingErrorKey];
  if (underlying != nil) {
    text += "  Caused by: " + mtl_failure_kind_ios(underlying) + "\n";
  }
  NSArray<id<MTLCommandBufferEncoderInfo>> *encoders =
      error.userInfo[MTLCommandBufferEncoderInfoErrorKey];
  for (id<MTLCommandBufferEncoderInfo> encoder in encoders) {
    const char *state = "unknown";
    switch (encoder.errorState) {
      case MTLCommandEncoderErrorStateCompleted:
        state = "completed";
        break;
      case MTLCommandEncoderErrorStateAffected:
        state = "affected";
        break;
      case MTLCommandEncoderErrorStatePending:
        state = "not started";
        break;
      case MTLCommandEncoderErrorStateFaulted:
        state = "FAILED";
        break;
      default:
        break;
    }
    const char *label = encoder.label.length ? encoder.label.UTF8String : "(no name)";
    text += std::string("  ") + state + ": " + label + "\n";
  }
  return text;
}

/* Hooks. */

/**
 * After a few errors, Metal refuses everything else from the same queue until the app restarts.
 * All contexts share one, so without a new queue the screen would never be drawn again. This gives
 * the queue to use now, `queue` itself while that still works.
 */
id<MTLCommandQueue> mtl_queue_ios(id<MTLCommandQueue> queue);
/** A command buffer that can tell which encoder failed, where that is worth its cost. */
id<MTLCommandBuffer> mtl_command_buffer_new_ios(id<MTLCommandQueue> queue);
void mtl_encoder_name_ios(id<MTLCommandEncoder> encoder, const char *name);
/** Call it when a command buffer is finished. Writes a new kind of error to the log. */
bool mtl_command_buffer_failed_ios(id<MTLCommandBuffer> cmd_buf);

}  // namespace blender::gpu
