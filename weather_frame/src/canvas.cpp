#include "canvas.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace weather_frame {
namespace {

using Glyph = std::array<std::uint8_t, 7>;

Glyph glyph_for(unsigned char character) {
  switch (static_cast<unsigned char>(std::toupper(character))) {
    case 'A': return {{0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}};
    case 'B': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110}};
    case 'C': return {{0b01111, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b01111}};
    case 'D': return {{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}};
    case 'E': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111}};
    case 'F': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000}};
    case 'G': return {{0b01111, 0b10000, 0b10000, 0b10111, 0b10001, 0b10001, 0b01111}};
    case 'H': return {{0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}};
    case 'I': return {{0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b11111}};
    case 'J': return {{0b00111, 0b00010, 0b00010, 0b00010, 0b10010, 0b10010, 0b01100}};
    case 'K': return {{0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001}};
    case 'L': return {{0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111}};
    case 'M': return {{0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001}};
    case 'N': return {{0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001}};
    case 'O': return {{0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}};
    case 'P': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000}};
    case 'Q': return {{0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101}};
    case 'R': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001}};
    case 'S': return {{0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110}};
    case 'T': return {{0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100}};
    case 'U': return {{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}};
    case 'V': return {{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100}};
    case 'W': return {{0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b10101, 0b01010}};
    case 'X': return {{0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001}};
    case 'Y': return {{0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100}};
    case 'Z': return {{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111}};
    case '0': return {{0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110}};
    case '1': return {{0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}};
    case '2': return {{0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111}};
    case '3': return {{0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110}};
    case '4': return {{0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010}};
    case '5': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b00001, 0b00001, 0b11110}};
    case '6': return {{0b01110, 0b10000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110}};
    case '7': return {{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000}};
    case '8': return {{0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110}};
    case '9': return {{0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00001, 0b01110}};
    case '.': return {{0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b00110, 0b00110}};
    case ',': return {{0b00000, 0b00000, 0b00000, 0b00000, 0b00110, 0b00110, 0b00100}};
    case ':': return {{0b00000, 0b00110, 0b00110, 0b00000, 0b00110, 0b00110, 0b00000}};
    case ';': return {{0b00000, 0b00110, 0b00110, 0b00000, 0b00110, 0b00110, 0b00100}};
    case '-': return {{0b00000, 0b00000, 0b00000, 0b11111, 0b00000, 0b00000, 0b00000}};
    case '_': return {{0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b11111}};
    case '+': return {{0b00000, 0b00100, 0b00100, 0b11111, 0b00100, 0b00100, 0b00000}};
    case '/': return {{0b00001, 0b00010, 0b00010, 0b00100, 0b01000, 0b01000, 0b10000}};
    case '\'': return {{0b00100, 0b00100, 0b01000, 0b00000, 0b00000, 0b00000, 0b00000}};
    case '!': return {{0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00000, 0b00100}};
    case '?': return {{0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b00000, 0b00100}};
    case '%': return {{0b11001, 0b11010, 0b00100, 0b01000, 0b10110, 0b00110, 0b00000}};
    case '(': return {{0b00010, 0b00100, 0b01000, 0b01000, 0b01000, 0b00100, 0b00010}};
    case ')': return {{0b01000, 0b00100, 0b00010, 0b00010, 0b00010, 0b00100, 0b01000}};
    case 0xb0: return {{0b00110, 0b01001, 0b01001, 0b00110, 0b00000, 0b00000, 0b00000}};
    case ' ': return {{0, 0, 0, 0, 0, 0, 0}};
    default: return {{0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0, 0b00100}};
  }
}

bool is_degree_sign(std::string_view text, std::size_t index) {
  return index + 1 < text.size() &&
         static_cast<unsigned char>(text[index]) == 0xc2 &&
         static_cast<unsigned char>(text[index + 1]) == 0xb0;
}

void validate_color(ColorCode color) {
  if (!is_supported_color(color)) {
    throw std::invalid_argument("unsupported weather-frame color code");
  }
}

}  // namespace

Canvas::Canvas(ColorCode background)
    : pixels_(static_cast<std::size_t>(kWidth) * kHeight) {
  clear(background);
}

void Canvas::clear(ColorCode color) {
  validate_color(color);
  std::fill(pixels_.begin(), pixels_.end(),
            static_cast<std::uint8_t>(color));
}

