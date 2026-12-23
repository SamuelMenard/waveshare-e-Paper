#include "raspberry_pi.hpp"

#include <stdexcept>

#if defined(__linux__)
#include <algorithm>
#include <cerrno>
#include <fstream>
#include <string>
#include <system_error>
#include <thread>

#include <fcntl.h>
#include <linux/gpio.h>
#include <linux/spi/spidev.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace weather_frame {
namespace {

constexpr char kSpiDevice[] = "/dev/spidev0.0";
constexpr int kReset = 0;  // Indices in the output line handle.
constexpr int kDc = 1;
constexpr int kPower = 2;
constexpr std::size_t kDefaultChunkSize = 4096;
#ifdef GPIOHANDLE_REQUEST_BIAS_PULL_DOWN
constexpr auto kPullDown = GPIOHANDLE_REQUEST_BIAS_PULL_DOWN;
#else
// Stable GPIO v1 UAPI bit, even when building with userspace headers predating bias support.
constexpr unsigned int kPullDown = 1U << 6;
#endif

template <typename Call>
auto retry_on_eintr(Call call) noexcept {
    auto result = call();
    while (result == -1 && errno == EINTR) {
        result = call();
    }
    return result;
}

class FileDescriptor {
public:
    FileDescriptor() = default;
    FileDescriptor(const FileDescriptor&) = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;

    ~FileDescriptor() {
        if (fd_ >= 0) {
            // On Linux close() releases the descriptor even on EINTR. Do not retry.
            ::close(fd_);
        }
    }

    int get() const noexcept { return fd_; }
    void adopt(int fd) noexcept { fd_ = fd; }  // Only used to populate an empty owner.

private:
    int fd_ = -1;
};

[[noreturn]] void fail(int error, const std::string& context) {
    throw std::system_error(error, std::generic_category(), context);
}

void open_device(FileDescriptor& fd, const char* path, const char* setup_hint) {
    const int opened = retry_on_eintr([&] { return ::open(path, O_RDWR | O_CLOEXEC); });
    if (opened < 0) {
        const int error = errno;
        fail(error, std::string("open ") + path + "; " + setup_hint
                        + " and check device permissions (user groups/ACLs)");
    }
    fd.adopt(opened);
}

int request_lines(int fd, gpiohandle_request& request) {
    return retry_on_eintr([&] { return ::ioctl(fd, GPIO_GET_LINEHANDLE_IOCTL, &request); });
}

[[noreturn]] void fail_line_request(int error, const std::string& device, const char* lines) {
    std::string context = "request " + std::string(lines) + " on " + device + " via GPIO chardev v1";
    if (error == ENOTTY || error == ENOSYS || error == EOPNOTSUPP) {
        context += "; use a Raspberry Pi OS kernel with GPIO chardev v1 support";
    } else if (error == EBUSY) {
        context += "; stop other programs using these GPIO lines and check pin overlays";
    } else if (error == EINVAL) {
        context += "; check that this gpiochip exposes the BCM header GPIO offsets";
    } else if (error == EACCES || error == EPERM) {
        context += "; check device permissions (user groups/ACLs)";
    }
    fail(error, context);
}

std::size_t spi_chunk_size() {
    std::ifstream parameter("/sys/module/spidev/parameters/bufsiz");
    long long size = 0;
    if (parameter >> size && size > 0 && size < static_cast<long long>(kDefaultChunkSize)) {
        return static_cast<std::size_t>(size);
    }
    return kDefaultChunkSize;
}

class RaspberryPiTransport final : public PanelTransport {
public:
    void initialize(unsigned int gpiochip) {
        const auto device = "/dev/gpiochip" + std::to_string(gpiochip);
        FileDescriptor chip;
        open_device(chip, device.c_str(), "select the gpiochip for the BCM header GPIOs");
        open_device(spi_, kSpiDevice, "enable SPI0 CE0 in raspi-config and check the SPI overlay");

        gpiohandle_request outputs{};
        outputs.lines = 3;
        outputs.lineoffsets[kReset] = 17;
        outputs.lineoffsets[kDc] = 25;
        outputs.lineoffsets[kPower] = 18;
        outputs.flags = GPIOHANDLE_REQUEST_OUTPUT;  // Zero-initialized default_values: all low.
        constexpr char label[] = "weather-frame";
        std::copy_n(label, sizeof(label), outputs.consumer_label);
        if (request_lines(chip.get(), outputs) < 0) {
            const int error = errno;
            fail_line_request(error, device, "GPIO17 (RST), GPIO25 (DC), GPIO18 (power-enable)");
        }
        outputs_.adopt(outputs.fd);

        gpiohandle_request busy{};
        busy.lines = 1;
        busy.lineoffsets[0] = 24;
        busy.flags = GPIOHANDLE_REQUEST_INPUT | kPullDown;
        std::copy_n(label, sizeof(label), busy.consumer_label);
        int result = request_lines(chip.get(), busy);
        // Pre-bias v1 kernels reject unknown flags with EINVAL; a provider can also
        // reject the bias as unsupported. In either case the adapter must drive BUSY
        // without relying on the SoC's internal pull-down.
        if (result < 0 && (errno == EINVAL || errno == EOPNOTSUPP)) {
            busy.flags = GPIOHANDLE_REQUEST_INPUT;
            result = request_lines(chip.get(), busy);
        }
        if (result < 0) {
            const int error = errno;
            fail_line_request(error, device, "GPIO24 (BUSY)");
        }
        busy_.adopt(busy.fd);

        // The kernel owns CE0 (GPIO8), selected by /dev/spidev0.0.
        std::uint32_t mode = SPI_MODE_0;
        std::uint8_t lsb_first = 0;
        std::uint8_t bits = 8;
        std::uint32_t speed = 4'000'000;
        spi_option(SPI_IOC_WR_MODE32, &mode, "set mode 0 with hardware CE0");
        spi_option(SPI_IOC_WR_LSB_FIRST, &lsb_first, "set MSB-first bit order");
        spi_option(SPI_IOC_WR_BITS_PER_WORD, &bits, "set 8 bits per word");
        spi_option(SPI_IOC_WR_MAX_SPEED_HZ, &speed, "set 4 MHz speed");
        chunk_size_ = spi_chunk_size();
        set_output(kPower, true);
    }

