# DashKit Ambilight

Arduino firmware for a Seeed Studio XIAO ESP32S3 with one addressable ambient
LED. The LED displays warm orange (RGB 255, 140, 0) at 40% brightness as soon
as the board starts. It can mirror interior color received from DashKit and
still accepts direct BLE RGB writes.

## Hardware

Connect the LED's DIN to the XIAO's D1 (GPIO2), share ground, and supply the
LED with the voltage specified for the part. Use a 3.3 V to 5 V logic level
shifter for a 5 V pixel that requires a 5 V logic signal.
[XIAO pinout](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/).

- **WS2812B RGB** is the default and sends 24 bits per pixel.
- **SK6812 RGB plus warm white** uses 32 bits per pixel. Set
  `AMBILIGHT_SK6812_RGBW` to `1` in the sketch or use the build flag below.
  The RGB command sets the three color emitters and sends zero for the white
  emitter. This mode is for a pixel with one warm-white channel, commonly
  sold as RGBWW. [SK6812 RGBW datasheet](https://cdn-shop.adafruit.com/product-files/2757/p2757_SK6812RGBW_REV01.pdf).

## Build and upload

For Arduino IDE, place the repository in your sketchbook's `libraries` folder
so the IDE can compile the code in `src/`. Install the ESP32 board package,
FastLED, and NimBLE-Arduino, then open `dashkit_ambilight/dashkit_ambilight.ino`
and select **XIAO_ESP32S3**. With Arduino CLI, run these commands from the
repository root.

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.5 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install FastLED@3.10.9 NimBLE-Arduino@2.5.1

# WS2812B
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 --library . dashkit_ambilight

# SK6812 with a warm-white channel
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 --library . --build-property compiler.cpp.extra_flags=-DAMBILIGHT_SK6812_RGBW=1 dashkit_ambilight
```

For CLI upload, add `--upload --port COMx` to the compile command for your
pixel and substitute your board's serial port.

## BLE color command

| Field | Value |
| --- | --- |
| Advertised name | `DashKit Ambilight` (active scan response) |
| Advertised service UUID | `56d349f0-bc4b-4acd-a431-bb16e2e04681` |
| Color characteristic UUID | `4904c165-e1e5-4ec0-afa1-ebd8517e8159` |
| Write type | Write with response over an encrypted connection |
| Payload | Exactly three unsigned bytes in red, green, blue order |

DashPilot Commander needs to discover the service as a BLE central, pair
using Just Works, and write those bytes. The UUIDs define this project's
peripheral protocol and must match the sender's configuration. For a bench
test with a BLE client, write hex bytes `FF 00 00` for red, `00 00 FF`
for blue, or `00 00 00` to turn the pixel off. Writes of other lengths
leave the LED color unchanged. Advertising resumes on disconnect.

## Tesla interior ambient lighting

The firmware also acts as a BLE central and subscribes to the DashKit CAN
stream. It accepts the candidate `UI_ambientLightingCtrls` signal from Vehicle
CAN bus 1, address `0x679`, with a payload of at least seven bytes. Each
complete frame replaces the previous sample in notification order. The sample
keeps unscaled RGB, uppercase `#RRGGBB`, masked brightness, raw byte 0, and the
raw section mask together. Brightness is applied separately at the pixel, where
values above 100% are capped at 100%. A consumer attached during a session
receives the latest sample immediately.

The most recent valid CAN update or direct RGB write controls the pixel. A
direct write uses 40% brightness and becomes the fallback. If the DashKit
session ends, the pixel restores that fallback or the original warm orange.
Frames for other signals and incomplete frames leave the current sample alone.

DashKit firmware must forward bus 1 address `0x679`. The client uses the
existing read-only stream and sends no CAN filter or vehicle-control commands.
The DashKit BLE format carries the numeric ID without the CAN frame-format bit,
so an extended frame forwarded with the same numeric ID is indistinguishable
from the intended standard frame. [DashKit packet encoder](https://github.com/softwiredtech/dashkit-firmware/blob/main/main/main.c).

The signal layout is pending vehicle validation. Check frame forwarding and
payload lengths while changing the vehicle's color and brightness, then verify
the raw enable/effect and section values separately.

## Host replay

Build and run the replay test with a C++20 compiler from the repository root.

```sh
c++ -std=c++20 -Wall -Wextra -Werror tests/ambient_lighting_test.cpp \
    src/ambient_lighting.cpp \
    src/dashkit/dashkit_connection.cpp \
    src/dashkit/dashkit_packet_parser.cpp -o ambient_lighting_test
./ambient_lighting_test
```

## HUD code reuse

The sources under `src/dashkit` come from HUD revision
`22e6d0b386b3e55f0535682681b17770de8ae53a`. The connection state machine and CAN
parser use local include paths for Arduino sketch builds. The central adapter
shares the NimBLE host initialized by the Arduino peripheral and chains its
host callbacks. Both roles use the HUD's bonded Just Works pairing policy.
[HUD DashKit profile](https://github.com/philoh-dev/tesla-lilygo-head-up-display/blob/22e6d0b386b3e55f0535682681b17770de8ae53a/components/adapters/dashkit_ble/include/tesla_headup/adapters/dashkit_ble/dashkit_profile.hpp),
[HUD NimBLE initialization](https://github.com/philoh-dev/tesla-lilygo-head-up-display/blob/22e6d0b386b3e55f0535682681b17770de8ae53a/components/adapters/esp_nimble/src/esp_nimble_central.cpp).

See [LICENSE](LICENSE) for the retained MIT notice.
