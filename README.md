# DashKit Ambilight

Arduino firmware for a Seeed Studio XIAO ESP32S3 with one addressable ambient
LED. The LED displays warm orange (RGB 255, 140, 0) at 40% brightness as soon
as the board starts. Each valid BLE write updates the LED immediately at the
same brightness. The last color stays lit through disconnects, and a reboot
restores warm orange.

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

Open `dashkit_ambilight/dashkit_ambilight.ino` in Arduino IDE, select
**XIAO_ESP32S3**, and install the ESP32 board package and both libraries. The
same setup works with Arduino CLI from the repository root.

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.5 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install FastLED@3.10.9 NimBLE-Arduino@2.5.1

# WS2812B
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 dashkit_ambilight

# SK6812 with a warm-white channel
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 --build-property compiler.cpp.extra_flags=-DAMBILIGHT_SK6812_RGBW=1 dashkit_ambilight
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

## HUD code reuse

The BLE profile follows the HUD's separation of device name and GATT
identifiers. Its NimBLE initialization policy for bonded LE Secure
Connections, no-I/O Just Works pairing, and encryption and identity key
distribution was ported to the Arduino peripheral API. The HUD's central
connection state machine and CAN parser serve its DashKit telemetry path.
[HUD DashKit profile](https://github.com/philoh-dev/tesla-lilygo-head-up-display/blob/22e6d0b386b3e55f0535682681b17770de8ae53a/components/adapters/dashkit_ble/include/tesla_headup/adapters/dashkit_ble/dashkit_profile.hpp),
[HUD NimBLE initialization](https://github.com/philoh-dev/tesla-lilygo-head-up-display/blob/22e6d0b386b3e55f0535682681b17770de8ae53a/components/adapters/esp_nimble/src/esp_nimble_central.cpp).

See [LICENSE](LICENSE) for the retained MIT notice.
