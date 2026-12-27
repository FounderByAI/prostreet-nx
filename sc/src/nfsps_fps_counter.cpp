#include "nfsps_fps_counter.h"

#include "nfsps_menu_styles.h"

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

#include <rex/cvar.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <imstb_truetype.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace nfsps {
namespace {

std::atomic<int> g_style{0};
const rex::cvar::FlagRegistrar g_style_flag({
    .name = "nfsps_menu_style",
    .type = rex::cvar::FlagType::String,
    .category = "UI",
    .description = "Look of the quick settings and of the FPS counter: raceday, dragstrip, pitgarage, dyno or "
                   "timingtower.",
    .setter = [](std::string_view value) {
      const int index = MenuStyleIndex(value);
      if (index < 0) {
        return false;
      }
      g_style.store(index, std::memory_order_relaxed);
      return true;
    },
    .getter = [] { return std::string(GetMenuStyle(g_style.load(std::memory_order_relaxed)).key); },
    .command_callback = {},
    .constraints = {},
    .default_value = "raceday",
});

std::atomic<int> g_opacity{95};
const rex::cvar::FlagRegistrar g_opacity_flag({
    .name = "nfsps_menu_opacity",
    .type = rex::cvar::FlagType::Int32,
    .category = "UI",
    .description = "Opacity of the quick settings background in percent (60 to 100).",
    .setter = [](std::string_view value) {
      int percent = 0;
      const auto end = value.data() + value.size();
      const auto [ptr, error] = std::from_chars(value.data(), end, percent);
      if (error != std::errc() || ptr != end || percent < 60 || percent > 100) {
        return false;
      }
      g_opacity.store(percent, std::memory_order_relaxed);
      return true;
    },
    .getter = [] { return std::to_string(g_opacity.load(std::memory_order_relaxed)); },
    .command_callback = {},
    .constraints = {.min = 60, .max = 100, .allowed_values = {}, .custom_validator = {}},
    .default_value = "95",
});

std::atomic<bool> g_show_fps{false};
const rex::cvar::FlagRegistrar g_show_fps_flag({
    .name = "nfsps_show_fps",
    .type = rex::cvar::FlagType::Boolean,
    .category = "UI",
    .description = "Frame rate counter in the corner of the image (mw renderer), in the menu's style.",
    .setter = [](std::string_view value) {
      if (value != "true" && value != "false") {
        return false;
      }
      g_show_fps.store(value == "true", std::memory_order_relaxed);
      return true;
    },
    .getter = [] { return std::string(g_show_fps.load(std::memory_order_relaxed) ? "true" : "false"); },
    .command_callback = {},
    .constraints = {},
    .default_value = "false",
});

constexpr int kLevels = 4;

std::array<float, 4> Mix(ImU32 from, ImU32 to, float amount) {
  std::array<float, 4> color{0.0f, 0.0f, 0.0f, 1.0f};
  constexpr int kShifts[] = {IM_COL32_R_SHIFT, IM_COL32_G_SHIFT, IM_COL32_B_SHIFT};
  for (int i = 0; i < 3; ++i) {
    const float a = float((from >> kShifts[i]) & 255), b = float((to >> kShifts[i]) & 255);
    color[i] = (a + (b - a) * amount) / 255.0f;
  }
  return color;
}

}

int MenuStyleSetting() { return g_style.load(std::memory_order_relaxed); }
float MenuOpacitySetting() { return float(g_opacity.load(std::memory_order_relaxed)) / 100.0f; }
bool FpsCounterEnabled() { return g_show_fps.load(std::memory_order_relaxed); }

