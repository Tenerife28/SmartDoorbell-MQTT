#pragma once

namespace doorbell::host {

constexpr const char* MQTT_CLIENT_ID = "sonerie-host";
constexpr int MQTT_KEEPALIVE_SEC     = 20;
constexpr int MQTT_RECONNECT_MS      = 2000;

} // namespace doorbell::host
