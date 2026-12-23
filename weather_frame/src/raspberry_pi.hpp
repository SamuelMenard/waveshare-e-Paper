#pragma once

#include "panel.hpp"

#include <memory>

namespace weather_frame {

// Opens and powers the panel transport on Linux. Destroy it to release the lines and power.
std::unique_ptr<PanelTransport> open_raspberry_pi(unsigned int gpiochip = 0);

}  // namespace weather_frame
