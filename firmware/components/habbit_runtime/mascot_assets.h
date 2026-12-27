#pragma once

#include <array>
#include <string_view>

namespace esphome::habbit_runtime {

struct MascotAsset {
  std::string_view id;
  int size;
  int top;
  int visible_bottom;
};

inline constexpr std::array<MascotAsset, 2> MASCOT_ASSETS{{
    {"habbit_avocado", 400, 64, 361},
    {"homie", 296, 136, 293},
}};

inline const MascotAsset *find_mascot_asset(std::string_view id) {
  for (const auto &asset : MASCOT_ASSETS)
    if (asset.id == id) return &asset;
  return nullptr;
}

}  // namespace esphome::habbit_runtime
