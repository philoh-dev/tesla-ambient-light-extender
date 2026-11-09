#include "../dashkit_ambilight/src/ambient_lighting.hpp"
#include "../dashkit_ambilight/src/dashkit/dashkit_profile.hpp"

#include <cassert>
#include <chrono>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

using namespace std::chrono_literals;
using dashkit_ambilight::AmbientLighting;
using dashkit_ambilight::AmbientLightingOutput;
using dashkit_ambilight::AmbientLightingSession;
namespace dashkit = tesla_headup::dashkit;

class ReplayCentral final : public dashkit::BleCentral {
public:
    void set_observer(dashkit::BleCentralObserver* value) override { observer = value; }
    bool scan_for_name(std::string_view) override { return true; }
    void stop_scan() override {}
    bool connect(dashkit::BleDeviceId) override { return true; }
    bool secure_connection() override { return true; }
    bool discover_service(std::string_view) override { return true; }
    bool subscribe(std::string_view, std::string_view) override { return true; }
    bool read_firmware_version() override { return false; }
    bool send_keepalive() override { return true; }
    bool remove_peer_bond() override { return false; }
    void disconnect() override {}

    void establish(dashkit::MonotonicTime start) const {
        observer->on_device_found({{}, dashkit::profile::device_name}, start + 1ms);
        observer->on_connected(start + 2ms);
        observer->on_secured(start + 3ms);
        observer->on_service_discovered(true, start + 4ms);
        observer->on_subscription_changed(true, start + 5ms);
    }

    void notify(std::span<const std::uint8_t> packet, dashkit::MonotonicTime now) const {
        observer->on_notification(dashkit::profile::can_characteristic_uuid, packet, now);
    }

    dashkit::BleCentralObserver* observer{};
};

class RecordingOutput final : public AmbientLightingOutput {
public:
    void apply(const std::optional<AmbientLighting>& value) override {
        updates.push_back(value);
    }

    std::vector<std::optional<AmbientLighting>> updates;
};

void append_frame(std::vector<std::uint8_t>& packet, std::uint8_t bus,
                  std::uint32_t address, std::span<const std::uint8_t> data) {
    ++packet.front();
    packet.insert(packet.end(), {0, 0, 0, 0, bus});
    for (unsigned shift = 0; shift < 32; shift += 8) {
        packet.push_back(static_cast<std::uint8_t>(address >> shift));
    }
    packet.push_back(static_cast<std::uint8_t>(data.size()));
    packet.insert(packet.end(), data.begin(), data.end());
}

}  // namespace

int main() {
    ReplayCentral central;
    AmbientLightingSession session;
    RecordingOutput output;
    dashkit::DashKitConnection connection{central};
    connection.set_observer(&session);
    session.set_output(&output);
    assert(output.updates.size() == 1 && !output.updates.back());
    connection.start(0ms);
    central.establish(0ms);
    assert(connection.snapshot().state == dashkit::ConnectionState::Ready);

    constexpr std::array<std::uint8_t, 8> sample{0xA5, 0x12, 0x34, 0x56, 0xE4, 0xAD, 0xFF, 0x5A};
    constexpr std::array<std::uint8_t, 7> leading_zeros{0, 0, 1, 0x0A, 0xB2, 8, 0};
    constexpr std::array<std::uint8_t, 7> black{0x11, 0, 0, 0, 0, 0xF8, 0};
    constexpr std::array<std::uint8_t, 7> white{0x22, 0xFF, 0xFF, 0xFF, 0xFF, 0, 1};

    std::vector<std::uint8_t> packet{0};
    append_frame(packet, 1, 0x679, black);
    append_frame(packet, 1, 0x679, sample);
    central.notify(packet, 10ms);
    assert(output.updates.size() == 2);
    assert(output.updates.back() == session.latest());
    const auto decoded = session.latest().value();
    assert(std::string_view(decoded.hex.data()) == "#123456");
    assert(decoded.red == 18 && decoded.green == 52 && decoded.blue == 86);
    assert(decoded.brightness_percent == 100);
    assert(decoded.raw_enable_effect == 165 && decoded.raw_section_mask == 53);

    RecordingOutput late;
    session.set_output(&late);
    assert(late.updates.size() == 1 && late.updates.back() == decoded);

    packet = {0};
    append_frame(packet, 0, 0x679, white);
    append_frame(packet, 1, 0x678, white);
    append_frame(packet, 1, 0x80000679, white);
    append_frame(packet, 1, 0x679, std::span{white}.first<6>());
    central.notify(packet, 20ms);
    assert(late.updates.size() == 1 && session.latest() == decoded);

    packet = {0};
    append_frame(packet, 1, 0x679, white);
    append_frame(packet, 1, 0x679, black);
    packet.pop_back();
    central.notify(packet, 30ms);
    assert(late.updates.size() == 1 && session.latest() == decoded);

    packet = {0};
    append_frame(packet, 1, 0x679, leading_zeros);
    central.notify(packet, 40ms);
    const auto seven_bytes = late.updates.back().value();
    assert(std::string_view(seven_bytes.hex.data()) == "#00010A");
    assert(seven_bytes.red == 0 && seven_bytes.green == 1 && seven_bytes.blue == 10);
    assert(seven_bytes.brightness_percent == 50 && seven_bytes.raw_section_mask == 1);

    packet = {0};
    append_frame(packet, 1, 0x679, black);
    central.notify(packet, 50ms);
    const auto black_value = late.updates.back().value();
    assert(std::string_view(black_value.hex.data()) == "#000000");
    assert(black_value.brightness_percent == 0 && black_value.raw_section_mask == 31);

    packet = {0};
    append_frame(packet, 1, 0x679, white);
    central.notify(packet, 60ms);
    const auto white_value = late.updates.back().value();
    assert(std::string_view(white_value.hex.data()) == "#FFFFFF");
    assert(white_value.brightness_percent == 127);
    assert(white_value.raw_enable_effect == 34 && white_value.raw_section_mask == 32);

    central.observer->on_disconnected(70ms);
    assert(!session.latest() && !late.updates.back());
    central.notify(packet, 71ms);
    assert(!session.latest() && !late.updates.back());
    connection.tick(2070ms);
    central.establish(2070ms);
    assert(connection.snapshot().state == dashkit::ConnectionState::Ready && !session.latest());
    central.notify(packet, 2080ms);
    assert(session.latest() == white_value && late.updates.back() == white_value);
    std::cout << "Ambient lighting BLE replay passed\n";
}
