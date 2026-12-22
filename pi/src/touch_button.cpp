#include "touch_button.hpp"
#include "config.hpp"

#include <lgpio.h>

namespace doorbell::pi {

TouchButton::~TouchButton() {
    shutdown();
}

bool TouchButton::init(int chip_handle, int gpio_pin) {
    chip_ = chip_handle;
    gpio_ = gpio_pin;

    if (lgGpioClaimInput(chip_, LG_SET_PULL_DOWN, gpio_) < 0) {
        chip_ = -1;
        return false;
    }

    auto now = Clock::now();
    last_buzzer_ = now - std::chrono::milliseconds(BUZZER_COOLDOWN_MS);
    last_mqtt_   = now - std::chrono::milliseconds(MQTT_RING_COOLDOWN_MS);
    pressed_ = false;
    stable_count_ = 0;
    return true;
}

ButtonEvent TouchButton::poll() {
    if (chip_ < 0) return ButtonEvent::None;

    bool high = (lgGpioRead(chip_, gpio_) == 1);
    if (high == pressed_) {
        stable_count_ = 0;
        return ButtonEvent::None;
    }

    if (++stable_count_ < DEBOUNCE_TICKS) {
        return ButtonEvent::None;
    }

    pressed_ = high;
    stable_count_ = 0;
    if (!pressed_) {
        return ButtonEvent::None;
    }

    auto now = Clock::now();
    auto since_buzzer = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_buzzer_).count();
    if (since_buzzer < BUZZER_COOLDOWN_MS) {
        return ButtonEvent::None;
    }
    last_buzzer_ = now;

    auto since_mqtt = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_mqtt_).count();
    if (since_mqtt >= MQTT_RING_COOLDOWN_MS) {
        last_mqtt_ = now;
        return ButtonEvent::BuzzerAndMqtt;
    }
    return ButtonEvent::BuzzerOnly;
}

void TouchButton::shutdown() {
    if (chip_ < 0) return;
    lgGpioFree(chip_, gpio_);
    chip_ = -1;
}

} // namespace doorbell::pi
