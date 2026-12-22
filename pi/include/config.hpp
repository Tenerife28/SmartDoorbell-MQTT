#pragma once

#include <cstdint>

namespace doorbell::pi {

constexpr int GPIO_BUTTON            = 23; // HW-763 capacitive touch (active-HIGH)
constexpr int GPIO_BUZZER            = 24; // Passive buzzer (Low Level Trigger)

constexpr int POLL_INTERVAL_MS       = 10;
constexpr int DEBOUNCE_TICKS         = 3;    // 3 * 10 ms = 30 ms stability
constexpr int BUZZER_COOLDOWN_MS     = 333;  // Max ~3 presses/sec on buzzer
constexpr int MQTT_RING_COOLDOWN_MS  = 2000; // 2 s cooldown for Host MQTT RING

constexpr int MQTT_KEEPALIVE_SEC     = 20;
constexpr const char* MQTT_CLIENT_ID = "sonerie-pi";

} // namespace doorbell::pi
