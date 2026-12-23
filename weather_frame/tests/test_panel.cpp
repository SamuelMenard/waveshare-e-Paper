#include "panel.hpp"
#include "raspberry_pi.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using weather_frame::Frame;
using weather_frame::Panel;
using weather_frame::PanelTransport;
using weather_frame::kFrameBytes;
using namespace std::chrono_literals;

enum class Kind { reset, delay, command, data, ready };

struct Event {
    Kind kind;
    unsigned value;
    Frame bytes{};

    bool operator==(const Event& other) const {
        return kind == other.kind && value == other.value && bytes == other.bytes;
    }
};

using Trace = std::vector<Event>;

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void require_trace(const Trace& actual, const Trace& expected) {
    require(actual.size() == expected.size(),
            "Trace length " + std::to_string(actual.size()) + ", expected "
                + std::to_string(expected.size()));
    for (std::size_t i = 0; i < actual.size(); ++i) {
        if (!(actual[i] == expected[i])) {
            throw std::runtime_error("Trace mismatch at operation " + std::to_string(i));
        }
    }
}

class RecordingTransport final : public PanelTransport {
public:
    void reset(bool high) override { events.push_back({Kind::reset, high}); }
    void command(std::uint8_t byte) override { events.push_back({Kind::command, byte}); }
    void data(const std::uint8_t* bytes, std::size_t size) override {
        events.push_back({Kind::data, 0, Frame(bytes, bytes + size)});
    }
    bool ready() override {
        time += read_time;
        const bool idle = read_index < ready_script.size() && ready_script[read_index++];
        events.push_back({Kind::ready, idle});
        return idle;
    }
    void delay_ms(unsigned ms) override {
        events.push_back({Kind::delay, ms});
        time += std::chrono::milliseconds{ms};
    }
    Clock::time_point now() override { return time; }

    Trace events;
    std::vector<bool> ready_script;
    Clock::time_point time{};
    std::chrono::milliseconds read_time{0};

private:
    std::size_t read_index = 0;
};

constexpr std::array<const char*, 6> kWaits{{"reset", "initial power-on", "refresh power-on",
                                          "display refresh", "refresh power-off", "pre-sleep power-off"}};

Trace expected_display(const Frame& frame, std::size_t stuck_at = kWaits.size()) {
    Trace expected{{Kind::reset, 1}, {Kind::delay, 20}, {Kind::reset, 0},
                   {Kind::delay, 2}, {Kind::reset, 1}, {Kind::delay, 20}};
    std::size_t phase = 0;
    const auto wait = [&] {
        expected.insert(expected.end(), {{Kind::ready, 0}, {Kind::delay, 1}});
        if (phase++ == stuck_at) {
            expected.insert(expected.end(), {{Kind::ready, 0}, {Kind::delay, 1}});
            return false;
        }
        expected.push_back({Kind::ready, 1});
        return true;
    };
    const auto reg = [&](std::uint8_t command, Frame data) {
        expected.push_back({Kind::command, command});
        for (const auto byte : data) {
            expected.push_back({Kind::data, 0, {byte}});
        }
    };

    if (!wait()) {
        return expected;
    }
    expected.push_back({Kind::delay, 30});
    reg(0xAA, {0x49, 0x55, 0x20, 0x08, 0x09, 0x18});
    reg(0x01, {0x3F});
    reg(0x00, {0x5F, 0x69});
    reg(0x03, {0x00, 0x54, 0x00, 0x44});
    reg(0x05, {0x40, 0x1F, 0x1F, 0x2C});
    reg(0x06, {0x6F, 0x1F, 0x17, 0x49});
    reg(0x08, {0x6F, 0x1F, 0x1F, 0x22});
    reg(0x30, {0x03});
    reg(0x50, {0x3F});
    reg(0x60, {0x02, 0x00});
    reg(0x61, {0x03, 0x20, 0x01, 0xE0});
    reg(0x84, {0x01});
    reg(0xE3, {0x2F});
    reg(0x04, {});
    if (!wait()) {
        return expected;
    }
    expected.push_back({Kind::command, 0x10});
    expected.push_back({Kind::data, 0, frame});
    reg(0x04, {});
    if (!wait()) {
        return expected;
    }
    reg(0x06, {0x6F, 0x1F, 0x17, 0x49});
    reg(0x12, {0x00});
    if (!wait()) {
        return expected;
    }
    reg(0x02, {0x00});
    if (!wait()) {
        return expected;
    }
    reg(0x02, {0x00});
    if (!wait()) {
        return expected;
    }
    reg(0x07, {0xA5});
    expected.push_back({Kind::delay, 2000});
    return expected;
}

