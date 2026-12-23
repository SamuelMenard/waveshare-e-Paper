#include "scene.hpp"

#include "canvas.hpp"

#include <png.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace weather_frame {
namespace {

struct PngImage {
  png_image image{};

  PngImage() { image.version = PNG_IMAGE_VERSION; }
  ~PngImage() { png_image_free(&image); }

  PngImage(const PngImage&) = delete;
  PngImage& operator=(const PngImage&) = delete;
};

struct RgbaImage {
  int width;
  int height;
  std::vector<std::uint8_t> pixels;
};

constexpr png_uint_32 kMaxIconDimension = 8192;
constexpr std::uint64_t kMaxIconPixels = 16u * 1024u * 1024u;

RgbaImage read_icon_png(const std::string& path) {
  if (path.empty()) {
    throw std::invalid_argument("icon path must not be empty");
  }

  PngImage png;
  if (!png_image_begin_read_from_file(&png.image, path.c_str())) {
    const std::string error = png.image.message;
    throw std::runtime_error("cannot read icon PNG '" + path + "': " + error);
  }

  const png_uint_32 width = png.image.width;
  const png_uint_32 height = png.image.height;
  if (width == 0 || height == 0 || width > kMaxIconDimension ||
      height > kMaxIconDimension ||
      static_cast<std::uint64_t>(width) * height > kMaxIconPixels) {
    throw std::runtime_error("icon PNG dimensions are empty or too large");
  }

  png.image.format = PNG_FORMAT_RGBA;
  const png_alloc_size_t decoded_size = PNG_IMAGE_SIZE(png.image);
  if (decoded_size == 0 ||
      decoded_size > std::numeric_limits<std::size_t>::max()) {
    throw std::runtime_error("icon PNG decoded size is invalid");
  }
  std::vector<std::uint8_t> pixels(static_cast<std::size_t>(decoded_size));
  if (!png_image_finish_read(&png.image, nullptr, pixels.data(), 0, nullptr)) {
    const std::string error = png.image.message;
    throw std::runtime_error("cannot decode icon PNG '" + path + "': " + error);
  }

  return {static_cast<int>(width), static_cast<int>(height), std::move(pixels)};
}

void draw_icon(Canvas& canvas, const RgbaImage& icon, int box_x, int box_y,
               int box_width, int box_height) {
  const double scale =
      std::min(static_cast<double>(box_width) / icon.width,
               static_cast<double>(box_height) / icon.height);
  const int draw_width =
      std::max(1, std::min(box_width, static_cast<int>(icon.width * scale)));
  const int draw_height =
      std::max(1, std::min(box_height, static_cast<int>(icon.height * scale)));
  const int draw_x = box_x + (box_width - draw_width) / 2;
  const int draw_y = box_y + (box_height - draw_height) / 2;

  for (int y = 0; y < draw_height; ++y) {
    const int source_y =
        std::min(icon.height - 1, (y * icon.height) / draw_height);
    for (int x = 0; x < draw_width; ++x) {
      const int source_x =
          std::min(icon.width - 1, (x * icon.width) / draw_width);
      const std::size_t source_index =
          (static_cast<std::size_t>(source_y) * icon.width + source_x) * 4;
      const std::uint8_t alpha = icon.pixels[source_index + 3];
      const RgbColor background =
          rgb_for(canvas.pixel(draw_x + x, draw_y + y));
      const unsigned int inverse_alpha = 255u - alpha;
      const auto composite = [alpha, inverse_alpha](std::uint8_t foreground,
                                                    std::uint8_t background) {
        return static_cast<std::uint8_t>(
            (static_cast<unsigned int>(foreground) * alpha +
             static_cast<unsigned int>(background) * inverse_alpha + 127u) /
            255u);
      };
      const ColorCode color =
          quantize_rgb(composite(icon.pixels[source_index], background.red),
                       composite(icon.pixels[source_index + 1],
                                 background.green),
                       composite(icon.pixels[source_index + 2],
                                 background.blue));
      canvas.set_pixel(draw_x + x, draw_y + y, color);
    }
  }
}

void draw_sun(Canvas& canvas, int center_x, int center_y, int radius) {
  const int ray_inner = radius + 11;
  const int ray_outer = radius + 26;
  for (int angle = 0; angle < 360; angle += 45) {
    const double radians = angle * 3.14159265358979323846 / 180.0;
    canvas.draw_line(
        center_x + static_cast<int>(std::lround(std::cos(radians) * ray_inner)),
        center_y + static_cast<int>(std::lround(std::sin(radians) * ray_inner)),
        center_x + static_cast<int>(std::lround(std::cos(radians) * ray_outer)),
        center_y + static_cast<int>(std::lround(std::sin(radians) * ray_outer)),
        ColorCode::yellow);
  }
  canvas.fill_circle(center_x, center_y, radius, ColorCode::yellow);
}

void draw_main_weather_icon(Canvas& canvas) {
  draw_sun(canvas, 633, 186, 43);

  // A white cloud with a blue outline, assembled from simple circles and bars.
  canvas.fill_circle(554, 236, 27, ColorCode::blue);
  canvas.fill_circle(587, 216, 36, ColorCode::blue);
  canvas.fill_circle(624, 236, 28, ColorCode::blue);
  canvas.fill_rect(550, 229, 106, 39, ColorCode::blue);
  canvas.fill_circle(554, 232, 21, ColorCode::white);
  canvas.fill_circle(587, 213, 30, ColorCode::white);
  canvas.fill_circle(624, 232, 22, ColorCode::white);
  canvas.fill_rect(556, 229, 94, 31, ColorCode::white);
}

void draw_small_sun(Canvas& canvas, int center_x, int center_y,
                    ColorCode color) {
  for (int angle = 0; angle < 360; angle += 90) {
    const double radians = angle * 3.14159265358979323846 / 180.0;
    canvas.draw_line(
        center_x + static_cast<int>(std::lround(std::cos(radians) * 12.0)),
        center_y + static_cast<int>(std::lround(std::sin(radians) * 12.0)),
        center_x + static_cast<int>(std::lround(std::cos(radians) * 17.0)),
        center_y + static_cast<int>(std::lround(std::sin(radians) * 17.0)),
        color);
  }
  canvas.fill_circle(center_x, center_y, 9, color);
}

void draw_forecast_column(Canvas& canvas, int x, const char* day,
                          int high, int low, ColorCode accent, bool cloudy) {
  canvas.draw_rect(x, 382, 211, 79, ColorCode::blue);
  canvas.fill_rect(x, 382, 211, 4, accent);
  canvas.draw_text(x + 15, 396, day, ColorCode::black, 2);
  draw_small_sun(canvas, x + 99, 419, accent);
  if (cloudy) {
    canvas.fill_circle(x + 113, 424, 9, ColorCode::blue);
    canvas.fill_circle(x + 125, 420, 11, ColorCode::blue);
    canvas.fill_rect(x + 109, 421, 22, 11, ColorCode::blue);
    canvas.fill_circle(x + 113, 422, 6, ColorCode::white);
    canvas.fill_circle(x + 125, 419, 8, ColorCode::white);
    canvas.fill_rect(x + 111, 422, 19, 8, ColorCode::white);
  }
  const std::string temperatures =
      std::to_string(high) + " / " + std::to_string(low);
  canvas.draw_text(x + 142, 407, temperatures, ColorCode::black, 1);
}

}  // namespace

