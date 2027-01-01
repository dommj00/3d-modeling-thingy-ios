/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* What is shown for a material that the GPU could not render.
 * Compiled and run by `test_preview_failed_ios_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "stand_in.hh"

#include "save.inc"

#include "render_preview_failed_ios.hh"

#define CHECK(expression) \
  do { \
    if (!(expression)) { \
      printf("FAIL: line %d: %s\n", __LINE__, #expression); \
      exit(1); \
    } \
  } while (0)

using namespace blender;
using namespace blender::preview_ios;

static void test_thumbnails()
{
  FailedThumbnails failed;
  CHECK(!failed.contains(7, "/a.blend", "MARed"));
  failed.add(7, "/a.blend", "MARed");
  /* However often it is drawn, until the app is closed. */
  for (int i = 0; i < 100; i++) {
    CHECK(failed.contains(7, "/a.blend", "MARed"));
  }
  /* Renamed, and after the file was opened again. */
  CHECK(failed.contains(7, "/a.blend", "MABlue"));
  CHECK(failed.contains(93, "/a.blend", "MARed"));
  /* Others are rendered as always. */
  CHECK(!failed.contains(8, "/a.blend", "MABlue"));
  CHECK(!failed.contains(8, "/b.blend", "MARed"));
  /* Files that were never saved can't be told apart by name. */
  failed.add(20, "", "MAMaterial");
  CHECK(failed.contains(20, "", "MAMaterial"));
  CHECK(!failed.contains(21, "", "MAMaterial"));
  CHECK(!failed.contains(21, "", ""));
}

static void test_large()
{
  FailedLargePreviews failed;
  CHECK(failed.draw(7) == LargePreview::Normal);
  failed.add(7);
  for (int i = 0; i < 100; i++) {
    CHECK(failed.draw(7) == LargePreview::Message);
  }
  CHECK(failed.draw(8) == LargePreview::Normal);
  /* Once for each time that the panel is opened. */
  failed.panel_opened();
  CHECK(failed.draw(7) == LargePreview::Retry);
  CHECK(failed.draw(7) == LargePreview::Normal);
  failed.add(7);
  CHECK(failed.draw(7) == LargePreview::Message);
}

static void test_dot()
{
  for (const int size : {16, 32, 256}) {
    /* What is left of a render doesn't shine through. */
    std::vector<uint32_t> pixels(size_t(size) * size, 0xFFFFFFFF);
    const float color[3] = {1.0f, 0.5f, 0.0f};
    draw_dot(pixels.data(), size, size, color);
    const auto pixel = [&](const int x, const int y) {
      return reinterpret_cast<const uint8_t *>(&pixels[size_t(y) * size + x]);
    };
    const uint8_t *middle = pixel(size / 2, size / 2);
    CHECK(middle[0] == 255 && middle[1] == 128 && middle[2] == 0 && middle[3] == 255);
    int filled = 0;
    for (const uint32_t &value : pixels) {
      const uint8_t *p = reinterpret_cast<const uint8_t *>(&value);
      CHECK(p[0] <= p[3] && p[1] <= p[3] && p[2] <= p[3]);
      filled += p[3] > 127;
    }
    CHECK(pixels.front() == 0 && pixels.back() == 0 && pixels[size - 1] == 0);
    CHECK(pixel(0, size / 2)[3] == 0 && pixel(size / 2, size - 1)[3] == 0);
    const float expected = 3.14159f * 0.36f * 0.36f * size * size;
    CHECK(filled > expected * 0.9f && filled < expected * 1.1f);
  }
}

/** The dot isn't kept in the file as the thumbnail of the material. */
static void test_save()
{
  PreviewImageRuntime runtime;
  PreviewImage preview;
  preview.runtime = &runtime;
  runtime.tag[0] = 1;
  BKE_previewimg_dot_set_ios(&preview, 1, true);
  BKE_previewimg_write_ios(preview);
  CHECK(preview.flag[0] == 0 && preview.flag[1] == PRV_CHANGED);
  preview.flag[1] = 0;
  BKE_previewimg_dot_set_ios(&preview, 1, false);
  BKE_previewimg_write_ios(preview);
  CHECK(preview.flag[1] == 0 && runtime.tag[0] == 1 && runtime.tag[1] == 0);
}

int main()
{
  test_thumbnails();
  test_large();
  test_dot();
  test_save();
  printf("PASS\n");
  return 0;
}
