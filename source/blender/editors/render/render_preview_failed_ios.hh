/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edrend
 *
 * Which previews the GPU of the iPad could not render, and what is shown instead. Only plain data,
 * so it can be tested without a window.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <string>

namespace blender::preview_ios {

/**
 * Small thumbnails that failed. They are not tried again until the app starts again: each try
 * could stop the screen for seconds. Used by the job and by the main thread.
 */
class FailedThumbnails {
  std::mutex mutex_;
  std::set<uint32_t> uids_;
  std::set<std::string> names_;

  /** A file that is opened again has other numbers. One that was never saved has no name. */
  static std::string name_in_file(const std::string &file, const std::string &name)
  {
    return file.empty() ? "" : file + "\n" + name;
  }

 public:
  void add(const uint32_t session_uid, const std::string &file, const std::string &name)
  {
    std::scoped_lock lock(mutex_);
    uids_.insert(session_uid);
    if (!file.empty()) {
      names_.insert(name_in_file(file, name));
    }
  }

  bool contains(const uint32_t session_uid, const std::string &file, const std::string &name)
  {
    std::scoped_lock lock(mutex_);
    return uids_.count(session_uid) || names_.count(name_in_file(file, name));
  }
};

/** What the large Preview panel does for something that it could not render. */
enum class LargePreview {
  /** As always. */
  Normal,
  /** Shows the message and starts nothing, not even when the material is changed. */
  Message,
  /** The panel was opened again: render once more. */
  Retry,
};

class FailedLargePreviews {
  std::mutex mutex_;
  /** True for those to try again. */
  std::map<uint32_t, bool> retry_;

 public:
  void add(const uint32_t session_uid)
  {
    std::scoped_lock lock(mutex_);
    retry_[session_uid] = false;
  }

  void panel_opened()
  {
    std::scoped_lock lock(mutex_);
    for (auto &item : retry_) {
      item.second = true;
    }
  }

  LargePreview draw(const uint32_t session_uid)
  {
    std::scoped_lock lock(mutex_);
    const auto item = retry_.find(session_uid);
    if (item == retry_.end()) {
      return LargePreview::Normal;
    }
    if (!item->second) {
      return LargePreview::Message;
    }
    retry_.erase(item);
    return LargePreview::Retry;
  }
};

/** Fills all pixels: a round dot with a soft edge, transparent around it. Alpha is multiplied. */
inline void draw_dot(uint32_t *rect, const int width, const int height, const float color[3])
{
  const float radius = 0.36f * std::min(width, height);
  for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
      const float distance = std::hypot(x + 0.5f - width / 2.0f, y + 0.5f - height / 2.0f);
      const float alpha = std::clamp(radius - distance + 0.5f, 0.0f, 1.0f);
      uint8_t *pixel = reinterpret_cast<uint8_t *>(rect + size_t(y) * width + x);
      for (int i = 0; i < 3; i++) {
        pixel[i] = uint8_t(std::clamp(color[i], 0.0f, 1.0f) * alpha * 255.0f + 0.5f);
      }
      pixel[3] = uint8_t(alpha * 255.0f + 0.5f);
    }
  }
}

}  // namespace blender::preview_ios
