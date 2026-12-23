#include "panel.hpp"

#include <stdexcept>
#include <string>

namespace weather_frame {

Panel::Panel(PanelTransport& transport, std::chrono::milliseconds busy_timeout)
    : transport_(transport), busy_timeout_(busy_timeout) {
    if (busy_timeout_ < std::chrono::milliseconds::zero()) {
        throw std::invalid_argument("Panel BUSY timeout cannot be negative");
    }
}

void Panel::wait_ready(const char* phase) {
    const auto start = transport_.now();
    const auto expired = [&] {
        return std::chrono::duration_cast<std::chrono::milliseconds>(transport_.now() - start)
               >= busy_timeout_;
    };
    while (!expired()) {
        const bool idle = transport_.ready();
        if (expired()) {
            break;
        }
        if (idle) {
            return;
        }
        transport_.delay_ms(1);
    }
    throw std::runtime_error(std::string("Panel BUSY timeout waiting for ") + phase
                             + "; check panel power and GPIO24 (BUSY, active low)");
}

void Panel::write_register(std::uint8_t command, std::initializer_list<std::uint8_t> bytes) {
    transport_.command(command);
    // The controller's reference sequence sends register data one byte per CE0 cycle.
    for (const auto byte : bytes) {
        transport_.data(&byte, 1);
    }
}

// Waveshare EPD_7in3e command sequence. See THIRD_PARTY_NOTICES.md for attribution.
void Panel::display(const Frame& frame) {
    validate_frame(frame);

    transport_.reset(true);
    transport_.delay_ms(20);
    transport_.reset(false);
    transport_.delay_ms(2);
    transport_.reset(true);
    transport_.delay_ms(20);
    wait_ready("reset");
    transport_.delay_ms(30);

    write_register(0xAA, {0x49, 0x55, 0x20, 0x08, 0x09, 0x18});
    write_register(0x01, {0x3F});
    write_register(0x00, {0x5F, 0x69});
    write_register(0x03, {0x00, 0x54, 0x00, 0x44});
    write_register(0x05, {0x40, 0x1F, 0x1F, 0x2C});
    write_register(0x06, {0x6F, 0x1F, 0x17, 0x49});
    write_register(0x08, {0x6F, 0x1F, 0x1F, 0x22});
    write_register(0x30, {0x03});
    write_register(0x50, {0x3F});
    write_register(0x60, {0x02, 0x00});
    write_register(0x61, {0x03, 0x20, 0x01, 0xE0});
    write_register(0x84, {0x01});
    write_register(0xE3, {0x2F});
    transport_.command(0x04);
    wait_ready("initial power-on");

    transport_.command(0x10);
    transport_.data(frame.data(), frame.size());
    transport_.command(0x04);
    wait_ready("refresh power-on");
    write_register(0x06, {0x6F, 0x1F, 0x17, 0x49});
    write_register(0x12, {0x00});
    wait_ready("display refresh");
    write_register(0x02, {0x00});
    wait_ready("refresh power-off");

    write_register(0x02, {0x00});
    wait_ready("pre-sleep power-off");
    write_register(0x07, {0xA5});
    transport_.delay_ms(2000);
}

}  // namespace weather_frame
