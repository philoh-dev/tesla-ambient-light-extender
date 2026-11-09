#include <Arduino.h>
#include <FastLED.h>
#include <NimBLEDevice.h>
#include <esp_timer.h>
#include <freertos/semphr.h>

#include <algorithm>

#include "dashkit_ble_profile.h"
#include "src/ambient_lighting.hpp"
#include "src/dashkit/esp_nimble_central.hpp"

// Set to 1 for a four-channel SK6812 with one warm-white emitter.
#ifndef AMBILIGHT_SK6812_RGBW
#define AMBILIGHT_SK6812_RGBW 0
#endif

namespace {

namespace profile = dashkit_ambilight::ble_profile;
namespace dashkit = tesla_headup::dashkit;

constexpr uint8_t DATA_PIN = D1;
constexpr uint8_t NUM_LEDS = 1;
constexpr uint8_t FALLBACK_BRIGHTNESS = 102;  // 40% of FastLED's 0-255 range.
constexpr uint16_t RGB_BYTES = 3;

CRGB leds[NUM_LEDS];

void showColor(const CRGB& color, uint8_t brightness) {
    leds[0] = color;
    FastLED.setBrightness(brightness);
    FastLED.show();
}

class PixelOutput final : public dashkit_ambilight::AmbientLightingOutput {
public:
    void initialize() {
        mutex_ = xSemaphoreCreateMutexStatic(&mutex_storage_);
        showColor(fallback_, FALLBACK_BRIGHTNESS);
    }

    void setManual(const CRGB& color) {
        xSemaphoreTake(mutex_, portMAX_DELAY);
        fallback_ = color;
        showColor(fallback_, FALLBACK_BRIGHTNESS);
        xSemaphoreGive(mutex_);
    }

    void apply(const std::optional<dashkit_ambilight::AmbientLighting>& value) override {
        // CAN updates run in loop(). Manual writes run in the NimBLE host task.
        xSemaphoreTake(mutex_, portMAX_DELAY);
        if (value) {
            const auto percent = std::min<unsigned>(value->brightness_percent, 100);
            const auto brightness = static_cast<uint8_t>((percent * 255 + 50) / 100);
            showColor(CRGB(value->red, value->green, value->blue), brightness);
        } else {
            showColor(fallback_, FALLBACK_BRIGHTNESS);
        }
        xSemaphoreGive(mutex_);
    }

private:
    CRGB fallback_{255, 140, 0};
    StaticSemaphore_t mutex_storage_{};
    SemaphoreHandle_t mutex_{nullptr};
};

PixelOutput pixel;
tesla_headup::platform::EspNimbleCentral central;
dashkit::DashKitConnection dashkit_connection{central};
dashkit_ambilight::AmbientLightingSession ambient_session;

dashkit::MonotonicTime now() {
    return dashkit::MonotonicTime{esp_timer_get_time() / 1000};
}

class ColorCallbacks final : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        const auto value = characteristic->getValue();
        if (value.size() != RGB_BYTES) {
            return;
        }

        const auto* rgb = value.data();
        pixel.setManual(CRGB(rgb[0], rgb[1], rgb[2]));
    }
};

ColorCallbacks colorCallbacks;

bool startColorServer() {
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
    FastLED.setDither(DISABLE_DITHER);
    pixel.initialize();

    Serial.begin(115200);
    if (!NimBLEDevice::init(profile::device_name)) {
        Serial.println("DashKit Ambilight could not initialize BLE");
        return;
    }
    profile::configure_security();
    if (!startColorServer()) {
        Serial.println("DashKit Ambilight could not start BLE advertising");
    }
    if (central.initialize() != ESP_OK) {
        Serial.println("DashKit Ambilight could not start the DashKit client");
        return;
    }
    ambient_session.set_output(&pixel);
    dashkit_connection.set_observer(&ambient_session);
    dashkit_connection.start(now());
}

void loop() {
    central.process_events();
    dashkit_connection.tick(now());
    delay(10);
}
