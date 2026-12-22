#include "doorbell_ui.hpp"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Window.H>
#include <FL/x.H>

#include <windows.h>

#include <cstdio>
#include <ctime>

namespace doorbell::host {

namespace {

std::string current_time() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_s(&tm_local, &now);
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm_local.tm_hour, tm_local.tm_min, tm_local.tm_sec);
    return buf;
}

void bring_topmost(Fl_Window* win) {
    HWND hwnd = fl_xid(win);
    if (!hwnd) return;
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);
    FLASHWINFO fwi{ sizeof(fwi), hwnd, FLASHW_ALL | FLASHW_TIMERNOFG, 4, 0 };
    FlashWindowEx(&fwi);
}

} // namespace

DoorbellUI::DoorbellUI(const std::string& broker_host,
                       uint16_t broker_port,
                       DecisionCallback on_decision,
                       RingSoundCallback on_ring_sound)
    : broker_text_("Broker MQTT:  " + broker_host + ":" + std::to_string(broker_port)),
      on_decision_(std::move(on_decision)),
      on_ring_sound_(std::move(on_ring_sound)) {
    Fl::scheme("gleam");
    Fl::background(248, 249, 251);

    // --- Status window ---
    status_win_ = std::make_unique<Fl_Window>(390, 125, "Sonerie MQTT — Host");
    status_win_->callback([](Fl_Widget*, void* u) {
        auto* self = static_cast<DoorbellUI*>(u);
        if (self->popup_win_) self->popup_win_->hide();
        self->status_win_->hide();
    }, this);

    broker_box_ = new Fl_Box(20, 16, 350, 26, broker_text_.c_str());
    broker_box_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    broker_box_->labelsize(14);

    status_box_ = new Fl_Box(20, 48, 350, 26, "Status:  ○ Reconectare la broker...");
    status_box_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    status_box_->labelsize(14);
    status_box_->labelcolor(fl_rgb_color(197, 81, 0));

    event_box_ = new Fl_Box(20, 82, 350, 26, event_text_.c_str());
    event_box_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    event_box_->labelsize(13);
    event_box_->labelcolor(fl_rgb_color(80, 90, 105));
    status_win_->end();

    // --- Ring alert popup (hidden initially) ---
    popup_win_ = std::make_unique<Fl_Window>(380, 175, "Sonerie — Apel la ușă");
    popup_win_->callback([](Fl_Widget* w, void*) { w->hide(); });

    auto* bar = new Fl_Box(0, 0, 380, 5);
    bar->box(FL_FLAT_BOX);
    bar->color(fl_rgb_color(37, 99, 235));

    auto* title = new Fl_Box(20, 20, 340, 36, "Cineva sună la ușă!");
    title->labelfont(FL_HELVETICA_BOLD);
    title->labelsize(20);
    title->labelcolor(fl_rgb_color(24, 28, 36));

    popup_sub_ = new Fl_Box(20, 58, 340, 24, "");
    popup_sub_->labelsize(12);
    popup_sub_->labelcolor(fl_rgb_color(95, 105, 120));

    auto* btn_accept = new Fl_Return_Button(24, 104, 156, 46, "ACCEPT");
    btn_accept->color(fl_rgb_color(30, 142, 62));
    btn_accept->labelcolor(FL_WHITE);
    btn_accept->labelfont(FL_HELVETICA_BOLD);
    btn_accept->labelsize(14);
    btn_accept->shortcut('a');
    btn_accept->callback([](Fl_Widget*, void* u) {
        static_cast<DoorbellUI*>(u)->handle_decision(Decision::Accept);
    }, this);

    auto* btn_decline = new Fl_Button(200, 104, 156, 46, "DECLINE");
    btn_decline->color(fl_rgb_color(217, 48, 37));
    btn_decline->labelcolor(FL_WHITE);
    btn_decline->labelfont(FL_HELVETICA_BOLD);
    btn_decline->labelsize(14);
    btn_decline->shortcut('d');
    btn_decline->callback([](Fl_Widget*, void* u) {
        static_cast<DoorbellUI*>(u)->handle_decision(Decision::Decline);
    }, this);

    popup_win_->end();
}

DoorbellUI::~DoorbellUI() = default;

void DoorbellUI::show() {
    status_win_->show();
}

int DoorbellUI::run() {
    return Fl::run();
}

void DoorbellUI::notify_connection(bool connected) {
    connected_.store(connected);
    Fl::awake([](void* u) {
        auto* self = static_cast<DoorbellUI*>(u);
        self->apply_connection(self->connected_.load());
    }, this);
}

void DoorbellUI::notify_ring() {
    Fl::awake([](void* data) {
        static_cast<DoorbellUI*>(data)->show_ring_popup();
    }, this);
}

void DoorbellUI::apply_connection(bool connected) {
    if (connected) {
        status_box_->label("Status:  ● Conectat (ascultă sonerie/event)");
        status_box_->labelcolor(fl_rgb_color(24, 128, 56));
    } else {
        status_box_->label("Status:  ○ Reconectare la broker...");
        status_box_->labelcolor(fl_rgb_color(197, 81, 0));
    }
    status_win_->redraw();
}

void DoorbellUI::show_ring_popup() {
    std::string t = current_time();
    event_text_ = "Ultimul eveniment: " + t + " — RING (apel activ)";
    event_box_->label(event_text_.c_str());
    status_win_->redraw();

    if (on_ring_sound_) {
        on_ring_sound_();
    }

    ring_sub_text_ = "Apel primit la " + t + "  •  Enter/A = Accept, D = Decline";
    popup_sub_->label(ring_sub_text_.c_str());

    int sx = 0, sy = 0, sw = 0, sh = 0;
    Fl::screen_work_area(sx, sy, sw, sh);
    popup_win_->position(sx + (sw - popup_win_->w()) / 2, sy + (sh - popup_win_->h()) / 2);
    popup_win_->show();
    popup_win_->redraw();
    bring_topmost(popup_win_.get());
}

void DoorbellUI::handle_decision(Decision decision) {
    bool ok = on_decision_ && on_decision_(decision);
    const char* label = (decision == Decision::Accept) ? "ACCEPT" : "DECLINE";
    event_text_ = ok
        ? ("Ultimul eveniment: " + current_time() + " — Trimis " + label)
        : ("Ultimul eveniment: " + current_time() + " — Eroare trimitere (deconectat)");
    event_box_->label(event_text_.c_str());
    popup_win_->hide();
    status_win_->redraw();
}

} // namespace doorbell::host
