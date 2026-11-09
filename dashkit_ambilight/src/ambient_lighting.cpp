#include "ambient_lighting.hpp"

#include "dashkit/dashkit_packet_parser.hpp"

namespace dashkit_ambilight {
namespace {

namespace protocol = tesla_headup::dashkit::protocol;

void decode_frame(void* context, const protocol::CanFrameView& frame) noexcept {
    // Candidate UI_ambientLightingCtrls layout pending vehicle validation.
    if (frame.bus != 1 || frame.address != 0x679 || frame.data.size() < 7) {
        return;
    }

    constexpr char hex_digits[] = "0123456789ABCDEF";
    const auto data = frame.data;
    const auto red = data[1];
    const auto green = data[2];
    const auto blue = data[3];
    const auto sections = (static_cast<unsigned>(data[5]) >> 3) |
                          (static_cast<unsigned>(data[6]) << 5);
    auto& latest = *static_cast<std::optional<AmbientLighting>*>(context);
    latest = AmbientLighting{
        .red = red,
        .green = green,
        .blue = blue,
        .hex = {'#', hex_digits[red >> 4], hex_digits[red & 0x0F],
                hex_digits[green >> 4], hex_digits[green & 0x0F],
                hex_digits[blue >> 4], hex_digits[blue & 0x0F], '\0'},
        .brightness_percent = static_cast<std::uint8_t>(data[4] & 0x7F),
        .raw_enable_effect = data[0],
        .raw_section_mask = static_cast<std::uint8_t>(sections & 0x3F),
    };
}

}  // namespace

void AmbientLightingSession::set_output(AmbientLightingOutput* output) {
    output_ = output;
    publish();
}

const std::optional<AmbientLighting>& AmbientLightingSession::latest() const noexcept {
    return latest_;
}

void AmbientLightingSession::on_connection_state_changed(
    tesla_headup::dashkit::ConnectionSnapshot snapshot) {
    if (snapshot.state != tesla_headup::dashkit::ConnectionState::Ready && latest_) {
        latest_.reset();
        publish();
    }
}

void AmbientLightingSession::on_can_payload(
    std::span<const std::uint8_t> payload,
    tesla_headup::dashkit::MonotonicTime) {
    std::optional<AmbientLighting> update;
    const auto result = protocol::parse_can_packet(payload, decode_frame, &update);
    if (result.ok() && update) {
        latest_ = update;
        publish();
    }
}

void AmbientLightingSession::publish() const {
    if (output_ != nullptr) {
        output_->apply(latest_);
    }
}

}  // namespace dashkit_ambilight
