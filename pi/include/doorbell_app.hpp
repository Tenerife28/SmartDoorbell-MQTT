#pragma once

#include "buzzer.hpp"
#include "mqtt_service.hpp"
#include "touch_button.hpp"

#include <atomic>
#include <cstdint>
#include <string>

namespace doorbell::pi {

class DoorbellApp {
public:
    DoorbellApp() = default;
    ~DoorbellApp();

    DoorbellApp(const DoorbellApp&) = delete;
    DoorbellApp& operator=(const DoorbellApp&) = delete;

    bool init(const std::string& broker_host, uint16_t broker_port);
    void run();
    void request_stop();
    void shutdown();

private:
    void handle_mqtt_message(const std::string& topic, const std::string& raw_payload);

    int chip_ = -1;
    std::atomic<bool> running_{false};
    TouchButton button_;
    PassiveBuzzer buzzer_;
    MqttService mqtt_;
};

} // namespace doorbell::pi