    ~RaspberryPiTransport() override {
        if (outputs_.get() >= 0) {
            // Best effort, even if initialization failed after claiming the lines.
            // Do not send SPI commands here: the panel may still be BUSY or disconnected.
            gpiohandle_data low{};
            retry_on_eintr([&] {
                return ::ioctl(outputs_.get(), GPIOHANDLE_SET_LINE_VALUES_IOCTL, &low);
            });
        }
    }

    void reset(bool high) override { set_output(kReset, high); }

    void command(std::uint8_t byte) override {
        set_output(kDc, false);
        write_spi(&byte, 1);
    }

    void data(const std::uint8_t* bytes, std::size_t size) override {
        if (size != 0) {
            set_output(kDc, true);
            write_spi(bytes, size);
        }
    }

    bool ready() override {
        gpiohandle_data levels{};
        if (retry_on_eintr([&] {
                return ::ioctl(busy_.get(), GPIOHANDLE_GET_LINE_VALUES_IOCTL, &levels);
            }) < 0) {
            const int error = errno;
            fail(error, "read GPIO24 (BUSY) via GPIO chardev v1");
        }
        return levels.values[0] != 0;
    }

    void delay_ms(unsigned ms) override { std::this_thread::sleep_for(std::chrono::milliseconds{ms}); }

private:
    void set_output(int line, bool high) {
        levels_.values[line] = high ? 1 : 0;
        if (retry_on_eintr([&] {
                return ::ioctl(outputs_.get(), GPIOHANDLE_SET_LINE_VALUES_IOCTL, &levels_);
            }) < 0) {
            const int error = errno;
            constexpr const char* names[] = {"GPIO17 (RST)", "GPIO25 (DC)", "GPIO18 (power-enable)"};
            fail(error, std::string("set ") + names[line] + " via GPIO chardev v1");
        }
    }

    void spi_option(unsigned long request, void* value, const char* operation) {
        if (retry_on_eintr([&] { return ::ioctl(spi_.get(), request, value); }) < 0) {
            const int error = errno;
            fail(error, std::string(operation) + " on " + kSpiDevice
                            + "; verify the SPI0 controller and spidev driver");
        }
    }

    void write_spi(const std::uint8_t* bytes, std::size_t remaining) {
        while (remaining != 0) {
            const auto count = std::min(remaining, chunk_size_);
            const auto written = retry_on_eintr([&] { return ::write(spi_.get(), bytes, count); });
            if (written < 0) {
                const int error = errno;
                fail(error, std::string("write ") + kSpiDevice
                                + (error == EMSGSIZE ? "; check the spidev bufsiz parameter" : ""));
            }
            if (written == 0) {
                throw std::runtime_error(std::string("write ") + kSpiDevice + " returned zero bytes");
            }
            // Advance past any bytes accepted in a short write. DC stays unchanged
            // across all writes while the kernel cycles CE0 for each transfer.
            bytes += written;
            remaining -= static_cast<std::size_t>(written);
        }
    }

    FileDescriptor spi_;
    FileDescriptor outputs_;
    FileDescriptor busy_;
    gpiohandle_data levels_{};
    std::size_t chunk_size_ = kDefaultChunkSize;
};

}  // namespace

std::unique_ptr<PanelTransport> open_raspberry_pi(unsigned int gpiochip) {
    auto transport = std::make_unique<RaspberryPiTransport>();
    transport->initialize(gpiochip);
    return transport;
}

}  // namespace weather_frame

#else

namespace weather_frame {

std::unique_ptr<PanelTransport> open_raspberry_pi(unsigned int) {
    throw std::runtime_error(
        "display/clear require Linux on a Raspberry Pi with SPI and GPIO enabled; "
        "use preview to render without hardware");
}

}  // namespace weather_frame

#endif