Frame render_demo(const std::optional<std::string>& icon_path) {
  Canvas canvas(ColorCode::white);
  canvas.fill_rect(0, 0, kWidth, 10, ColorCode::yellow);
  canvas.draw_text(48, 33, "WEATHER", ColorCode::black, 3);
  canvas.draw_text(542, 48, "MONDAY / JUNE 16", ColorCode::blue, 2);
  canvas.fill_rect(48, 91, 704, 2, ColorCode::blue);

  canvas.draw_text(56, 119, "TODAY", ColorCode::blue, 2);
  canvas.draw_text(52, 151, "72\xc2\xb0" "F", ColorCode::black, 7);
  canvas.draw_text(58, 223, "PARTLY SUNNY", ColorCode::black, 2);
  canvas.draw_text(58, 253, "HIGH 76  LOW 61", ColorCode::blue, 2);

  if (icon_path.has_value()) {
    const RgbaImage icon = read_icon_png(*icon_path);
    draw_icon(canvas, icon, 474, 120, 286, 168);
  } else {
    draw_main_weather_icon(canvas);
  }
  canvas.draw_text(510, 303, "LIGHT BREEZE", ColorCode::blue, 2);

  canvas.fill_rect(48, 337, 704, 2, ColorCode::blue);
  canvas.draw_text(52, 352, "NEXT 3 DAYS", ColorCode::black, 2);
  draw_forecast_column(canvas, 52, "TUE", 76, 59, ColorCode::yellow, true);
  draw_forecast_column(canvas, 294, "WED", 74, 58, ColorCode::green, false);
  draw_forecast_column(canvas, 536, "THU", 71, 57, ColorCode::red, true);

  return canvas.pack();
}

void write_preview_png(const Frame& frame, const std::string& path) {
  validate_frame(frame);
  if (path.empty()) {
    throw std::invalid_argument("preview path must not be empty");
  }

  std::vector<std::uint8_t> pixels(
      static_cast<std::size_t>(kWidth) * kHeight * 3);
  for (std::size_t pixel_index = 0;
       pixel_index < static_cast<std::size_t>(kWidth) * kHeight;
       ++pixel_index) {
    const std::uint8_t packed = frame[pixel_index / 2];
    const std::uint8_t code =
        pixel_index % 2 == 0 ? static_cast<std::uint8_t>(packed >> 4)
                             : static_cast<std::uint8_t>(packed & 0x0f);
    const RgbColor rgb = rgb_for(static_cast<ColorCode>(code));
    const std::size_t output_index = pixel_index * 3;
    pixels[output_index] = rgb.red;
    pixels[output_index + 1] = rgb.green;
    pixels[output_index + 2] = rgb.blue;
  }

  PngImage png;
  png.image.width = kWidth;
  png.image.height = kHeight;
  png.image.format = PNG_FORMAT_RGB;
  if (!png_image_write_to_file(&png.image, path.c_str(), 0, pixels.data(),
                               kWidth * 3, nullptr)) {
    throw std::runtime_error("cannot write preview PNG '" + path + "': " +
                             std::string(png.image.message));
  }
}

}  // namespace weather_frame
