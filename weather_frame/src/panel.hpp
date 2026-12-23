#pragma once

#include "frame.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace weather_frame {

class PanelTransport {
public:
    using Clock = std::chrono::steady_clock;

    virtual ~PanelTransport() = default;
    virtual void reset(bool high) = 0;
    virtual void command(std::uint8_t byte) = 0;
    // Consume the bytes before returning; callers may provide temporary storage.
    virtual void data(const std::uint8_t* bytes, std::size_t size) = 0;
    virtual bool ready() = 0;  // BUSY high means the panel is idle.
    virtual void delay_ms(unsigned ms) = 0;
    virtual Clock::time_point now() { return Clock::now(); }
};

class Panel {
public:
    explicit Panel(PanelTransport& transport,
                   std::chrono::milliseconds busy_timeout = std::chrono::seconds{60});

    void display(const Frame& frame);

private:
    void wait_ready(const char* phase);
    void write_register(std::uint8_t command, std::initializer_list<std::uint8_t> bytes);

    PanelTransport& transport_;
    std::chrono::milliseconds busy_timeout_;
};

}  // namespace weather_frame
