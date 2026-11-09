#pragma once

#include "dashkit/dashkit_connection.hpp"

#include <array>
#include <optional>

namespace dashkit_ambilight {

struct AmbientLighting {
    std::uint8_t red{};
    std::uint8_t green{};
    std::uint8_t blue{};
    std::array<char, 8> hex{};
    std::uint8_t brightness_percent{};
    std::uint8_t raw_enable_effect{};
    std::uint8_t raw_section_mask{};

    bool operator==(const AmbientLighting&) const = default;
};

class AmbientLightingOutput {
public:
    virtual ~AmbientLightingOutput() = default;
    virtual void apply(const std::optional<AmbientLighting>& value) = 0;
};

// All session methods run on the task that owns DashKitConnection.
class AmbientLightingSession final : public tesla_headup::dashkit::DashKitConnectionObserver {
public:
    void set_output(AmbientLightingOutput* output);
    [[nodiscard]] const std::optional<AmbientLighting>& latest() const noexcept;

    void on_connection_state_changed(
        tesla_headup::dashkit::ConnectionSnapshot snapshot) override;
    void on_can_payload(
        std::span<const std::uint8_t> payload,
        tesla_headup::dashkit::MonotonicTime received_at) override;

private:
    void publish() const;

    AmbientLightingOutput* output_{nullptr};
    std::optional<AmbientLighting> latest_{};
};

}  // namespace dashkit_ambilight
