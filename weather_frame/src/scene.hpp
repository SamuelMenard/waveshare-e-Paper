#pragma once

#include "frame.hpp"

#include <optional>
#include <string>

namespace weather_frame {

Frame render_demo(
    const std::optional<std::string>& icon_path = std::nullopt);
void write_preview_png(const Frame& frame, const std::string& path);

}  // namespace weather_frame