void Canvas::set_pixel(int x, int y, ColorCode color) {
  validate_color(color);
  if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) {
    return;
  }
  const std::size_t index =
      static_cast<std::size_t>(y) * static_cast<std::size_t>(kWidth) +
      static_cast<std::size_t>(x);
  pixels_[index] = static_cast<std::uint8_t>(color);
}

ColorCode Canvas::pixel(int x, int y) const {
  if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) {
    throw std::out_of_range("canvas pixel is outside the canvas");
  }
  const std::size_t index =
      static_cast<std::size_t>(y) * static_cast<std::size_t>(kWidth) +
      static_cast<std::size_t>(x);
  return static_cast<ColorCode>(pixels_[index]);
}

void Canvas::fill_rect(int x, int y, int width, int height, ColorCode color) {
  validate_color(color);
  if (width <= 0 || height <= 0) {
    return;
  }

  const std::int64_t left =
      std::max<std::int64_t>(0, std::min<std::int64_t>(kWidth, x));
  const std::int64_t top =
      std::max<std::int64_t>(0, std::min<std::int64_t>(kHeight, y));
  const std::int64_t right =
      std::min<std::int64_t>(kWidth, static_cast<std::int64_t>(x) + width);
  const std::int64_t bottom =
      std::min<std::int64_t>(kHeight, static_cast<std::int64_t>(y) + height);
  if (left >= right || top >= bottom) {
    return;
  }
  for (std::int64_t row = top; row < bottom; ++row) {
    const std::size_t start =
        static_cast<std::size_t>(row) * kWidth +
        static_cast<std::size_t>(left);
    const std::size_t count = static_cast<std::size_t>(right - left);
    std::fill_n(pixels_.begin() + static_cast<std::ptrdiff_t>(start), count,
                static_cast<std::uint8_t>(color));
  }
}

void Canvas::draw_rect(int x, int y, int width, int height, ColorCode color) {
  validate_color(color);
  if (width <= 0 || height <= 0) {
    return;
  }
  fill_rect(x, y, width, 1, color);
  if (height > 1) {
    const std::int64_t bottom =
        static_cast<std::int64_t>(y) + height - 1;
    if (bottom <= std::numeric_limits<int>::max()) {
      fill_rect(x, static_cast<int>(bottom), width, 1, color);
    }
  }
  if (height > 2) {
    const std::int64_t side_y = static_cast<std::int64_t>(y) + 1;
    if (side_y <= std::numeric_limits<int>::max()) {
      fill_rect(x, static_cast<int>(side_y), 1, height - 2, color);
    }
    if (width > 1) {
      const std::int64_t right =
          static_cast<std::int64_t>(x) + width - 1;
      if (right <= std::numeric_limits<int>::max() &&
          side_y <= std::numeric_limits<int>::max()) {
        fill_rect(static_cast<int>(right), static_cast<int>(side_y), 1,
                  height - 2, color);
      }
    }
  }
}

void Canvas::draw_line(int x0, int y0, int x1, int y1, ColorCode color) {
  validate_color(color);

  // Clip first so off-canvas endpoints cannot result in an unbounded walk.
  double clipped_x0 = x0;
  double clipped_y0 = y0;
  double clipped_x1 = x1;
  double clipped_y1 = y1;
  const double dx = clipped_x1 - clipped_x0;
  const double dy = clipped_y1 - clipped_y0;
  double lower = 0.0;
  double upper = 1.0;
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {clipped_x0, kWidth - 1.0 - clipped_x0, clipped_y0,
                       kHeight - 1.0 - clipped_y0};
  for (int edge = 0; edge < 4; ++edge) {
    if (p[edge] == 0.0) {
      if (q[edge] < 0.0) {
        return;
      }
      continue;
    }
    const double ratio = q[edge] / p[edge];
    if (p[edge] < 0.0) {
      lower = std::max(lower, ratio);
    } else {
      upper = std::min(upper, ratio);
    }
    if (lower > upper) {
      return;
    }
  }
  const double original_x0 = x0;
  const double original_y0 = y0;
  clipped_x0 = original_x0 + lower * dx;
  clipped_y0 = original_y0 + lower * dy;
  clipped_x1 = original_x0 + upper * dx;
  clipped_y1 = original_y0 + upper * dy;

  std::int64_t x = std::llround(clipped_x0);
  std::int64_t y = std::llround(clipped_y0);
  const std::int64_t end_x = std::llround(clipped_x1);
  const std::int64_t end_y = std::llround(clipped_y1);
  const std::int64_t line_dx = std::llabs(end_x - x);
  const std::int64_t step_x = x < end_x ? 1 : -1;
  const std::int64_t line_dy = -std::llabs(end_y - y);
  const std::int64_t step_y = y < end_y ? 1 : -1;
  std::int64_t error = line_dx + line_dy;
  for (;;) {
    set_pixel(static_cast<int>(x), static_cast<int>(y), color);
    if (x == end_x && y == end_y) {
      break;
    }
    const std::int64_t doubled_error = 2 * error;
    if (doubled_error >= line_dy) {
      error += line_dy;
      x += step_x;
    }
    if (doubled_error <= line_dx) {
      error += line_dx;
      y += step_y;
    }
  }
}

