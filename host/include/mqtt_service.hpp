#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

struct mosquitto;
struct mosquitto_message;

namespace doorbell::host {

// Thread-safe C++ wrapper around official libmosquitto (static build, zero DLLs).
class MqttService {
public:
    using StatusCallback  = std::function<void(bool connected)>;
    using MessageCallback = std::function<void(const std::string& topic, const std::string& payload)>;

    MqttService() = default;
    ~MqttService();

    MqttService(const MqttService&) = delete;
    MqttService& operator=(const MqttService&) = delete;

    bool start(const std::string& host,
               uint16_t port,
               const std::string& subscribe_topic,
               StatusCallback on_status,
               MessageCallback on_message);

    // Queues a publish for the Mosquitto worker thread. Returns false if currently disconnected.
    bool publish(const std::string& topic, const std::string& payload);

    bool is_connected() const { return connected_.load(); }
    void stop();

private:
    struct OutgoingMessage {
        std::string topic;
        std::string payload;
    };

    void worker_loop();
    void flush_outgoing();
    void sleep_interruptible_ms(int total_ms);

    static void on_connect_cb(struct mosquitto* mosq, void* userdata, int rc);
    static void on_disconnect_cb(struct mosquitto* mosq, void* userdata, int rc);
    static void on_message_cb(struct mosquitto* mosq, void* userdata, const struct mosquitto_message* msg);

    struct mosquitto* mosq_ = nullptr;
    bool lib_initialized_ = false;
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    std::thread worker_;

    std::string host_;
    uint16_t port_ = 0;
    std::string subscribe_topic_;
    StatusCallback on_status_;
    MessageCallback on_message_;

    std::mutex out_mtx_;
    std::queue<OutgoingMessage> out_queue_;
};

} // namespace doorbell::host
