#include "doorbell_ui.hpp"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Double_Window.H>
#include <FL/x.H>

#include <windows.h>

#include <cstdio>
#include <ctime>

namespace doorbell::host {

namespace {

// Windows 11 Fluent light palette
const Fl_Color kWinBg        = fl_rgb_color(243, 243, 243); // #F3F3F3
const Fl_Color kCardBg       = fl_rgb_color(255, 255, 255); // #FFFFFF
const Fl_Color kAccentBlue   = fl_rgb_color(0, 103, 192);   // #0067C0
const Fl_Color kTextPrimary  = fl_rgb_color(26, 26, 26);    // #1A1A1A
const Fl_Color kTextMuted    = fl_rgb_color(96, 94, 92);    // #605E5C
const Fl_Color kGreen        = fl_rgb_color(16, 124, 16);   // #107C10
const Fl_Color kGreenDown    = fl_rgb_color(11, 90, 11);
const Fl_Color kRed          = fl_rgb_color(196, 43, 28);   // #C42B1C
const Fl_Color kRedDown      = fl_rgb_color(164, 38, 44);
const Fl_Color kAmber        = fl_rgb_color(157, 93, 0);    // #9D5D00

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

Fl_Button* make_fluent_button(int x, int y, int w, int h, const char* label,
                              Fl_Color bg, Fl_Color down_bg, int shortcut) {
    auto* btn = new Fl_Button(x, y, w, h, label);
    btn->box(FL_RFLAT_BOX);
    btn->down_box(FL_RFLAT_BOX);
    btn->color(bg, down_bg);
    btn->labelcolor(FL_WHITE);
    btn->labelfont(FL_HELVETICA_BOLD);
    btn->labelsize(14);
    btn->clear_visible_focus();
    btn->shortcut(shortcut);
    return btn;
}

// Handles Enter -> Accept cleanly without the legacy Fl_Return_Button arrow icon.
class PopupWindow : public Fl_Double_Window {
public:
    PopupWindow(int w, int h, const char* title, std::function<void()> on_enter)
        : Fl_Double_Window(w, h, title), on_enter_(std::move(on_enter)) {}

    int handle(int ev) override {
        if (ev == FL_SHORTCUT && (Fl::event_key() == FL_Enter || Fl::event_key() == FL_KP_Enter)) {
            if (on_enter_) on_enter_();
            return 1;
        }
        return Fl_Double_Window::handle(ev);
    }

private:
    std::function<void()> on_enter_;
};

} // namespace

DoorbellUI::DoorbellUI(const std::string& broker_host,
                       uint16_t broker_port,
                       DecisionCallback on_decision,
                       RingSoundCallback on_ring_sound)
    : broker_text_("Broker MQTT:  " + broker_host + ":" + std::to_string(broker_port)),
      on_decision_(std::move(on_decision)),
      on_ring_sound_(std::move(on_ring_sound)) {
    // Native Windows 11 typography (replaces FLTK's legacy Microsoft Sans Serif)
    Fl::set_font(FL_HELVETICA,      " Segoe UI");
    Fl::set_font(FL_HELVETICA_BOLD, " Segoe UI Semibold");
    Fl::background(243, 243, 243);

    // --- Status window ---
    status_win_ = std::make_unique<Fl_Double_Window>(420, 146, "Sonerie MQTT — Host");
    status_win_->color(kWinBg);
    status_win_->callback([](Fl_Widget*, void* u) {
        auto* self = static_cast<DoorbellUI*>(u);
        if (self->popup_win_) self->popup_win_->hide();
        self->status_win_->hide();
    }, this);

    auto* card = new Fl_Box(14, 14, 392, 118);
    card->box(FL_RFLAT_BOX);
    card->color(kCardBg);

    auto* heading = new Fl_Box(28, 24, 160, 26, "Sonerie MQTT");
    heading->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    heading->labelfont(FL_HELVETICA_BOLD);
    heading->labelsize(16);
    heading->labelcolor(kTextPrimary);

    status_box_ = new Fl_Box(190, 24, 202, 26, "○ Reconectare...");
    status_box_->align(FL_ALIGN_RIGHT | FL_ALIGN_INSIDE);
    status_box_->labelfont(FL_HELVETICA_BOLD);
    status_box_->labelsize(13);
    status_box_->labelcolor(kAmber);

    broker_box_ = new Fl_Box(28, 58, 364, 24, broker_text_.c_str());
    broker_box_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    broker_box_->labelsize(13);
    broker_box_->labelcolor(kTextMuted);

    event_box_ = new Fl_Box(28, 90, 364, 24, event_text_.c_str());
    event_box_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    event_box_->labelsize(13);
    event_box_->labelcolor(kTextPrimary);
    status_win_->end();

    // --- Ring alert popup (hidden initially) ---
    popup_win_ = std::make_unique<PopupWindow>(396, 182, "Sonerie — Apel la ușă", [this]() {
        handle_decision(Decision::Accept);
    });
    popup_win_->color(kWinBg);
    popup_win_->callback([](Fl_Widget* w, void*) { w->hide(); });

    auto* accent = new Fl_Box(0, 0, 396, 4);
    accent->box(FL_FLAT_BOX);
    accent->color(kAccentBlue);

    auto* title = new Fl_Box(24, 22, 348, 34, "Cineva sună la ușă!");
    title->labelfont(FL_HELVETICA_BOLD);
    title->labelsize(20);
    title->labelcolor(kTextPrimary);

    popup_sub_ = new Fl_Box(24, 58, 348, 22, "");
    popup_sub_->labelsize(12);
    popup_sub_->labelcolor(kTextMuted);

    auto* btn_accept = make_fluent_button(24, 106, 166, 46, "ACCEPT", kGreen, kGreenDown, 'a');
    btn_accept->callback([](Fl_Widget*, void* u) {
        static_cast<DoorbellUI*>(u)->handle_decision(Decision::Accept);
    }, this);

    auto* btn_decline = make_fluent_button(206, 106, 166, 46, "DECLINE", kRed, kRedDown, 'd');
    btn_decline->callback([](Fl_Widget*, void* u) {
        static_cast<DoorbellUI*>(u)->handle_decision(Decision::Decline);
    }, this);

    popup_win_->end();
}

DoorbellUI::~DoorbellUI() = default;

void DoorbellUI::show() { status_win_->show(); }
int DoorbellUI::run() { return Fl::run(); }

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
    status_box_->label(connected ? "● Conectat" : "○ Reconectare...");
    status_box_->labelcolor(connected ? kGreen : kAmber);
    status_win_->redraw();
}

void DoorbellUI::show_ring_popup() {
    std::string t = current_time();
    event_text_ = "Ultimul eveniment: " + t + " — RING";
    event_box_->label(event_text_.c_str());
    status_win_->redraw();

    if (on_ring_sound_) on_ring_sound_();

    ring_sub_text_ = "Apel primit la " + t + "  •  Enter / A = Accept, D = Decline";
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
