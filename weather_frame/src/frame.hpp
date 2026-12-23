#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace weather_frame {

inline constexpr int kWidth = 800;
inline constexpr int kHeight = 480;
inline constexpr std::size_t kFrameBytes =
    static_cast<std::size_t>(kWidth) * kHeight / 2;

using Frame = std::vector<std::uint8_t>;

enum class ColorCode : std::uint8_t {
  black = 0,
  white = 1,
  yellow = 2,
  red = 3,
  blue = 5,
  green = 6,
};

struct RgbColor {
  std::uint8_t red;
  std::uint8_t green;
  std::uint8_t blue;
};

struct PaletteEntry {
  ColorCode code;
  RgbColor rgb;
};

inline constexpr std::array<PaletteEntry, 6> kPalette{{
    {ColorCode::black, {0, 0, 0}},
    {ColorCode::white, {255, 255, 255}},
    {ColorCode::yellow, {255, 255, 0}},
    {ColorCode::red, {255, 0, 0}},
    {ColorCode::blue, {0, 0, 255}},
    {ColorCode::green, {0, 255, 0}},
}};

constexpr bool is_supported_color_code(std::uint8_t code) noexcept {
  return code == 0 || code == 1 || code == 2 || code == 3 || code == 5 ||
         code == 6;
}

constexpr bool is_supported_color(ColorCode color) noexcept {
  return is_supported_color_code(static_cast<std::uint8_t>(color));
}

inline void validate_frame(const Frame& frame) {
  if (frame.size() != kFrameBytes) {
    throw std::invalid_argument("weather frame must contain exactly 192000 bytes");
  }
  for (const auto byte : frame) {
    if (!is_supported_color_code(byte >> 4) ||
        !is_supported_color_code(byte & 0x0f)) {
      throw std::invalid_argument("weather frame contains an unsupported color code");
    }
  }
}

inline RgbColor rgb_for(ColorCode color) {
  for (const auto& entry : kPalette) {
    if (entry.code == color) {
      return entry.rgb;
    }
  }
  throw std::invalid_argument("unsupported weather-frame color code");
}

inline ColorCode quantize_rgb(std::uint8_t red, std::uint8_t green,
                              std::uint8_t blue) noexcept {
  unsigned int best_distance = 0xffffffffu;
  ColorCode best_color = ColorCode::black;
  for (const auto& entry : kPalette) {
    const int red_delta = static_cast<int>(red) - entry.rgb.red;
    const int green_delta = static_cast<int>(green) - entry.rgb.green;
    const int blue_delta = static_cast<int>(blue) - entry.rgb.blue;
    const unsigned int distance =
        static_cast<unsigned int>(red_delta * red_delta +
                                  green_delta * green_delta +
                                  blue_delta * blue_delta);
    if (distance < best_distance) {
      best_distance = distance;
      best_color = entry.code;
    }
  }
  return best_color;
}

inline ColorCode frame_color_at(const Frame& frame, int x, int y) {
  if (frame.size() != kFrameBytes) {
    throw std::invalid_argument("weather frame must contain exactly 192000 bytes");
  }
  if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) {
    throw std::out_of_range("weather-frame pixel is outside the frame");
  }

  const std::size_t pixel_index =
      static_cast<std::size_t>(y) * static_cast<std::size_t>(kWidth) +
      static_cast<std::size_t>(x);
  const std::uint8_t packed = frame[pixel_index / 2];
  const std::uint8_t code =
      (pixel_index % 2 == 0) ? static_cast<std::uint8_t>(packed >> 4)
                             : static_cast<std::uint8_t>(packed & 0x0f);
  if (!is_supported_color_code(code)) {
    throw std::invalid_argument("weather frame contains an unsupported color code");
  }
  return static_cast<ColorCode>(code);
}

static_assert(static_cast<std::uint8_t>(ColorCode::black) == 0);
static_assert(static_cast<std::uint8_t>(ColorCode::white) == 1);
static_assert(static_cast<std::uint8_t>(ColorCode::yellow) == 2);
static_assert(static_cast<std::uint8_t>(ColorCode::red) == 3);
static_assert(static_cast<std::uint8_t>(ColorCode::blue) == 5);
static_assert(static_cast<std::uint8_t>(ColorCode::green) == 6);
static_assert(kWidth % 2 == 0 && kFrameBytes == 192000);

}  // namespace weather_frame
