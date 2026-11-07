#include <Arduino.h>
#include <FastLED.h>
#include <NimBLEDevice.h>

#include "dashkit_ble_profile.h"

// Set to 1 for a four-channel SK6812 with one warm-white emitter.
#ifndef AMBILIGHT_SK6812_RGBW
#define AMBILIGHT_SK6812_RGBW 0
#endif

namespace {

namespace profile = dashkit_ambilight::ble_profile;

constexpr uint8_t DATA_PIN = D1;
constexpr uint8_t NUM_LEDS = 1;
constexpr uint8_t BRIGHTNESS = 102;  // 40% of FastLED's 0-255 range.
constexpr uint16_t RGB_BYTES = 3;

CRGB leds[NUM_LEDS];

void showColor(const CRGB& color) {
    leds[0] = color;
    FastLED.show();
}

class ColorCallbacks final : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        const auto value = characteristic->getValue();
        if (value.size() != RGB_BYTES) {
            return;
        }

        // NimBLE serializes these callbacks. After setup, only this task
        // updates the pixel, so the color can be shown before returning.
        const auto* rgb = value.data();
        showColor(CRGB(rgb[0], rgb[1], rgb[2]));
    }
};

ColorCallbacks colorCallbacks;

bool startBle() {
    if (!NimBLEDevice::init(profile::device_name)) {
        return false;
    }
    profile::configure_security();

    auto* server = NimBLEDevice::createServer();
    auto* service = server->createService(profile::service_uuid);
    auto* color = service->createCharacteristic(
        profile::color_characteristic_uuid,
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC,
        RGB_BYTES);
    color->setCallbacks(&colorCallbacks);
    server->advertiseOnDisconnect(true);
    if (!server->start()) {
        return false;
    }

    // The 128-bit UUID and full name exceed the legacy advertisement limit
    // together. Put the UUID in the advertisement and the name in scan response.
    auto* advertising = NimBLEDevice::getAdvertising();
    advertising->enableScanResponse(true);
    return advertising->addServiceUUID(profile::service_uuid) &&
           advertising->setName(profile::device_name) &&
           advertising->start();
}

}  // namespace

void setup() {
#if AMBILIGHT_SK6812_RGBW
    FastLED.addLeds<SK6812, DATA_PIN, GRB>(leds, NUM_LEDS)
        .setRgbw(fl::RgbwWhiteIsOff());
#else
    FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS);
#endif
    FastLED.setBrightness(BRIGHTNESS);
    FastLED.setDither(DISABLE_DITHER);
    showColor(CRGB(255, 140, 0));

    Serial.begin(115200);
    if (!startBle()) {
        Serial.println("DashKit Ambilight could not start BLE advertising");
    }
}

void loop() {
    // The LED latches its color and NimBLE handles writes in its host task.
    delay(100);
}
