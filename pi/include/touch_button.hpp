#pragma once

#include <chrono>

namespace doorbell::pi {

enum class ButtonEvent {
    None,
    BuzzerOnly,     // Pressed within MQTT cooldown (play buzzer, skip MQTT)
    BuzzerAndMqtt   // Pressed after MQTT cooldown (play buzzer + publish RING)
};

// Debounced HW-763 capacitive touch sensor driver on GPIO input.
class TouchButton {
public:
    TouchButton() = default;
    ~TouchButton();

    TouchButton(const TouchButton&) = delete;
    TouchButton& operator=(const TouchButton&) = delete;

    bool init(int chip_handle, int gpio_pin);
    ButtonEvent poll();
    void shutdown();

private:
    using Clock = std::chrono::steady_clock;

    int chip_ = -1;
    int gpio_ = -1;
    bool pressed_ = false;
    int stable_count_ = 0;
    Clock::time_point last_buzzer_{};
    Clock::time_point last_mqtt_{};
};

} // namespace doorbell::pi