FpsCounterImage MakeFpsCounterImage(const char* text, int style_index, uint32_t width, uint32_t height) {
  const MenuStyle& style = GetMenuStyle(style_index);
  const float unit = float(height) / 720.0f;
  FpsCounterImage image;
  stbtt_fontinfo font;
  const auto data = MenuStyleFont(style_index);
  if (data.empty() || !stbtt_InitFont(&font, data.data(), 0)) {
    return image;
  }
  const float scale = stbtt_ScaleForPixelHeight(&font, 22.0f * style.scale * style.line * unit);
  float advance = 0.0f;
  for (const char* c = text; *c; ++c) {
    int step = 0, bearing = 0;
    stbtt_GetCodepointHMetrics(&font, *c, &step, &bearing);
    advance += float(step) * scale;
  }
  const int left = int(16.0f * unit), top = int(12.0f * unit);
  const int box_width = int(std::ceil(advance + 30.0f * unit)), box_height = int(32.0f * unit);
  if (left + box_width > int(width) || top + box_height > int(height)) {
    return image;
  }
  std::vector<uint8_t> levels(std::size_t(box_width) * std::size_t(box_height), 0);
  const int bar = std::max(1, int(6.0f * unit));
  for (int y = 0; y < box_height; ++y) {
    std::fill_n(levels.begin() + std::ptrdiff_t(y) * box_width, bar, uint8_t(kLevels));
  }
  float x = 18.0f * unit;
  const int baseline = int(24.0f * unit);
  for (const char* c = text; *c; ++c) {
    int glyph_width = 0, glyph_height = 0, offset_x = 0, offset_y = 0;
    unsigned char* glyph = stbtt_GetCodepointBitmapSubpixel(&font, scale, scale, x - std::floor(x), 0.0f, *c,
                                                            &glyph_width, &glyph_height, &offset_x, &offset_y);
    for (int row = 0; row < glyph_height; ++row) {
      for (int column = 0; column < glyph_width; ++column) {
        const int px = int(std::floor(x)) + offset_x + column, py = baseline + offset_y + row;
        if (px >= 0 && px < box_width && py >= 0 && py < box_height) {
          uint8_t& level = levels[std::size_t(py) * std::size_t(box_width) + std::size_t(px)];
          level = std::max(level, uint8_t((int(glyph[row * glyph_width + column]) * kLevels + 127) / 255));
        }
      }
    }
    if (glyph) {
      stbtt_FreeBitmap(glyph, nullptr);
    }
    int step = 0, bearing = 0;
    stbtt_GetCodepointHMetrics(&font, *c, &step, &bearing);
    x += float(step) * scale;
  }
  image.layers.push_back({Mix(style.background, style.background, 0.0f),
                          {{left, top, uint32_t(box_width), uint32_t(box_height)}}});
  for (int level = 1; level <= kLevels; ++level) {
    FpsCounterImage::Layer layer{Mix(style.background, style.accent, float(level) / float(kLevels)), {}};
    for (int y = 0; y < box_height; ++y) {
      for (int px = 0; px < box_width; ++px) {
        const auto at = [&](int column, int row) -> uint8_t& {
          return levels[std::size_t(row) * std::size_t(box_width) + std::size_t(column)];
        };
        if (at(px, y) != level) {
          continue;
        }
        int right = px;
        while (right < box_width && at(right, y) == level) {
          ++right;
        }
        int below = y + 1;
        const auto same_row = [&](int row) {
          for (int column = px; column < right; ++column) {
            if (at(column, row) != level) return false;
          }
          return true;
        };
        while (below < box_height && same_row(below)) {
          ++below;
        }
        for (int row = y; row < below; ++row) {
          for (int column = px; column < right; ++column) {
            at(column, row) = 0;
          }
        }
        layer.rects.push_back({left + px, top + y, uint32_t(right - px), uint32_t(below - y)});
      }
    }
    if (!layer.rects.empty()) {
      image.layers.push_back(std::move(layer));
    }
  }
  return image;
}

const FpsCounterImage* NextFpsCounterFrame(uint32_t width, uint32_t height) {
  using Clock = std::chrono::steady_clock;
  struct State {
    bool running = false;
    Clock::time_point start;
    uint32_t frames = 0;
    std::string text, drawn;
    int style = -1;
    uint32_t width = 0, height = 0;
    FpsCounterImage image;
  };
  static State state;
  if (!FpsCounterEnabled()) {
    state.running = false;
    return nullptr;
  }
  const auto now = Clock::now();
  if (!state.running) {
    state.running = true;
    state.start = now;
    state.frames = 0;
    state.text = "-- FPS";
  } else {
    ++state.frames;
    const double seconds = std::chrono::duration<double>(now - state.start).count();
    if (seconds >= 0.5) {
      char text[24];
      std::snprintf(text, sizeof(text), "%.1f FPS", std::min(double(state.frames) / seconds, 999.0));
      state.text = text;
      state.start = now;
      state.frames = 0;
    }
  }
  const int style = MenuStyleSetting();
  if (state.text != state.drawn || style != state.style || width != state.width || height != state.height) {
    state.image = MakeFpsCounterImage(state.text.c_str(), style, width, height);
    state.drawn = state.text;
    state.style = style;
    state.width = width;
    state.height = height;
  }
  return &state.image;
}

}
