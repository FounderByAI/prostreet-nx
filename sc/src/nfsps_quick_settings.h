#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <rex/system/achievement_store.h>
#include <rex/ui/imgui_dialog.h>

struct ImFontAtlas;

namespace rex {
class Runtime;
}

namespace rex::ui {
class AchievementIconCache;
class ImmediateDrawer;
}

namespace rex::input {
class InputSystem;
}

namespace nfsps {

void AddQuickSettingsFonts(ImFontAtlas* atlas);

class QuickSettingsDialog final : public rex::ui::ImGuiDialog {
 public:

  QuickSettingsDialog(rex::ui::ImGuiDrawer* drawer, std::filesystem::path config_path,
                      bool native_graphics, std::function<void()> on_close,
                      rex::input::InputSystem* input = nullptr,
                      std::function<uint32_t()> physical_height = nullptr,
                      rex::Runtime* runtime = nullptr,
                      rex::ui::ImmediateDrawer* immediate_drawer = nullptr);
  ~QuickSettingsDialog() override;

  void RequestClose();

 private:
  void OnDraw(ImGuiIO& io) override;
  void OnClose() override;

  std::filesystem::path config_path_;
  bool native_graphics_;
  std::function<void()> on_close_;
  rex::input::InputSystem* input_;
  std::function<uint32_t()> physical_height_;
  struct Achievement {
    rex::system::AchievementInfo info;
    bool unlocked = false;
  };
  std::vector<Achievement> achievements_;
  uint32_t unlocked_ = 0, score_ = 0, total_score_ = 0;
  std::unique_ptr<rex::ui::AchievementIconCache> icons_;
  std::size_t tab_ = 0;
  std::size_t selected_ = 0;
  float scroll_ = 0.0f;
  const char* status_ = nullptr;
  bool closing_ = false;

  bool plus_armed_ = false;
  bool l_armed_ = false;
  bool r_armed_ = false;
};

}
