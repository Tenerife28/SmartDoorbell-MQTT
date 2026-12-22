#include "doorbell_ui.hpp"
#include "mqtt_service.hpp"
#include "protocol.hpp"
#include "sound_player.hpp"

#include <FL/Fl.H>

#include <cstdint>
#include <cstdlib>
#include <string>

int main(int argc, char* argv[]) {
    using namespace doorbell::host;

    std::string broker_host = doorbell::DEFAULT_PI_HOST;
    uint16_t broker_port    = doorbell::DEFAULT_MQTT_PORT;
    if (argc >= 2) broker_host = argv[1];
    if (argc >= 3) broker_port = static_cast<uint16_t>(std::atoi(argv[2]));

    Fl::lock();

    SoundPlayer sounds;
    sounds.init();

    MqttService mqtt;
    DoorbellUI ui(
        broker_host,
        broker_port,
        [&](Decision d) {
            bool accept = (d == Decision::Accept);
            sounds.play(accept ? Chime::Accept : Chime::Decline);
            return mqtt.publish(doorbell::TOPIC_CMD, accept ? doorbell::MSG_ACCEPT : doorbell::MSG_DECLINE);
        },
        [&]() { sounds.play(Chime::Ring); });

    ui.show();

    mqtt.start(
        broker_host,
        broker_port,
        doorbell::TOPIC_EVENT,
        [&](bool connected) { ui.notify_connection(connected); },
        [&](const std::string& topic, const std::string& payload) {
            if (topic == doorbell::TOPIC_EVENT && doorbell::trim(payload) == doorbell::MSG_RING) {
                ui.notify_ring();
            }
        });

    int rc = ui.run();
    mqtt.stop();
    sounds.stop();
    return rc;
}
