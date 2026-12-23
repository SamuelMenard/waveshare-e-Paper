#include "canvas.hpp"
#include "scene.hpp"

#include <png.h>

#include <cstdio>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

void require(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

template <typename Function>
void require_throws(Function function, const std::string& message) {
  try {
    function();
  } catch (const std::exception&) {
    return;
  }
  throw std::runtime_error(message);
}

void write_icon_fixture(const std::string& path) {
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  image.width = 2;
  image.height = 1;
  image.format = PNG_FORMAT_RGBA;
  const std::uint8_t rgba[] = {
      0, 0, 0, 100,       // Partial black should blend with the white canvas.
      255, 255, 0, 255,   // Opaque yellow.
  };
  if (!png_image_write_to_file(&image, path.c_str(), 0, rgba, 0, nullptr)) {
    throw std::runtime_error("could not create PNG icon fixture: " +
                             std::string(image.message));
  }
}

struct DecodedPng {
  png_uint_32 width;
  png_uint_32 height;
  std::vector<std::uint8_t> rgb;
};

DecodedPng read_rgb_png(const std::string& path) {
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  if (!png_image_begin_read_from_file(&image, path.c_str())) {
    throw std::runtime_error("could not open preview PNG: " +
                             std::string(image.message));
  }
  image.format = PNG_FORMAT_RGB;
  std::vector<std::uint8_t> rgb(PNG_IMAGE_SIZE(image));
  if (!png_image_finish_read(&image, nullptr, rgb.data(), 0, nullptr)) {
    const std::string error = image.message;
    png_image_free(&image);
    throw std::runtime_error("could not decode preview PNG: " + error);
  }
  const png_uint_32 width = image.width;
  const png_uint_32 height = image.height;
  png_image_free(&image);
  return {width, height, std::move(rgb)};
}

void verify_rgb_pixel(const DecodedPng& image, int x, int y,
                      std::uint8_t red, std::uint8_t green,
                      std::uint8_t blue) {
  const std::size_t index =
      (static_cast<std::size_t>(y) * image.width + x) * 3;
  require(image.rgb[index] == red && image.rgb[index + 1] == green &&
              image.rgb[index + 2] == blue,
          "preview PNG pixel did not match the decoded frame");
}

}  // namespace

