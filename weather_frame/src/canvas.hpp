#pragma once

#include "frame.hpp"

#include <string_view>
#include <vector>

namespace weather_frame {

class Canvas {
 public:
  explicit Canvas(ColorCode background = ColorCode::white);

  constexpr int width() const noexcept { return kWidth; }
  constexpr int height() const noexcept { return kHeight; }

  void clear(ColorCode color);
  void set_pixel(int x, int y, ColorCode color);
  ColorCode pixel(int x, int y) const;

  void fill_rect(int x, int y, int width, int height, ColorCode color);
  void draw_rect(int x, int y, int width, int height, ColorCode color);
  void draw_line(int x0, int y0, int x1, int y1, ColorCode color);
  void fill_circle(int center_x, int center_y, int radius, ColorCode color);

  void draw_text(int x, int y, std::string_view text, ColorCode color,
                 int scale = 1);
  int text_width(std::string_view text, int scale = 1) const;

  Frame pack() const;

 private:
  std::vector<std::uint8_t> pixels_;
};

}  // namespace weather_frame
