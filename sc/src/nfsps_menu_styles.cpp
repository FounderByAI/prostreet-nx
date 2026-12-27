#include "nfsps_menu_styles.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace nfsps {
namespace {

constexpr ImU32 Rgb(uint32_t hex, uint32_t alpha = 255) {
  return IM_COL32((hex >> 16) & 255, (hex >> 8) & 255, hex & 255, alpha);
}
ImU32 WithOpacity(ImU32 color, float opacity) {
  const auto alpha = uint32_t(std::clamp(opacity, 0.0f, 1.0f) * 255.0f + 0.5f);
  return (color & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
}

constexpr ImU32 kWhite = Rgb(0xFFFFFF);

constexpr MenuStyle kStyles[kMenuStyleCount] = {
    {MenuStyleId::RaceDay, "raceday", "Race Day", Rgb(0xC6F000), Rgb(0xFF6A00), Rgb(0x0B0D10), kWhite,
     Rgb(0xAEB8BE), Rgb(0x0B0D10), Rgb(0x0B0D10), Rgb(0x0B0D10), 1.0f, 1.2f, 0.8333f, 18.0f, 0.0f, false, false},
    {MenuStyleId::DragStrip, "dragstrip", "Drag Strip", Rgb(0xFFB300), Rgb(0x1BFF6B), Rgb(0x0C0B12), kWhite,
     Rgb(0xB9B6C8), Rgb(0x0C0B12), kWhite, Rgb(0x1BFF6B), 1.28f, 1.433f, 0.6685f, 36.0f, 126.0f, false, false},
    {MenuStyleId::PitGarage, "pitgarage", "Pit Garage", Rgb(0xFFD600), Rgb(0x6C7682), Rgb(0x20252B), kWhite,
     Rgb(0xC0C8D0), Rgb(0x14171A), kWhite, Rgb(0xFFD600), 1.12f, 1.574f, 0.7211f, 72.0f, 0.0f, true, false},
    {MenuStyleId::Dyno, "dyno", "Dyno", Rgb(0x00E5FF), Rgb(0xFF2E93), Rgb(0x07142E), kWhite, Rgb(0xA9C1E6),
     Rgb(0x07142E), kWhite, Rgb(0xFFE600), 0.9f, 1.3f, 0.7885f, 18.0f, 0.0f, false, false},
    {MenuStyleId::TimingTower, "timingtower", "Timing Tower", Rgb(0xFF1744), Rgb(0xC24DFF), Rgb(0x120B22), kWhite,
     Rgb(0xBDB3D6), kWhite, kWhite, Rgb(0x00F08A), 1.14f, 1.276f, 0.7288f, 40.0f, 0.0f, false, true},
};

class PlainFill {
 public:
  explicit PlainFill(ImDrawList* draw) : draw_(draw), flags_(draw->Flags) {
    draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
  }
  ~PlainFill() { draw_->Flags = flags_; }

 private:
  ImDrawList* draw_;
  ImDrawListFlags flags_;
};

void Rect(ImDrawList* draw, float x, float y, float width, float height, ImU32 color) {
  draw->AddRectFilled(ImVec2(x, y), ImVec2(x + width, y + height), color);
}

void Hazard(ImDrawList* draw, float x, float y, float width, float height, ImU32 color, ImU32 dark) {
  Rect(draw, x, y, width, height, dark);
  const float right = x + width;
  for (float left = x; left < right - height; left += 32.0f) {
    draw->AddQuadFilled(ImVec2(left + height, y), ImVec2(std::min(left + height + 16.0f, right), y),
                        ImVec2(std::min(left + 16.0f, right), y + height), ImVec2(left, y + height), color);
  }
}

constexpr int kTornSteps = 50;
struct TornEdges {
  std::array<float, kTornSteps + 1> top, bottom;
};
constexpr TornEdges MakeTornEdges() {
  TornEdges edges{};
  uint64_t seed = 11;
  const auto next = [&] {
    seed = seed * 16807 % 2147483647;
    return float(double(seed) / 2147483647.0);
  };
  for (int i = 0; i <= kTornSteps; ++i) {
    edges.top[i] = 1.0f + next() * 9.0f;
    edges.bottom[i] = 4.0f + next() * 12.0f;
  }
  return edges;
}
constexpr TornEdges kTorn = MakeTornEdges();

void RaceDayPanel(ImDrawList* draw, const MenuStyle& style, ImVec2 o, ImU32 background) {
  constexpr float kStep = kPanelWidth / float(kTornSteps);
  const float bottom = o.y + kPanelHeight;
  const PlainFill plain(draw);
  for (int i = 0; i < kTornSteps; ++i) {
    const float x0 = o.x + float(i) * kStep, x1 = x0 + kStep;
    const float t0 = o.y - kTorn.top[i], t1 = o.y - kTorn.top[i + 1];
    const float b0 = bottom + kTorn.bottom[i], b1 = bottom + kTorn.bottom[i + 1];
    draw->AddQuadFilled(ImVec2(x0, t0), ImVec2(x1, t1), ImVec2(x1, b1), ImVec2(x0, b0), background);
    draw->AddQuadFilled(ImVec2(x0, t0 - 7.0f), ImVec2(x1, t1 - 7.0f), ImVec2(x1, t1), ImVec2(x0, t0),
                        style.second);
    draw->AddQuadFilled(ImVec2(x0, b0), ImVec2(x1, b1), ImVec2(x1, b1 + 7.0f), ImVec2(x0, b0 + 7.0f),
                        style.accent);
  }
  Rect(draw, o.x + kPanelWidth, o.y - kTorn.top[kTornSteps] - 7.0f, 6.0f, 32.0f, style.second);
  Rect(draw, o.x - 6.0f, bottom + kTorn.bottom[0] + 7.0f - 32.0f, 6.0f, 32.0f, style.accent);
  constexpr ImU32 kTread = Rgb(0x1D2228);
  for (const float track : {430.0f, 515.0f}) {
    for (int i = 0; i < 13; ++i) {
      const float x = o.x + track + float(i) * 2.0f, y = o.y + 78.0f + float(i) * 30.0f;
      draw->AddQuadFilled(ImVec2(x, y), ImVec2(x + 26, y + 7), ImVec2(x + 26, y + 19), ImVec2(x, y + 12), kTread);
      draw->AddQuadFilled(ImVec2(x + 32, y + 7), ImVec2(x + 58, y), ImVec2(x + 58, y + 12), ImVec2(x + 32, y + 19),
                          kTread);
    }
  }
}

void DragStripPanel(ImDrawList* draw, const MenuStyle& style, ImVec2 o, ImU32 background,
                    const PanelState& state) {
  const ImVec2 end(o.x + kPanelWidth, o.y + kPanelHeight);
  draw->AddRectFilled(o, end, background);
  draw->AddRect(o, end, style.accent, 0.0f, 0, 3.0f);
  const ImVec2 tree(end.x - 112.0f, o.y + 78.0f);
  draw->AddRectFilled(tree, ImVec2(tree.x + 88.0f, tree.y + 430.0f), Rgb(0x1B1926), 8.0f);
  draw->AddRect(tree, ImVec2(tree.x + 88.0f, tree.y + 430.0f), Rgb(0x4A4660), 8.0f, 0, 2.0f);
  constexpr uint32_t kLamps[] = {0xFFFFFF, 0xFFFFFF, 0xFFB300, 0xFFB300, 0xFFB300, 0x1BFF6B, 0xFF2B3D};
  for (int i = 0; i < 7; ++i) {
    const bool lit = i < 2 || (i < 5 && std::size_t(i - 2) == state.selected % 3) || (i == 5 && state.saved);
    for (const float x : {24.0f, 64.0f}) {
      const ImVec2 center(tree.x + x, tree.y + 32.0f + float(i) * 60.0f);
      draw->AddCircleFilled(center, 15.0f, lit ? Rgb(kLamps[i]) : Rgb(0x2C2939), 24);
      draw->AddCircle(center, 15.0f, Rgb(kLamps[i], lit ? 255 : 140), 24, 2.0f);
    }
  }
  for (int i = 0; i < 17; ++i) {
    Rect(draw, o.x + 20.0f + float(i) * 64.0f, end.y - 12.0f, 36.0f, 4.0f, kWhite);
  }
}

void PitGaragePanel(ImDrawList* draw, const MenuStyle& style, ImVec2 o, ImU32 background, float opacity) {
  const ImVec2 end(o.x + kPanelWidth, o.y + kPanelHeight);
  constexpr ImU32 kDark = Rgb(0x14171A);
  draw->AddRectFilled(o, end, background);
  const ImU32 brushed = WithOpacity(Rgb(0x262C33), opacity);
  for (float y = o.y + 20.0f; y < end.y - 16.0f; y += 5.0f) {
    Rect(draw, o.x + 3.0f, y, kPanelWidth - 6.0f, 1.0f, brushed);
  }
  draw->AddRect(o, end, style.second, 0.0f, 0, 3.0f);
  Hazard(draw, o.x, o.y, kPanelWidth, 14.0f, style.accent, kDark);
  Hazard(draw, o.x, end.y - 14.0f, kPanelWidth, 14.0f, style.accent, kDark);
  for (const float x : {o.x + 15.0f, end.x - 15.0f}) {
    for (const float y : {o.y + 30.0f, end.y - 30.0f}) {
      draw->AddCircleFilled(ImVec2(x, y), 7.0f, Rgb(0x8D98A5), 16);
      draw->AddLine(ImVec2(x - 4.0f, y - 4.0f), ImVec2(x + 4.0f, y + 4.0f), Rgb(0x20252B), 2.5f);
    }
  }
}

void DynoPanel(ImDrawList* draw, const MenuStyle& style, ImVec2 o, ImU32 background,
               const PanelState& state) {
  const float opacity = state.opacity;
  const ImVec2 end(o.x + kPanelWidth, o.y + kPanelHeight);
  draw->AddRectFilled(o, end, background);
  const ImU32 fine = WithOpacity(Rgb(0x0C2347), opacity), coarse = WithOpacity(Rgb(0x123A66), opacity);
  for (int i = 1; float(i) * 22.0f < kPanelWidth; ++i) {
    Rect(draw, o.x + float(i) * 22.0f, o.y, 1.0f, kPanelHeight, i % 5 ? fine : coarse);
  }
  for (int i = 1; float(i) * 22.0f < kPanelHeight; ++i) {
    Rect(draw, o.x, o.y + float(i) * 22.0f, kPanelWidth, 1.0f, i % 5 ? fine : coarse);
  }
  constexpr int kPoints = 41;
  std::array<ImVec2, kPoints> power, torque;
  for (int i = 0; i < kPoints; ++i) {
    const float t = float(i) / float(kPoints - 1), x = o.x + 640.0f + t * 440.0f, base = end.y - 138.0f;
    power[i] = ImVec2(x, base - 140.0f * std::sin(std::pow(t, 0.9f) * 2.35f) * (0.35f + 0.65f * t));
    torque[i] = ImVec2(x, base - 95.0f * (0.35f + 0.65f * std::sin(0.3f + t * 2.3f)));
  }
  if (state.rows <= 5) {
    draw->AddPolyline(power.data(), kPoints, style.second, 0, 3.0f);
    draw->AddPolyline(torque.data(), kPoints, style.selected_value, 0, 3.0f);
  }
  for (int i = 0; i <= 24; ++i) {
    Rect(draw, o.x, o.y + 19.0f + float(i) * 24.0f, i % 4 ? 8.0f : 15.0f, 2.0f, style.accent);
  }
  draw->AddRect(o, end, style.accent, 0.0f, 0, 2.0f);
}

void TimingTowerPanel(ImDrawList* draw, const MenuStyle& style, ImVec2 o, ImU32 background) {
  const float bottom = o.y + kPanelHeight;
  Rect(draw, o.x, o.y, kPanelWidth, kPanelHeight, background);
  Rect(draw, o.x, o.y, 8.0f, kPanelHeight, style.accent);
  Rect(draw, o.x + 8.0f, o.y, kPanelWidth - 8.0f, 4.0f, style.second);
  const float width = kPanelWidth - 8.0f;
  for (int row = 0; row < 2; ++row) {
    for (int i = row; float(i) * 8.0f < width; i += 2) {
      const float x = float(i) * 8.0f;
      Rect(draw, o.x + 8.0f + x, bottom - 16.0f + float(row) * 8.0f, std::min(8.0f, width - x), 8.0f, kWhite);
    }
  }
}

}

const MenuStyle& GetMenuStyle(int index) {
  return kStyles[index >= 0 && index < kMenuStyleCount ? index : 0];
}

int MenuStyleIndex(std::string_view key) {
  for (int i = 0; i < kMenuStyleCount; ++i) {
    if (key == kStyles[i].key) {
      return i;
    }
  }
  return -1;
}

void DrawStylePanel(ImDrawList* draw, const MenuStyle& style, ImVec2 origin, const PanelState& state) {
  const ImU32 background = WithOpacity(style.background, state.opacity);
  switch (style.id) {
    case MenuStyleId::DragStrip:
      return DragStripPanel(draw, style, origin, background, state);
    case MenuStyleId::PitGarage:
      return PitGaragePanel(draw, style, origin, background, state.opacity);
    case MenuStyleId::Dyno:
      return DynoPanel(draw, style, origin, background, state);
    case MenuStyleId::TimingTower:
      return TimingTowerPanel(draw, style, origin, background);
    default:
      return RaceDayPanel(draw, style, origin, background);
  }
}

void DrawStyleTab(ImDrawList* draw, const MenuStyle& style, ImVec2 min, float width, bool active) {
  const float x = min.x, y = min.y, bottom = min.y + kTabHeight;
  const ImVec2 max(x + width, bottom);
  switch (style.id) {
    case MenuStyleId::PitGarage:
      draw->AddRectFilled(min, max, active ? style.accent : Rgb(0x2F363E), 3.0f);
      break;
    case MenuStyleId::Dyno:
      draw->AddRectFilled(min, max, active ? style.accent : style.background);
      if (!active) {
        draw->AddRect(min, max, Rgb(0x1E5A94), 0.0f, 0, 1.5f);
      }
      break;
    case MenuStyleId::DragStrip:
      if (active) {
        draw->AddRectFilled(min, max, style.accent);
      }
      break;
    default:
      if (active) {
        draw->AddQuadFilled(ImVec2(x + 8.0f, y), ImVec2(x + width + 8.0f, y), ImVec2(x + width - 2.0f, bottom),
                            ImVec2(x - 2.0f, bottom), style.accent);
      }
      break;
  }
}

void DrawStyleTabLine(ImDrawList* draw, const MenuStyle& style, ImVec2 origin) {
  const float left = origin.x + 24.0f, right = origin.x + kPanelWidth - 24.0f, y = origin.y + 70.0f;
  if (style.id == MenuStyleId::RaceDay) {
    draw->AddQuadFilled(ImVec2(left, y), ImVec2(right, y - 1.0f), ImVec2(right - 36.0f, y + 4.0f),
                        ImVec2(left, y + 3.0f), style.accent);
    return;
  }
  const bool second = style.id == MenuStyleId::DragStrip || style.id == MenuStyleId::PitGarage;
  Rect(draw, left, y, right - left, style.id == MenuStyleId::Dyno ? 2.0f : 3.0f, second ? style.second : style.accent);
}

void DrawStyleSelectedRow(ImDrawList* draw, const MenuStyle& style, ImVec2 min, float width) {
  const float x = min.x, y = min.y, right = min.x + width;
  constexpr float kInner = kRowHeight - 4.0f;
  switch (style.id) {
    case MenuStyleId::DragStrip:
      Rect(draw, x, y + 2.0f, width, kInner, Rgb(0x33270A));
      draw->AddRect(ImVec2(x + 1.0f, y + 2.0f), ImVec2(right - 1.0f, y + 2.0f + kInner), style.accent, 0.0f, 0, 2.0f);
      draw->AddCircleFilled(ImVec2(x + 17.0f, y + kRowHeight * 0.5f), 8.0f, style.second, 16);
      break;
    case MenuStyleId::PitGarage:
      draw->AddRectFilled(ImVec2(x, y + 2.0f), ImVec2(right, y + 2.0f + kInner), Rgb(0x3B444E), 3.0f);
      Hazard(draw, x, y + 2.0f, 58.0f, kInner, style.accent, Rgb(0x14171A));
      break;
    case MenuStyleId::Dyno:
      Rect(draw, x, y + 2.0f, width, kInner, Rgb(0x0B3A63));
      Rect(draw, x, y + 2.0f, 5.0f, kInner, style.second);
      Rect(draw, x, y + kRowHeight - 4.0f, width, 2.0f, style.accent);
      break;
    case MenuStyleId::TimingTower:
      Rect(draw, x, y + 2.0f, width, kInner, Rgb(0x4A1C73));
      Rect(draw, right - 6.0f, y + 2.0f, 6.0f, kInner, style.selected_value);
      break;
    default:
      draw->AddQuadFilled(ImVec2(x + 6.0f, y + 2.0f), ImVec2(right, y + 1.0f), ImVec2(right - 9.0f, y + kRowHeight - 3.0f),
                          ImVec2(x, y + kRowHeight - 2.0f), style.accent);
      break;
  }
}

}
