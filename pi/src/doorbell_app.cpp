#include "doorbell_app.hpp"
#include "config.hpp"
#include "protocol.hpp"

#include <lgpio.h>

#include <chrono>
#include <iostream>
#include <thread>

namespace doorbell::pi {

namespace {

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

} // namespace

DoorbellApp::~DoorbellApp() {
    shutdown();
}

bool DoorbellApp::init(const std::string& broker_host, uint16_t broker_port) {
    chip_ = lgGpiochipOpen(0);
    if (chip_ < 0) {
        std::cerr << "[EROARE] Nu pot deschide /dev/gpiochip0 (cod " << chip_ << ")\n";
        return false;
    }

    if (!button_.init(chip_, GPIO_BUTTON)) {
        std::cerr << "[EROARE] Nu pot revendica GPIO " << GPIO_BUTTON << " (buton)\n";
        shutdown();
        return false;
    }

    if (!buzzer_.init(chip_, GPIO_BUZZER)) {
        std::cerr << "[EROARE] Nu pot revendica GPIO " << GPIO_BUZZER << " (buzzer)\n";
        shutdown();
        return false;
    }

    bool mqtt_ok = mqtt_.start(
        broker_host,
        broker_port,
        doorbell::TOPIC_CMD,
        [this](const std::string& topic, const std::string& payload) {
            handle_mqtt_message(topic, payload);
        });
    if (!mqtt_ok) {
        shutdown();
        return false;
    }

    std::cout << "[PI] Sonerie pornita (Buton GPIO " << GPIO_BUTTON
              << ", Buzzer GPIO " << GPIO_BUZZER << ", Broker "
              << broker_host << ":" << broker_port << ")" << std::endl;
    return true;
}

void DoorbellApp::handle_mqtt_message(const std::string& topic, const std::string& raw_payload) {
    if (topic != doorbell::TOPIC_CMD) return;
    std::string cmd = trim(raw_payload);
    if (cmd == doorbell::MSG_ACCEPT) {
        std::cout << "[CMD] Primit ACCEPT -> sunet ACCEPT" << std::endl;
        buzzer_.play(Sound::Accept);
    } else if (cmd == doorbell::MSG_DECLINE) {
        std::cout << "[CMD] Primit DECLINE -> sunet DECLINED" << std::endl;
        buzzer_.play(Sound::Decline);
    } else {
        std::cout << "[CMD] Necunoscut: '" << cmd << "'" << std::endl;
    }
}

void DoorbellApp::run() {
    running_.store(true);
    while (running_.load()) {
        ButtonEvent ev = button_.poll();
        if (ev == ButtonEvent::BuzzerAndMqtt) {
            buzzer_.play(Sound::Ring);
            if (mqtt_.publish(doorbell::TOPIC_EVENT, doorbell::MSG_RING)) {
                std::cout << "[EVENT] Buton apasat -> BZZ BZZ + trimis RING" << std::endl;
            } else {
                std::cout << "[EVENT] Buton apasat -> BZZ BZZ (MQTT deconectat!)" << std::endl;
            }
        } else if (ev == ButtonEvent::BuzzerOnly) {
            buzzer_.play(Sound::Ring);
            std::cout << "[EVENT] Buton apasat -> BZZ BZZ (cooldown MQTT activ)" << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(POLL_INTERVAL_MS));
    }
}

void DoorbellApp::request_stop() {
    running_.store(false);
}

void DoorbellApp::shutdown() {
    running_.store(false);
    mqtt_.stop();
    buzzer_.shutdown();
    button_.shutdown();
    if (chip_ >= 0) {
        lgGpiochipClose(chip_);
        chip_ = -1;
    }
}

} // namespace doorbell::pi
