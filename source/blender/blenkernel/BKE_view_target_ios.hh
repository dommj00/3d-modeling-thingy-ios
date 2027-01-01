/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * The icon bar of the iPad works on a 3D viewport that isn't below the bar itself. This decides
 * which one, and makes sure that what is chosen in a menu is done there or not at all.
 *
 * A viewport is never remembered by its address: memory is used again, so another viewport may
 * have the address of one that was closed. Every region gets a number that is never used again
 * (#ARegionRuntime.id_ios), and is looked up by that number right before it is used.
 *
 * Only call this from code inside `#if OS_IOS`.
 */

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "BLI_listbase_iterator.hh"

#include "BKE_context.hh"
#include "BKE_screen.hh"
#include "BKE_workspace.hh"

#include "DNA_screen_types.h"
#include "DNA_space_types.h"
#include "DNA_windowmanager_types.h"

#include "WM_types.hh"

namespace blender::view_target_ios {

/* -------------------------------------------------------------------- */
/** \name Which Viewport
 * \{ */

/** A viewport, and one of the four views in it. Zero for none. */
struct Target {
  uint64_t area = 0;
  uint64_t region = 0;

  explicit operator bool() const
  {
    return area != 0;
  }
  friend bool operator==(const Target &, const Target &) = default;
};

struct Place {
  ScrArea *area = nullptr;
  ARegion *region = nullptr;

  explicit operator bool() const
  {
    return area != nullptr;
  }
};

inline uint64_t region_id(const ARegion *region)
{
  return region && region->runtime ? region->runtime->id_ios : 0;
}

/** The header is there for as long as the area is a viewport, the views in it come and go. */
inline uint64_t area_id(const ScrArea &area)
{
  if (area.spacetype != SPACE_VIEW3D) {
    return 0;
  }
  for (const ARegion &region : area.regionbase) {
    if (region.regiontype == RGN_TYPE_HEADER) {
      return region_id(&region);
    }
  }
  return 0;
}

/** Empty if the viewport or the view in it is not in this screen. */
inline Place find(const bScreen *screen, const Target &target)
{
  if (screen == nullptr || !target) {
    return {};
  }
  for (ScrArea &area : screen->areabase) {
    if (area_id(area) != target.area) {
      continue;
    }
    for (ARegion &region : area.regionbase) {
      if (region.regiontype == RGN_TYPE_WINDOW && region_id(&region) == target.region) {
        return {&area, &region};
      }
    }
  }
  return {};
}

/** The viewports that were touched, the last one first. Together for all windows. */
inline std::array<Target, 32> &touched_targets()
{
  static std::array<Target, 32> targets;
  return targets;
}

inline ARegion *active_view(const ScrArea &area)
{
  ARegion *first = nullptr;
  int index = 0;
  for (ARegion &region : area.regionbase) {
    if (region.regiontype == RGN_TYPE_WINDOW) {
      if (index == area.region_active_win) {
        return &region;
      }
      first = first ? first : &region;
    }
    index++;
  }
  return first;
}

/** The viewport of the bar: the last one that was touched in this screen, else the largest. */
inline Target current(const bScreen *screen)
{
  if (screen == nullptr) {
    return {};
  }
  for (const Target &target : touched_targets()) {
    if (!target) {
      break;
    }
    if (find(screen, target)) {
      return target;
    }
    for (const ScrArea &area : screen->areabase) {
      /* The view that was touched is gone, but not the viewport. */
      if (area_id(area) == target.area) {
        return {target.area, region_id(active_view(area))};
      }
    }
  }
  const ScrArea *largest = nullptr;
  int largest_size = -1;
  for (const ScrArea &area : screen->areabase) {
    if (area_id(area) == 0) {
      continue;
    }
    const int size = (area.v3->vec.x - area.v1->vec.x) * (area.v3->vec.y - area.v1->vec.y);
    if (size > largest_size) {
      largest_size = size;
      largest = &area;
    }
  }
  return largest ? Target{area_id(*largest), region_id(active_view(*largest))} : Target{};
}

/**
 * \param region: What was touched, may also be a header or toolbar.
 * \return True if the bar now works on another viewport or view.
 */
inline bool touch(const bScreen *screen, const ScrArea &area, const ARegion *region)
{
  Target target = {area_id(area), 0};
  if (!target) {
    return false;
  }
  const Target before = current(screen);
  if (region && region->regiontype == RGN_TYPE_WINDOW) {
    target.region = region_id(region);
  }
  else {
    target.region = before.area == target.area ? before.region : region_id(active_view(area));
  }
  std::array<Target, 32> &targets = touched_targets();
  auto end = std::find_if(targets.begin(), targets.end(), [&](const Target &other) {
    return other.area == target.area || !other;
  });
  if (end == targets.end()) {
    end--;
  }
  std::move_backward(targets.begin(), end, end + 1);
  targets[0] = target;
  return !(target == before);
}

inline int viewports_num(const bScreen &screen)
{
  int num = 0;
  for (const ScrArea &area : screen.areabase) {
    num += area_id(area) != 0;
  }
  return num;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Doing Something There
 * \{ */

/** The target of what runs now, for menus and dialogs that it opens. */
inline Target &running_target()
{
  static Target target;
  return target;
}

/**
 * Runs something in a viewport, and nowhere else. Call #enter right before each step, since any
 * step can close the viewport, change the workspace or load a file:
 *
 * \code{.cc}
 * Scope scope(C, target);
 * if (scope.enter()) { step_one(C); }
 * if (scope.enter()) { step_two(C); }
 * \endcode
 *
 * Without a target it does nothing, and every step runs where it always did.
 */
class Scope {
  bContext *C_;
  Target target_, running_before_;
  wmWindow *window_ = nullptr;
  int winid_ = 0;
  ScrArea *area_ = nullptr;
  ARegion *region_ = nullptr;
  uint64_t area_first_ = 0, region_id_ = 0;

  static uint64_t first_id(const ScrArea &area)
  {
    return region_id(area.regionbase.first());
  }

  static bool has_window(const wmWindowManager *wm, const wmWindow *window)
  {
    if (wm) {
      for (const wmWindow &other : wm->windows) {
        if (&other == window) {
          return true;
        }
      }
    }
    return false;
  }

  /** Only compares addresses until something that exists has the same. */
  template<typename AreaCheck, typename RegionCheck>
  static bool has_place(const wmWindow &window,
                        const ScrArea *area,
                        const ARegion *region,
                        const AreaCheck &area_check,
                        const RegionCheck &region_check)
  {
    const bScreen *screen = BKE_workspace_active_screen_get(window.workspace_hook);
    if (screen == nullptr) {
      return area == nullptr && region == nullptr;
    }
    bool has_area = area == nullptr, has_region = region == nullptr;
    const auto check_region = [&](const ListBaseT<ARegion> &regions) {
      for (const ARegion &other : regions) {
        has_region |= &other == region && region_check(other);
      }
    };
    check_region(screen->regionbase);
    for (const ListBaseT<ScrArea> *areas : {&window.global_areas.areabase, &screen->areabase}) {
      for (const ScrArea &other : *areas) {
        if (&other == area) {
          has_area |= area_check(other);
          check_region(other.regionbase);
        }
      }
    }
    return has_area && has_region;
  }

  void leave()
  {
    running_target() = running_before_;
    const wmWindowManager *wm = CTX_wm_manager(C_);
    if (window_ && has_window(wm, window_) && window_->winid == winid_ &&
        has_place(
            *window_,
            area_,
            region_,
            [&](const ScrArea &area) { return first_id(area) == area_first_; },
            [&](const ARegion &region) { return region_id(&region) == region_id_; }))
    {
      if (CTX_wm_window(C_) != window_) {
        CTX_wm_window_set(C_, window_);
      }
      CTX_wm_area_set(C_, area_);
      CTX_wm_region_set(C_, region_);
      return;
    }
    /* Keep what the last step left, but nothing that was freed. */
    const wmWindow *window = CTX_wm_window(C_);
    const auto any = [](const auto & /*item*/) { return true; };
    if (window == nullptr || !has_window(wm, window) ||
        !has_place(*window, CTX_wm_area(C_), CTX_wm_region(C_), any, any))
    {
      CTX_wm_area_set(C_, nullptr);
      CTX_wm_region_set(C_, nullptr);
    }
  }

 public:
  Scope(bContext *C, const Target &target) : C_(C), target_(target)
  {
    running_before_ = running_target();
    if (!target_) {
      return;
    }
    running_target() = target_;
    window_ = CTX_wm_window(C);
    winid_ = window_ ? window_->winid : 0;
    area_ = CTX_wm_area(C);
    region_ = CTX_wm_region(C);
    /* These may be gone already, when a menu was open for a while. */
    const auto any = [](const auto & /*item*/) { return true; };
    if (window_ && has_place(*window_, area_, region_, any, any)) {
      area_first_ = area_ ? first_id(*area_) : 0;
      region_id_ = region_id(region_);
    }
    else {
      window_ = nullptr;
    }
  }
  ~Scope()
  {
    if (target_) {
      leave();
    }
  }
  Scope(const Scope &) = delete;
  Scope &operator=(const Scope &) = delete;

  /** False if the target is gone: don't do anything then. */
  bool enter()
  {
    if (!target_) {
      return true;
    }
    const Place place = find(CTX_wm_window(C_) ? CTX_wm_screen(C_) : nullptr, target_);
    if (!place) {
      /* A step before may have freed it. */
      CTX_wm_area_set(C_, nullptr);
      CTX_wm_region_set(C_, nullptr);
      return false;
    }
    CTX_wm_area_set(C_, place.area);
    CTX_wm_region_set(C_, place.region);
    return true;
  }
};

/**
 * Tools that follow the finger start where it last was. That was in a menu, maybe above the bar
 * or another editor: start at the nearest place in the viewport instead.
 */
inline void clamp_to_view(const ARegion &region, const int margin, int xy[2])
{
  const rcti &rect = region.winrct;
  const int margin_x = std::min(margin, (rect.xmax - rect.xmin) / 2);
  const int margin_y = std::min(margin, (rect.ymax - rect.ymin) / 2);
  xy[0] = std::clamp(xy[0], rect.xmin + margin_x, rect.xmax - margin_x);
  xy[1] = std::clamp(xy[1], rect.ymin + margin_y, rect.ymax - margin_y);
}

/** \} */

}  // namespace blender::view_target_ios
