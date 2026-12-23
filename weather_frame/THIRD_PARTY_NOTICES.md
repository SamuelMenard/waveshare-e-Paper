# Third-party notices

## Waveshare EPD_7in3e driver material

The panel initialization, refresh, and sleep sequence in this project is
adapted from the Waveshare C driver. Raspberry Pi transport conventions (SPI
mode and speed, CE0, and chunked transfers) were cross-checked against the
Waveshare Python implementation. The project retains the C driver's panel
protocol, but no Waveshare source code is imported or required at runtime.
Python is not a build or runtime dependency.

Source references in the repository:

- `RaspberryPi_JetsonNano/c/examples/EPD_7in3e_test.c`
- `RaspberryPi_JetsonNano/c/lib/e-Paper/EPD_7in3e.c`
- `RaspberryPi_JetsonNano/c/lib/e-Paper/EPD_7in3e.h`
- `RaspberryPi_JetsonNano/c/lib/Config/DEV_Config.c`
- `RaspberryPi_JetsonNano/python/examples/epd_7in3e_test.py`
- `RaspberryPi_JetsonNano/python/lib/waveshare_epd/epd7in3e.py`
- `RaspberryPi_JetsonNano/python/lib/waveshare_epd/epdconfig.py`

The upstream files identify the Waveshare team as author. Their headers grant
permission under the MIT License. The adapted driver material is provided
under that grant; this notice preserves the attribution and license terms:

> Copyright (c) Waveshare team
>
> Permission is hereby granted, free of charge, to any person obtaining a copy
> of this software and associated documentation files (the "Software"), to deal
> in the Software without restriction, including without limitation the rights
> to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
> copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in
> all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
> THE SOFTWARE.

## libpng

libpng is an external build/runtime dependency used for PNG input and output.
Its source is not copied into this project; consult the libpng distribution or
the relevant system package for its license and notices.

The small bitmap font is original project material embedded in the source and
does not add a third-party font dependency.
