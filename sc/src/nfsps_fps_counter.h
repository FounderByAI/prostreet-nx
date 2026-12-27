#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace nfsps {

int MenuStyleSetting();
float MenuOpacitySetting();
bool FpsCounterEnabled();

struct FpsCounterImage {
  struct Rect {
    int32_t x, y;
    uint32_t width, height;
  };
  struct Layer {
    std::array<float, 4> color;
    std::vector<Rect> rects;
  };
  std::vector<Layer> layers;
};

const FpsCounterImage* NextFpsCounterFrame(uint32_t width, uint32_t height);

FpsCounterImage MakeFpsCounterImage(const char* text, int style, uint32_t width, uint32_t height);

}
