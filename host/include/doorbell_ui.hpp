#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

class Fl_Box;
class Fl_Button;
class Fl_Double_Window;

namespace doorbell::host {

enum class Decision {
    Accept,
    Decline
};

// Lightweight FLTK desktop interface: status window + topmost Ring alert popup.
class DoorbellUI {
public:
    using DecisionCallback  = std::function<bool(Decision)>;
    using RingSoundCallback = std::function<void()>;

    DoorbellUI(const std::string& broker_host,
               uint16_t broker_port,
               DecisionCallback on_decision,
               RingSoundCallback on_ring_sound);
    ~DoorbellUI();

    DoorbellUI(const DoorbellUI&) = delete;
    DoorbellUI& operator=(const DoorbellUI&) = delete;

    void show();
    int run();

    // Thread-safe notifications callable from the MQTT worker thread.
    void notify_connection(bool connected);
    void notify_ring();

private:
    void apply_connection(bool connected);
    void show_ring_popup();
    void handle_decision(Decision decision);

    std::string broker_text_;
    std::string event_text_ = "Ultimul eveniment: În așteptare...";
    std::string ring_sub_text_;
    std::atomic<bool> connected_{false};

    DecisionCallback on_decision_;
    RingSoundCallback on_ring_sound_;

    std::unique_ptr<Fl_Double_Window> status_win_;
    Fl_Box* broker_box_ = nullptr;
    Fl_Box* status_box_ = nullptr;
    Fl_Box* event_box_  = nullptr;

    std::unique_ptr<Fl_Double_Window> popup_win_;
    Fl_Box* popup_sub_ = nullptr;
};

} // namespace doorbell::host
