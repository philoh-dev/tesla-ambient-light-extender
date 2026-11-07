#pragma once

#include <NimBLEDevice.h>

namespace dashkit_ambilight::ble_profile {

inline constexpr char device_name[] = "DashKit Ambilight";
inline constexpr char service_uuid[] = "56d349f0-bc4b-4acd-a431-bb16e2e04681";
inline constexpr char color_characteristic_uuid[] = "4904c165-e1e5-4ec0-afa1-ebd8517e8159";

// Port of the HUD's NimBLE security setup to the Arduino peripheral API.
inline void configure_security() {
    NimBLEDevice::setSecurityAuth(true, false, true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
    constexpr auto keys = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    NimBLEDevice::setSecurityInitKey(keys);
    NimBLEDevice::setSecurityRespKey(keys);
}

}  // namespace dashkit_ambilight::ble_profile
