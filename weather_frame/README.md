# EPD_7in3e weather-frame demo

`weather_frame` is a small, standalone C++17 demo for the Waveshare 7.3-inch
**EPD_7in3e** panel (800 × 480 pixels). It renders a deterministic sample card
with an icon, shapes, and text. It does **not** fetch live weather data; replace
the sample values and scene with a forecast source when extending it.

The preview is decoded from the exact packed color frame sent to the panel, so
it shows the rendered palette and pixel layout without requiring GPIO, SPI, or
a connected display. Icons and preview output are PNG files only. A tiny
bitmap font is embedded in the project; there is no Python runtime or other
font dependency.

## Requirements and build

The project requires a C++17 compiler, CMake 3.13 or newer, and libpng 1.6 or
newer.

On macOS, install Apple's Xcode Command Line Tools and the build dependencies:

```sh
xcode-select --install
brew install cmake libpng
```

On the original Raspberry Pi Zero W, use **32-bit Raspberry Pi OS Lite** that
supports its ARMv6 processor. The project is CLI/SSH-only; no desktop is
required. Do not use an ARMv7-only or 64-bit OS image for this board. Install
the build dependencies with:

```sh
sudo apt update
sudo apt install build-essential cmake libpng-dev linux-libc-dev
```

The `gpiod` package is optional and provides diagnostic utilities; it is not a
build or runtime dependency of this program.

You can copy just `weather_frame/` to the Pi over SSH; no other files in the
vendor repository are needed. Build it on the Pi rather than copying a Mac
executable. From `weather_frame/`, configure and build:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
(cd build && ctest --output-on-failure)
```

Run the commands below from the same directory:

```sh
# Render a PNG preview without opening hardware
./build/weather-frame preview
./build/weather-frame preview --output weather-preview.png --icon /path/to/icon.png

# Send one sample frame to the panel, then put the panel to sleep
./build/weather-frame display
./build/weather-frame display --icon /path/to/icon.png --gpiochip 0

# Explicitly refresh a blank white frame
./build/weather-frame clear
./build/weather-frame clear --gpiochip 0
```

`preview` defaults to `weather-preview.png`. `display` and `clear` each perform
one full-frame refresh; they do not run a polling loop. `display` does not clear
the panel before or after the refresh, so the image stays visible in sleep.
`clear` is the explicit white-frame operation.

## Raspberry Pi Zero W setup

Enable SPI headlessly with:

```sh
sudo raspi-config nonint do_spi 0
```

Here `0` enables SPI. Alternatively, open the terminal menu with
`sudo raspi-config` and choose **Interface Options** → **SPI**. The program
uses SPI0 hardware CE0 at `/dev/spidev0.0` and the Linux GPIO character device
at `/dev/gpiochip0` by default. The optional `--gpiochip N` argument selects
`/dev/gpiochipN`. After enabling SPI, verify `/dev/spidev0.0` exists; reboot
if it does not, then check again before running `display`.

GPIO access uses the Linux GPIO character-device **v1 ABI directly**. This is
the legacy ioctl interface; the program does not depend on or link against
libgpiod. Check that the running kernel provides v1 ABI support. If it does
not, this implementation cannot drive the panel GPIO lines. The optional
`gpiod` utilities can help inspect available chips and lines, but do not add
ABI support. If an older kernel does not support an internal pull-down, the
adapter must still drive the BUSY line reliably.

The account running the app needs permission to access both `/dev/spidev0.0`
and the selected `/dev/gpiochipN`. Check their ownership and mode with `ls -l`,
and the account's current groups with `id -nG`. Add the account to the
appropriate SPI and GPIO groups (or configure device ACLs) for the installed
Raspberry Pi OS image, then log out and back in. Group names and defaults vary
between OS releases. Avoid running the app as root just to work around an
unexplained permissions problem.

Connect the panel through the matching Waveshare Driver HAT/adapter for the
exact panel/module revision. Disconnect power before wiring. Follow that
board's pinout and power guidance: the panel/adapter's 3.3 V VCC connection is
not GPIO18. Some HATs use GPIO18 as an optional power-enable signal; it is not
a substitute for the board's VCC connection. Do not infer the power wiring
from a different HAT revision.

For reference, Waveshare's Raspberry Pi configuration maps DIN/MOSI to BCM
GPIO10, CLK/SCLK to GPIO11, CS to GPIO8 (SPI0 CE0), DC to GPIO25, RST to GPIO17,
and BUSY to GPIO24. This app also drives BCM GPIO18 as a board power-enable
output. Treat these as signal names and BCM GPIO numbers, not physical header
positions: check the documentation for the exact matching adapter before
connecting anything. GPIO18 may control a HAT power switch; it is separate from
the 3.3 V VCC connection.

## What the panel receives

The renderer produces an 800 × 480 image in the panel's six defined colors:
black (index 0), white (1), yellow (2), red (3), blue (5), and green (6).
Each pixel is a 4-bit color index. Pixels are ordered across each row, then
down the frame; the first pixel goes in a byte's high nibble and the next in
its low nibble. The packed frame is therefore 800 × 480 ÷ 2 = **192,000
bytes**. Index 4 is not used (the upstream orange entry is commented out), and
codes 7–15 are also unsupported/reserved.

SPI uses `/dev/spidev0.0` (SPI0 CE0), mode 0, MSB first, at 4 MHz. The Pi
clocks command and image bytes out on MOSI using SCLK. DC tells the panel
how to interpret the bytes (low for a command, high for data), and CE0
selects it for transfers. No MISO line is needed: RST resets the controller,
and the Pi reads its state on the separate BUSY pin. BUSY is low while the
controller is working and high when ready. Each BUSY wait has a 60-second
deadline.

The driver retains the EPD_7in3e reset and register initialization sequence
from the Waveshare C driver. It powers on and waits for BUSY to release, then
sends command `0x10` followed by the raw frame, not a PNG or BMP file. For
refresh it powers on and waits again, applies the
additional `0x06` setting, issues display refresh (`0x12`), waits for the
refresh, and powers off (`0x02`). Shutdown requests power-off and waits once
more before deep sleep (`0x07`, data `0xA5`), then preserves the two-second
final delay used by the Waveshare example. This is a full-frame refresh, not a
partial update. SPI transport settings and transfer conventions were also
cross-checked against Waveshare's Python implementation; Python is not needed
to build or run this project.

## Editing and hardware checks

The sample layout and content are editable in `src/scene.cpp`. The reusable
drawing and text API is in `src/canvas.hpp`; panel protocol and frame transfer
are in `src/panel.cpp`; Raspberry Pi SPI/GPIO access is in
`src/raspberry_pi.cpp`.

1. Run `./build/weather-frame preview` first and inspect the PNG. This exercises
   scene rendering and frame packing without touching hardware. Raspberry Pi OS
   Lite needs no desktop to create it; view the PNG on a Mac, or copy it from
   the Pi over SSH, for example: `scp <user>@<pi-host>:/path/to/weather-preview.png .`
2. Confirm SPI is enabled and `/dev/spidev0.0` exists; check access to that
   device and the selected GPIO chip.
3. With power disconnected, verify the matching adapter's wiring and supply
   requirements against its vendor documentation. Reconnect power only after
   checking the connections.
4. Try one `display` refresh and watch for a BUSY timeout or transport error.
   Use `clear` only when you intentionally want a white frame.

The software has **not yet been validated on a physical panel**. Panel and HAT
revisions can differ, so verify the exact hardware documentation before
powering it.

For implementation provenance, source references and license terms are
recorded in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
