// Fonts under the SIL Open Font License 1.1: see menu_fonts/OFL-*.txt.
#include "nfsps_menu_styles.h"

namespace nfsps {
namespace {

#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
constexpr unsigned char kBarlow[] = {
#embed "menu_fonts/Barlow-Bold.ttf"
};
constexpr unsigned char kTeko[] = {
#embed "menu_fonts/Teko-SemiBold.ttf"
};
constexpr unsigned char kSaira[] = {
#embed "menu_fonts/SairaCondensed-Medium.ttf"
};
constexpr unsigned char kPlexMono[] = {
#embed "menu_fonts/IBMPlexMono-Medium.ttf"
};
constexpr unsigned char kRajdhani[] = {
#embed "menu_fonts/Rajdhani-SemiBold.ttf"
};

}

std::span<const unsigned char> MenuStyleFont(int index) {
  switch (MenuStyleId(index)) {
    case MenuStyleId::DragStrip:
      return kTeko;
    case MenuStyleId::PitGarage:
      return kSaira;
    case MenuStyleId::Dyno:
      return kPlexMono;
    case MenuStyleId::TimingTower:
      return kRajdhani;
    default:
      return kBarlow;
  }
}

}