int main() {
  const std::string icon_path = "weather_frame_test_icon.png";
  const std::string preview_path = "weather_frame_test_preview.png";
  const std::string composite_preview_path =
      "weather_frame_test_composite_preview.png";
  try {
    require(weather_frame::kWidth == 800 && weather_frame::kHeight == 480,
            "frame dimensions must be 800 by 480");
    require(weather_frame::kFrameBytes == 192000,
            "packed frame must contain 192000 bytes");
    require(static_cast<std::uint8_t>(weather_frame::ColorCode::black) == 0 &&
                static_cast<std::uint8_t>(weather_frame::ColorCode::white) == 1 &&
                static_cast<std::uint8_t>(weather_frame::ColorCode::yellow) == 2 &&
                static_cast<std::uint8_t>(weather_frame::ColorCode::red) == 3 &&
                static_cast<std::uint8_t>(weather_frame::ColorCode::blue) == 5 &&
                static_cast<std::uint8_t>(weather_frame::ColorCode::green) == 6,
            "palette color codes must match the panel");
    require(weather_frame::quantize_rgb(0, 0, 0) ==
                    weather_frame::ColorCode::black &&
                weather_frame::quantize_rgb(255, 255, 0) ==
                    weather_frame::ColorCode::yellow &&
                weather_frame::quantize_rgb(0, 0, 255) ==
                    weather_frame::ColorCode::blue,
            "RGB quantization must choose the nearest panel color");

    weather_frame::Canvas canvas(weather_frame::ColorCode::white);
    require(canvas.width() == 800 && canvas.height() == 480,
            "canvas dimensions must match the frame");
    canvas.set_pixel(0, 0, weather_frame::ColorCode::red);
    canvas.set_pixel(1, 0, weather_frame::ColorCode::blue);
    const weather_frame::Frame packed = canvas.pack();
    require(packed.size() == weather_frame::kFrameBytes,
            "canvas packing must produce the fixed frame size");
    require(packed[0] == 0x35,
            "first pixel must occupy the high nibble and second the low nibble");
    require(packed[1] == 0x11, "following white pixels must pack as 0x11");
    require(weather_frame::frame_color_at(packed, 0, 0) ==
                    weather_frame::ColorCode::red &&
                weather_frame::frame_color_at(packed, 1, 0) ==
                    weather_frame::ColorCode::blue,
            "packed frame pixel lookup must decode both nibbles");

    canvas.clear(weather_frame::ColorCode::white);
    canvas.draw_text(10, 10, "72\xc2\xb0 PARTLY SUNNY", weather_frame::ColorCode::black, 2);
    require(canvas.pixel(10, 12) == weather_frame::ColorCode::white,
            "the glyph renderer should leave unset glyph pixels untouched");
    require(canvas.text_width("72\xc2\xb0", 2) == 34,
             "degree sign should occupy one bitmap glyph");
    require_throws(
        [&canvas] { canvas.text_width("A", std::numeric_limits<int>::max()); },
        "out-of-range text scale should be rejected");

    canvas.fill_rect(-2, -2, 3, 3, weather_frame::ColorCode::red);
    require(canvas.pixel(0, 0) == weather_frame::ColorCode::red &&
                canvas.pixel(1, 0) == weather_frame::ColorCode::white,
            "rectangles should clip to the canvas boundary");
    canvas.draw_line(std::numeric_limits<int>::min(), 479,
                     std::numeric_limits<int>::max(), 479,
                     weather_frame::ColorCode::green);
    require(canvas.pixel(0, 479) == weather_frame::ColorCode::green &&
                canvas.pixel(799, 479) == weather_frame::ColorCode::green,
            "lines should clip even for distant endpoints");

    const weather_frame::Frame demo = weather_frame::render_demo();
    require(demo.size() == weather_frame::kFrameBytes,
            "demo renderer must return the fixed frame size");
    require(demo == weather_frame::render_demo(),
            "demo rendering must be deterministic");
    require(weather_frame::frame_color_at(demo, 0, 0) ==
                    weather_frame::ColorCode::yellow,
            "demo should paint its yellow top accent");

    weather_frame::write_preview_png(demo, preview_path);
    const DecodedPng preview = read_rgb_png(preview_path);
    require(preview.width == 800 && preview.height == 480,
            "preview PNG must have the frame dimensions");
    verify_rgb_pixel(preview, 0, 0, 255, 255, 0);
    verify_rgb_pixel(preview, 799, 479,
                     weather_frame::rgb_for(
                         weather_frame::frame_color_at(demo, 799, 479))
                         .red,
                     weather_frame::rgb_for(
                         weather_frame::frame_color_at(demo, 799, 479))
                         .green,
                     weather_frame::rgb_for(
                         weather_frame::frame_color_at(demo, 799, 479))
                         .blue);

    write_icon_fixture(icon_path);
    const weather_frame::Frame composited = weather_frame::render_demo(icon_path);
    require(composited.size() == weather_frame::kFrameBytes,
            "icon composition must preserve the packed frame size");
    // The partially transparent black source pixel is blended with white, so
    // it quantizes to white; ignoring alpha would make this pixel black.
    require(weather_frame::frame_color_at(composited, 500, 150) ==
                    weather_frame::ColorCode::white,
            "icon alpha must be composited before palette quantization");
    require(weather_frame::frame_color_at(composited, 650, 150) ==
                    weather_frame::ColorCode::yellow,
            "icon should retain opaque source color after fitting");
    weather_frame::write_preview_png(composited, composite_preview_path);
    const DecodedPng composite_preview = read_rgb_png(composite_preview_path);
    require(composite_preview.width == 800 && composite_preview.height == 480,
            "composited preview PNG must have the frame dimensions");
    verify_rgb_pixel(composite_preview, 650, 150, 255, 255, 0);

    require_throws(
        [] { weather_frame::write_preview_png(weather_frame::Frame{}, "bad.png"); },
        "preview writer should reject an invalid frame size");
    weather_frame::Frame invalid_code(weather_frame::kFrameBytes, 0x11);
    invalid_code[0] = 0x41;
    require_throws(
        [&invalid_code] {
          weather_frame::write_preview_png(invalid_code, "bad.png");
        },
        "preview writer should reject reserved color codes");

    std::remove(icon_path.c_str());
    std::remove(preview_path.c_str());
    std::remove(composite_preview_path.c_str());
    std::cout << "render tests passed\n";
    return 0;
  } catch (const std::exception& error) {
    std::remove(icon_path.c_str());
    std::remove(preview_path.c_str());
    std::remove(composite_preview_path.c_str());
    std::cerr << "render test failure: " << error.what() << '\n';
    return 1;
  }
}
