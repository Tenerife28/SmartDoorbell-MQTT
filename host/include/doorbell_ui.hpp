#pragma once

#include <windows.h>
#include <shellapi.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>

namespace doorbell::host {

enum class Decision {
    Accept,
    Decline
};

// Native Win32 status window, System Tray icon, and foreground Ring alert popup.
class DoorbellUI {
public:
    using DecisionCallback = std::function<bool(Decision)>;
    using RingSoundCallback = std::function<void()>;

    DoorbellUI() = default;
    ~DoorbellUI();

    DoorbellUI(const DoorbellUI&) = delete;
    DoorbellUI& operator=(const DoorbellUI&) = delete;

    static void enable_dpi_awareness();

    bool init(HINSTANCE hinst,
              const std::string& broker_host,
              uint16_t broker_port,
              DecisionCallback on_decision,
              RingSoundCallback on_ring_sound);

    void show(int nCmdShow);
    int run_message_loop();
    void cleanup();

    // Thread-safe notifications callable from the MQTT worker thread.
    void post_connection_status(bool connected);
    void post_ring_event();

private:
    int scale(int px) const;
    HFONT make_font(int pt, int weight) const;
    void update_tray_tooltip();
    void show_ring_popup();
    void handle_decision(Decision decision);
    void draw_flat_button(const DRAWITEMSTRUCT* dis) const;

    LRESULT handle_status_msg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_popup_msg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    static LRESULT CALLBACK status_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK popup_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    HINSTANCE hinst_ = nullptr;
    HWND hStatusWnd_ = nullptr;
    HWND hPopupWnd_  = nullptr;
    HWND hBtnAccept_ = nullptr;
    HWND hBtnDecline_ = nullptr;

    HFONT hFontTitle_  = nullptr;
    HFONT hFontNormal_ = nullptr;
    HFONT hFontButton_ = nullptr;
    HFONT hFontSmall_  = nullptr;
    HBRUSH hBrushBg_   = nullptr;

    NOTIFYICONDATAW nid_{};
    bool tray_added_ = false;
    int dpi_ = 96;

    std::wstring broker_label_;
    std::wstring last_event_ = L"\u00cen a\u0219teptare...";
    std::wstring last_ring_time_;
    std::atomic<bool> connected_{false};

    DecisionCallback on_decision_;
    RingSoundCallback on_ring_sound_;
};

} // namespace doorbell::host
