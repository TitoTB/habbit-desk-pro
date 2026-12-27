#include "habbit_runtime.h"

#include <array>
#include <cmath>

namespace esphome::habbit_runtime {
namespace {
constexpr int SIDE = 384;
constexpr int CENTER = SIDE / 2;
constexpr int FRACTION = 12;
constexpr int ONE = 1 << FRACTION;
constexpr int OUTER = 185;
constexpr std::array<int, 4> PERIODS{14000, -21000, 27000, -34000};
constexpr std::array<int, 3> BOUNDARIES{82, 121, 151};
struct Rotation {
  int cosine;
  int sine;
};
}  // namespace

void HabbitRuntime::draw_theme_rings_(uint32_t elapsed) {
  std::array<Rotation, PERIODS.size()> rotation{};
  for (size_t i = 0; i < rotation.size(); ++i) {
    const int period = PERIODS[i];
    const unsigned cycle = std::abs(period);
    const float radians = static_cast<float>(elapsed % cycle) * (6.283185307f / period);
    rotation[i] = {static_cast<int>(std::lround(ONE * std::cos(radians))),
                   static_cast<int>(std::lround(ONE * std::sin(radians)))};
  }
  auto *source = reinterpret_cast<const uint32_t *>(preview_theme_->bytes.get() + 1280 * 720 * 2);
  auto *frame = const_cast<uint32_t *>(source + SIDE * SIDE);
  for (int y = -OUTER; y <= OUTER; ++y) {
    auto *row = frame + (y + CENTER) * SIDE + CENTER;
    for (int x = -OUTER; x <= OUTER; ++x) {
      const int radius2 = x * x + y * y;
      if (radius2 < 75 * 75 || radius2 > OUTER * OUTER) continue;
      const size_t ring = (radius2 >= BOUNDARIES[0] * BOUNDARIES[0]) +
                          (radius2 >= BOUNDARIES[1] * BOUNDARIES[1]) +
                          (radius2 >= BOUNDARIES[2] * BOUNDARIES[2]);
      const auto [cosine, sine] = rotation[ring];
      // Inverse mapping samples one source pixel per destination pixel.
      const int sx = CENTER + ((cosine * x + sine * y + ONE / 2) >> FRACTION);
      const int sy = CENTER + ((cosine * y - sine * x + ONE / 2) >> FRACTION);
      row[x] = source[sy * SIDE + sx];
    }
  }
  lv_obj_invalidate(clock_art_);
}
}  // namespace esphome::habbit_runtime