void require_timeout(Panel& panel, const Frame& frame, const char* phase) {
    try {
        panel.display(frame);
    } catch (const std::runtime_error& error) {
        const auto expected = std::string("BUSY timeout waiting for ") + phase;
        require(std::string(error.what()).find(expected) != std::string::npos,
                "Wrong error for timeout at " + std::string(phase) + ": " + error.what());
        return;
    }
    throw std::runtime_error("Expected timeout at " + std::string(phase));
}

void test_protocol(const Frame& frame) {
    RecordingTransport transport;
    for (std::size_t i = 0; i < kWaits.size(); ++i) {
        transport.ready_script.insert(transport.ready_script.end(), {false, true});
    }
    // Each phase delays 1 ms, so the transaction succeeds only if budgets are independent.
    Panel panel(transport, 2ms);
    panel.display(frame);
    require_trace(transport.events, expected_display(frame));
}

void test_timeouts(const Frame& frame) {
    for (std::size_t i = 0; i < kWaits.size(); ++i) {
        RecordingTransport transport;
        for (std::size_t previous = 0; previous < i; ++previous) {
            transport.ready_script.insert(transport.ready_script.end(), {false, true});
        }
        // Low remains low after the script ends; no further command, wait, or sleep is allowed.
        Panel panel(transport, 2ms);
        require_timeout(panel, frame, kWaits[i]);
        require_trace(transport.events, expected_display(frame, i));
    }

    RecordingTransport almost_late;
    almost_late.read_time = 60s - 1ms;
    almost_late.ready_script.assign(kWaits.size(), true);
    Panel(almost_late).display(frame);  // Almost a full minute is still within each default budget.
    require(!almost_late.events.empty() && almost_late.events.back() == Event{Kind::delay, 2000},
            "Sleep delay is missing");

    RecordingTransport too_late;
    too_late.read_time = 60s;
    too_late.ready_script = {true};  // High is observed only at the deadline.
    Panel panel(too_late);
    require_timeout(panel, frame, "reset");
    require_trace(too_late.events, {{Kind::reset, 1}, {Kind::delay, 20}, {Kind::reset, 0},
                                    {Kind::delay, 2}, {Kind::reset, 1}, {Kind::delay, 20},
                                    {Kind::ready, 1}});
}

void test_invalid_frame(const Frame& frame) {
    RecordingTransport transport;
    Panel panel(transport);
    try {
        panel.display(frame);
    } catch (const std::invalid_argument&) {
        require(transport.events.empty(), "Invalid frame touched the transport");
        return;
    }
    throw std::runtime_error("Expected invalid frame to be rejected");
}

#if !defined(__linux__)
void test_non_linux_message() {
    try {
        weather_frame::open_raspberry_pi();
    } catch (const std::runtime_error& error) {
        const std::string message = error.what();
        require(message.find("Linux") != std::string::npos
                    && message.find("preview") != std::string::npos,
                "Non-Linux transport error should describe the requirement and preview option");
        return;
    }
    throw std::runtime_error("Expected opening the Pi transport to fail on non-Linux");
}
#endif

}  // namespace

int main() {
    try {
        constexpr std::array<std::uint8_t, 7> packed_colors{{0x15, 0x23, 0x60, 0x56, 0x31, 0x02, 0x65}};
        Frame frame(kFrameBytes);
        for (std::size_t i = 0; i < frame.size(); ++i) {
            frame[i] = packed_colors[i % packed_colors.size()];
        }
        test_protocol(frame);
        test_timeouts(frame);
        test_invalid_frame(Frame(kFrameBytes - 1, 0x11));
        test_invalid_frame(Frame(kFrameBytes + 1, 0x11));
        frame.back() = 0x14;  // Reserved color in the low nibble of the last byte.
        test_invalid_frame(frame);
        frame.back() = 0xF1;  // Reserved color in the high nibble.
        test_invalid_frame(frame);
#if !defined(__linux__)
        test_non_linux_message();
#endif
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Panel test failed: " << error.what() << '\n';
        return 1;
    }
}