void Canvas::fill_circle(int center_x, int center_y, int radius,
                         ColorCode color) {
  validate_color(color);
  if (radius < 0) {
    return;
  }
  const std::int64_t left =
      std::max<std::int64_t>(0, static_cast<std::int64_t>(center_x) - radius);
  const std::int64_t right = std::min<std::int64_t>(
      kWidth - 1, static_cast<std::int64_t>(center_x) + radius);
  const std::int64_t top =
      std::max<std::int64_t>(0, static_cast<std::int64_t>(center_y) - radius);
  const std::int64_t bottom = std::min<std::int64_t>(
      kHeight - 1, static_cast<std::int64_t>(center_y) + radius);
  const long double radius_squared =
      static_cast<long double>(radius) * radius;
  for (std::int64_t y = top; y <= bottom; ++y) {
    for (std::int64_t x = left; x <= right; ++x) {
      const long double dx = static_cast<long double>(x) - center_x;
      const long double dy = static_cast<long double>(y) - center_y;
      if (dx * dx + dy * dy <= radius_squared) {
        set_pixel(static_cast<int>(x), static_cast<int>(y), color);
      }
    }
  }
}

int Canvas::text_width(std::string_view text, int scale) const {
  if (scale <= 0) {
    throw std::invalid_argument("text scale must be positive");
  }
  std::size_t glyph_count = 0;
  for (std::size_t index = 0; index < text.size(); ++index) {
    if (is_degree_sign(text, index)) {
      ++index;
    }
    ++glyph_count;
  }
  if (glyph_count == 0) {
    return 0;
  }
  const auto max_width = static_cast<std::uint64_t>(std::numeric_limits<int>::max());
  const std::uint64_t glyph_width = 6ULL * scale;
  if (glyph_count > max_width / glyph_width) {
    throw std::length_error("text is too wide for the canvas coordinate type");
  }
  return static_cast<int>(glyph_count * glyph_width - scale);
}

void Canvas::draw_text(int x, int y, std::string_view text, ColorCode color,
                       int scale) {
  validate_color(color);
  // text_width performs the overflow check before any coordinate arithmetic.
  (void)text_width(text, scale);

  std::int64_t cursor = x;
  for (std::size_t index = 0; index < text.size(); ++index) {
    unsigned char character = static_cast<unsigned char>(text[index]);
    if (is_degree_sign(text, index)) {
      character = 0xb0;
      ++index;
    }
    const Glyph glyph = glyph_for(character);
    for (int row = 0; row < 7; ++row) {
      for (int column = 0; column < 5; ++column) {
        if ((glyph[static_cast<std::size_t>(row)] &
             (1u << (4 - column))) != 0) {
          const std::int64_t pixel_x = cursor +
                                       static_cast<std::int64_t>(column) * scale;
          const std::int64_t pixel_y =
              static_cast<std::int64_t>(y) +
              static_cast<std::int64_t>(row) * scale;
          if (pixel_x < kWidth && pixel_y < kHeight) {
            fill_rect(static_cast<int>(pixel_x), static_cast<int>(pixel_y),
                      scale, scale, color);
          }
        }
      }
    }
    cursor += static_cast<std::int64_t>(6) * scale;
  }
}

Frame Canvas::pack() const {
  Frame frame(kFrameBytes, 0);
  for (std::size_t index = 0; index < pixels_.size(); index += 2) {
    frame[index / 2] = static_cast<std::uint8_t>(
        (pixels_[index] << 4) | (pixels_[index + 1] & 0x0f));
  }
  return frame;
}

}  // namespace weather_frame
