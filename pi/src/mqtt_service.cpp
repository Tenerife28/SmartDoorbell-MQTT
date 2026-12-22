#include "mqtt_service.hpp"
#include "config.hpp"

#include <mosquitto.h>

#include <iostream>

namespace doorbell::pi {

MqttService::~MqttService() {
    stop();
}

bool MqttService::start(const std::string& host,
                        uint16_t port,
                        const std::string& subscribe_topic,
                        MessageCallback on_message) {
    stop();

    host_ = host;
    port_ = port;
    subscribe_topic_ = subscribe_topic;
    on_message_ = std::move(on_message);

    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS) {
        std::cerr << "[MQTT] Eroare mosquitto_lib_init\n";
        return false;
    }
    lib_initialized_ = true;

    mosq_ = mosquitto_new(MQTT_CLIENT_ID, true, this);
    if (!mosq_) {
        std::cerr << "[MQTT] Eroare mosquitto_new\n";
        stop();
        return false;
    }

    mosquitto_reconnect_delay_set(mosq_, 1, 5, false);
    mosquitto_connect_callback_set(mosq_, &MqttService::on_connect_cb);
    mosquitto_disconnect_callback_set(mosq_, &MqttService::on_disconnect_cb);
    mosquitto_message_callback_set(mosq_, &MqttService::on_message_cb);

    int rc = mosquitto_connect_async(mosq_, host_.c_str(), static_cast<int>(port_), MQTT_KEEPALIVE_SEC);
    if (rc != MOSQ_ERR_SUCCESS) {
        std::cerr << "[MQTT] Eroare mosquitto_connect_async: " << mosquitto_strerror(rc) << "\n";
        stop();
        return false;
    }

    rc = mosquitto_loop_start(mosq_);
    if (rc != MOSQ_ERR_SUCCESS) {
        std::cerr << "[MQTT] Eroare mosquitto_loop_start: " << mosquitto_strerror(rc) << "\n";
        stop();
        return false;
    }
    loop_started_ = true;
    return true;
}

bool MqttService::publish(const std::string& topic, const std::string& payload) {
    if (!mosq_ || !connected_.load()) return false;
    int rc = mosquitto_publish(mosq_, nullptr, topic.c_str(),
                               static_cast<int>(payload.size()), payload.data(),
                               0, false);
    return rc == MOSQ_ERR_SUCCESS;
}

void MqttService::stop() {
    connected_.store(false);
    if (mosq_) {
        mosquitto_disconnect(mosq_);
        if (loop_started_) {
            mosquitto_loop_stop(mosq_, true);
            loop_started_ = false;
        }
        mosquitto_destroy(mosq_);
        mosq_ = nullptr;
    }
    if (lib_initialized_) {
        mosquitto_lib_cleanup();
        lib_initialized_ = false;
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
        std::cout << "[MQTT] Conectat la " << self->host_ << ":" << self->port_
                  << " (abonat la " << self->subscribe_topic_ << ")" << std::endl;
    } else {
        std::cerr << "[MQTT] Conectare refuzata (rc=" << rc << ")" << std::endl;
    }
}

void MqttService::on_disconnect_cb(struct mosquitto*, void* userdata, int rc) {
    auto* self = static_cast<MqttService*>(userdata);
    if (!self) return;

    bool was_connected = self->connected_.exchange(false);
    if (rc != 0 && was_connected) {
        std::cerr << "[MQTT] Conexiune pierduta (rc=" << rc << "), se reconecteaza..." << std::endl;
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

} // namespace doorbell::pi
