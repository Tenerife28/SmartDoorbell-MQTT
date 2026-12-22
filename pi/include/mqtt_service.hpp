#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>

struct mosquitto;
struct mosquitto_message;

namespace doorbell::pi {

// Thin C++ wrapper around official libmosquitto (threaded async client).
class MqttService {
public:
    using MessageCallback = std::function<void(const std::string& topic, const std::string& payload)>;

    MqttService() = default;
    ~MqttService();

    MqttService(const MqttService&) = delete;
    MqttService& operator=(const MqttService&) = delete;

    bool start(const std::string& host,
               uint16_t port,
               const std::string& subscribe_topic,
               MessageCallback on_message);

    bool publish(const std::string& topic, const std::string& payload);
    bool is_connected() const { return connected_.load(); }
    void stop();

private:
    static void on_connect_cb(struct mosquitto* mosq, void* userdata, int rc);
    static void on_disconnect_cb(struct mosquitto* mosq, void* userdata, int rc);
    static void on_message_cb(struct mosquitto* mosq, void* userdata, const struct mosquitto_message* msg);

    struct mosquitto* mosq_ = nullptr;
    bool lib_initialized_ = false;
    bool loop_started_ = false;
    std::atomic<bool> connected_{false};
    std::string host_;
    uint16_t port_ = 0;
    std::string subscribe_topic_;
    MessageCallback on_message_;
};

} // namespace doorbell::pi
