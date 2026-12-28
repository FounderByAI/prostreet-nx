#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

namespace nfsps {

struct Choice {
  std::string_view value;
  const char* label;
};

std::span<const Choice> LanguageChoices();
const char* LanguageHelp();

int MenuLanguage();

void SelectGameLanguage(uint32_t executable_version);

bool SaveSettings(const std::filesystem::path& path);

}
