#pragma once

#include <cstdint>
#include <string>

namespace doorbell {

constexpr const char* DEFAULT_PI_HOST   = "192.168.1.137";
constexpr const char* LOCAL_BROKER_HOST = "127.0.0.1";
constexpr uint16_t    DEFAULT_MQTT_PORT = 1883;

constexpr const char* TOPIC_EVENT       = "sonerie/event"; // Sonerie -> Hub
constexpr const char* TOPIC_CMD         = "sonerie/cmd";   // Hub -> Sonerie

constexpr const char* MSG_RING          = "RING";
constexpr const char* MSG_ACCEPT        = "ACCEPT";
constexpr const char* MSG_DECLINE       = "DECLINE";

inline std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

} // namespace doorbell
