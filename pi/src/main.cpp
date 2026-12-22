#include "doorbell_app.hpp"
#include "protocol.hpp"

#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

doorbell::pi::DoorbellApp* g_app = nullptr;

void handle_signal(int) {
    if (g_app) {
        g_app->request_stop();
    }
}

} // namespace

int main(int argc, char* argv[]) {
    std::string broker_host = doorbell::LOCAL_BROKER_HOST;
    uint16_t broker_port    = doorbell::DEFAULT_MQTT_PORT;

    if (argc >= 2) broker_host = argv[1];
    if (argc >= 3) broker_port = static_cast<uint16_t>(std::atoi(argv[2]));

    doorbell::pi::DoorbellApp app;
    g_app = &app;

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);
    std::signal(SIGPIPE, SIG_IGN);

    if (!app.init(broker_host, broker_port)) {
        return 1;
    }

    app.run();

    std::cout << "\n[PI] Oprire curata..." << std::endl;
    app.shutdown();
    g_app = nullptr;
    return 0;
}
