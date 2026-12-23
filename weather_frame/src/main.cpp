#include "frame.hpp"
#include "panel.hpp"
#include "raspberry_pi.hpp"
#include "scene.hpp"

#include <charconv>
#include <exception>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

constexpr auto kUsage =
    "Render a sample weather card for the Waveshare EPD_7in3e.\n\n"
    "Usage:\n"
    "  weather-frame preview [--output FILE] [--icon PNG]\n"
    "  weather-frame display [--icon PNG] [--gpiochip N]\n"
    "  weather-frame clear [--gpiochip N]\n\n"
    "Preview defaults to weather-preview.png; GPIO defaults to /dev/gpiochip0.\n";

struct Options {
    explicit Options(std::string_view action) : command(action) {}
    std::string_view command;
    std::optional<std::string> icon;
    std::string output = "weather-preview.png";
    unsigned int gpiochip = 0;
};

bool is_help(std::string_view arg) {
    return arg == "--help" || arg == "-h";
}

unsigned int parse_gpiochip(std::string_view value) {
    unsigned int chip = 0;
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, chip);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        throw std::invalid_argument("--gpiochip must be a non-negative integer");
    }
    return chip;
}

std::optional<Options> parse_options(int argc, char* argv[]) {
    if (argc == 1 || is_help(argv[1])) {
        return std::nullopt;
    }
    Options options(argv[1]);
    if (options.command != "preview" && options.command != "display" &&
        options.command != "clear") {
        throw std::invalid_argument("unknown command: " + std::string(options.command));
    }
    for (int i = 2; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (is_help(flag)) {
            return std::nullopt;
        }
        const bool icon = flag == "--icon" && options.command != "clear";
        const bool output = flag == "--output" && options.command == "preview";
        const bool chip = flag == "--gpiochip" && options.command != "preview";
        if (!icon && !output && !chip) {
            throw std::invalid_argument("unexpected option: " + std::string(flag));
        }
        if (++i == argc || argv[i][0] == '\0' ||
            std::string_view(argv[i]).substr(0, 2) == "--") {
            throw std::invalid_argument("missing value for " + std::string(flag));
        }
        if (icon) {
            options.icon = argv[i];
        } else if (output) {
            options.output = argv[i];
        } else {
            options.gpiochip = parse_gpiochip(argv[i]);
        }
    }
    return options;
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        const auto options = parse_options(argc, argv);
        if (!options) {
            std::cout << kUsage;
            return 0;
        }

        using namespace weather_frame;
        const auto frame = options->command == "clear"
            ? Frame(kFrameBytes, 0x11)  // Two white pixels per byte.
            : render_demo(options->icon);

        if (options->command == "preview") {
            write_preview_png(frame, options->output);
            std::cout << "Preview saved to " << options->output << '\n';
        } else {
            auto transport = open_raspberry_pi(options->gpiochip);
            Panel(*transport).display(frame);
            transport.reset();
            std::cout << "Panel refreshed and put to sleep.\n";
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "weather-frame: " << error.what() << '\n';
        return 1;
    }
}
