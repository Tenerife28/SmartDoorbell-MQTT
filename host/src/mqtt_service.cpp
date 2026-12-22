#include "mqtt_service.hpp"
#include "config.hpp"

#include <mosquitto.h>

#include <chrono>

namespace doorbell::host {

MqttService::~MqttService() {
    stop();
}

bool MqttService::start(const std::string& host,
                        uint16_t port,
                        const std::string& subscribe_topic,
                        StatusCallback on_status,
                        MessageCallback on_message) {
    stop();

    host_ = host;
    port_ = port;
    subscribe_topic_ = subscribe_topic;
    on_status_ = std::move(on_status);
    on_message_ = std::move(on_message);

    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS) {
        return false;
    }
    lib_initialized_ = true;

    mosq_ = mosquitto_new(MQTT_CLIENT_ID, true, this);
    if (!mosq_) {
        stop();
        return false;
    }

    mosquitto_connect_callback_set(mosq_, &MqttService::on_connect_cb);
    mosquitto_disconnect_callback_set(mosq_, &MqttService::on_disconnect_cb);
    mosquitto_message_callback_set(mosq_, &MqttService::on_message_cb);

    running_.store(true);
    worker_ = std::thread(&MqttService::worker_loop, this);
    return true;
}

bool MqttService::publish(const std::string& topic, const std::string& payload) {
    if (!connected_.load()) return false;
    std::lock_guard<std::mutex> lock(out_mtx_);
    out_queue_.push({topic, payload});
    return true;
}

void MqttService::stop() {
    running_.store(false);
    if (worker_.joinable()) {
        worker_.join();
    }
    connected_.store(false);

    if (mosq_) {
        mosquitto_destroy(mosq_);
        mosq_ = nullptr;
    }
    if (lib_initialized_) {
        mosquitto_lib_cleanup();
        lib_initialized_ = false;
    }
    {
        std::lock_guard<std::mutex> lock(out_mtx_);
        std::queue<OutgoingMessage> empty;
        out_queue_.swap(empty);
    }
}

void MqttService::sleep_interruptible_ms(int total_ms) {
    int slept = 0;
    while (running_.load() && slept < total_ms) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        slept += 50;
    }
}

void MqttService::flush_outgoing() {
    std::queue<OutgoingMessage> batch;
    {
        std::lock_guard<std::mutex> lock(out_mtx_);
        batch.swap(out_queue_);
    }
    while (!batch.empty()) {
        const auto& m = batch.front();
        mosquitto_publish(mosq_, nullptr, m.topic.c_str(),
                          static_cast<int>(m.payload.size()), m.payload.data(),
                          0, false);
        batch.pop();
    }
}

void MqttService::worker_loop() {
    bool socket_open = false;

    while (running_.load()) {
        if (!socket_open) {
            int rc = mosquitto_connect(mosq_, host_.c_str(), static_cast<int>(port_), MQTT_KEEPALIVE_SEC);
            if (rc != MOSQ_ERR_SUCCESS) {
                sleep_interruptible_ms(MQTT_RECONNECT_MS);
                continue;
            }
            socket_open = true;
        }

        if (connected_.load()) {
            flush_outgoing();
        }

        int rc = mosquitto_loop(mosq_, 25, 1);
        if (rc != MOSQ_ERR_SUCCESS) {
            socket_open = false;
            if (connected_.exchange(false) && on_status_) {
                on_status_(false);
            }
            sleep_interruptible_ms(MQTT_RECONNECT_MS);
        }
    }

    if (socket_open) {
        flush_outgoing();
        mosquitto_disconnect(mosq_);
        mosquitto_loop(mosq_, 10, 1);
    }
}

void MqttService::on_connect_cb(struct mosquitto* mosq, void* userdata, int rc) {
    auto* self = static_cast<MqttService*>(userdata);
    if (!self) return;

    if (rc == 0) {
        self->connected_.store(true);
        if (!self->subscribe_topic_.empty()) {
            mosquitto_subscribe(mosq, nullptr, self->subscribe_topic_.c_str(), 0);
        }
        if (self->on_status_) {
            self->on_status_(true);
        }
    }
}

void MqttService::on_disconnect_cb(struct mosquitto*, void* userdata, int) {
    auto* self = static_cast<MqttService*>(userdata);
    if (!self) return;

    if (self->connected_.exchange(false) && self->on_status_) {
        self->on_status_(false);
    }
}

void MqttService::on_message_cb(struct mosquitto*, void* userdata, const struct mosquitto_message* msg) {
    auto* self = static_cast<MqttService*>(userdata);
    if (!self || !msg || !msg->topic || !self->on_message_) return;

    std::string topic(msg->topic);
    std::string payload;
    if (msg->payload && msg->payloadlen > 0) {
        payload.assign(static_cast<const char*>(msg->payload), static_cast<size_t>(msg->payloadlen));
    }
    self->on_message_(topic, payload);
}

} // namespace doorbell::host
