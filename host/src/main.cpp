#include "config.hpp"
#include "doorbell_ui.hpp"
#include "mqtt_service.hpp"
#include "protocol.hpp"
#include "sound_player.hpp"

#include <windows.h>
#include <shellapi.h>

#include <cstdint>
#include <cstdlib>
#include <string>

namespace {

std::string narrow_ascii(const wchar_t* ws) {
    std::string out;
    if (!ws) return out;
    for (const wchar_t* p = ws; *p != L'\0'; ++p) {
        out.push_back(static_cast<char>(*p & 0x7F));
    }
    return out;
}

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    using namespace doorbell::host;

    DoorbellUI::enable_dpi_awareness();

    // Prevent duplicate instances; restore existing window if already running.
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, kMutexName);
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindowW(kStatusClass, nullptr)) {
            ShowWindow(existing, SW_SHOWNORMAL);
            SetForegroundWindow(existing);
        }
        CloseHandle(hMutex);
        return 0;
    }

    std::string broker_host = doorbell::DEFAULT_PI_HOST;
    uint16_t broker_port    = doorbell::DEFAULT_MQTT_PORT;

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        if (argc >= 2 && argv[1][0] != L'\0') {
            broker_host = narrow_ascii(argv[1]);
        }
        if (argc >= 3 && argv[2][0] != L'\0') {
            int p = _wtoi(argv[2]);
            if (p > 0 && p <= 65535) broker_port = static_cast<uint16_t>(p);
        }
        LocalFree(argv);
    }

    SoundPlayer sounds;
    sounds.init();

    MqttService mqtt;
    DoorbellUI ui;

    auto on_decision = [&](Decision decision) -> bool {
        if (decision == Decision::Accept) {
            sounds.play(Chime::Accept);
            return mqtt.publish(doorbell::TOPIC_CMD, doorbell::MSG_ACCEPT);
        }
        sounds.play(Chime::Decline);
        return mqtt.publish(doorbell::TOPIC_CMD, doorbell::MSG_DECLINE);
    };

    auto on_ring_sound = [&]() {
        sounds.play(Chime::Ring);
    };

    if (!ui.init(hInstance, broker_host, broker_port, on_decision, on_ring_sound)) {
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    ui.show(nCmdShow);

    mqtt.start(
        broker_host,
        broker_port,
        doorbell::TOPIC_EVENT,
        [&](bool connected) { ui.post_connection_status(connected); },
        [&](const std::string& topic, const std::string& payload) {
            if (topic == doorbell::TOPIC_EVENT && trim(payload) == doorbell::MSG_RING) {
                ui.post_ring_event();
            }
        });

    int exit_code = ui.run_message_loop();

    mqtt.stop();
    sounds.stop();
    ui.cleanup();

    if (hMutex) CloseHandle(hMutex);
    return exit_code;
}
