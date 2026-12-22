#include "doorbell_ui.hpp"
#include "config.hpp"

#include <cstdio>
#include <ctime>

namespace doorbell::host {

namespace {

std::wstring widen_ascii(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}

std::wstring current_time_str() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_s(&tm_local, &now);
    wchar_t buf[16]{};
    swprintf_s(buf, L"%02d:%02d:%02d", tm_local.tm_hour, tm_local.tm_min, tm_local.tm_sec);
    return buf;
}

int query_system_dpi() {
    HDC hdc = GetDC(nullptr);
    int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSY) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);
    return dpi > 0 ? dpi : 96;
}

} // namespace

DoorbellUI::~DoorbellUI() {
    cleanup();
}

void DoorbellUI::enable_dpi_awareness() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using SetDpiCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<SetDpiCtxFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (fn && fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
            return;
        }
    }
    SetProcessDPIAware();
}

int DoorbellUI::scale(int px) const {
    return MulDiv(px, dpi_, 96);
}

HFONT DoorbellUI::make_font(int pt, int weight) const {
    return CreateFontW(
        -MulDiv(pt, dpi_, 72), 0, 0, 0, weight,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

bool DoorbellUI::init(HINSTANCE hinst,
                      const std::string& broker_host,
                      uint16_t broker_port,
                      DecisionCallback on_decision,
                      RingSoundCallback on_ring_sound) {
    hinst_ = hinst;
    dpi_ = query_system_dpi();
    on_decision_ = std::move(on_decision);
    on_ring_sound_ = std::move(on_ring_sound);
    broker_label_ = widen_ascii(broker_host) + L":" + std::to_wstring(broker_port);

    hFontTitle_  = make_font(16, FW_BOLD);
    hFontNormal_ = make_font(10, FW_NORMAL);
    hFontButton_ = make_font(11, FW_BOLD);
    hFontSmall_  = make_font(9, FW_NORMAL);
    hBrushBg_    = CreateSolidBrush(RGB(248, 249, 251));

    WNDCLASSEXW wcStatus{};
    wcStatus.cbSize        = sizeof(wcStatus);
    wcStatus.lpfnWndProc   = &DoorbellUI::status_wnd_proc;
    wcStatus.hInstance     = hinst_;
    wcStatus.hIcon         = LoadIconW(nullptr, IDI_INFORMATION);
    wcStatus.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wcStatus.hbrBackground = hBrushBg_;
    wcStatus.lpszClassName = kStatusClass;
    RegisterClassExW(&wcStatus);

    WNDCLASSEXW wcPopup{};
    wcPopup.cbSize        = sizeof(wcPopup);
    wcPopup.lpfnWndProc   = &DoorbellUI::popup_wnd_proc;
    wcPopup.hInstance     = hinst_;
    wcPopup.hIcon         = LoadIconW(nullptr, IDI_INFORMATION);
    wcPopup.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wcPopup.hbrBackground = hBrushBg_;
    wcPopup.lpszClassName = kPopupClass;
    RegisterClassExW(&wcPopup);

    // Status window
    RECT sr = { 0, 0, scale(400), scale(156) };
    DWORD statusStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&sr, statusStyle, FALSE);

    hStatusWnd_ = CreateWindowExW(
        0, kStatusClass, L"Sonerie MQTT \u2014 Host", statusStyle,
        CW_USEDEFAULT, CW_USEDEFAULT, sr.right - sr.left, sr.bottom - sr.top,
        nullptr, nullptr, hinst_, this);
    if (!hStatusWnd_) return false;

    // Alert popup (hidden initially)
    RECT pr = { 0, 0, scale(380), scale(182) };
    DWORD popupStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&pr, popupStyle, FALSE);

    hPopupWnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_APPWINDOW,
        kPopupClass, L"Sonerie \u2014 Apel la u\u0219\u0103", popupStyle,
        CW_USEDEFAULT, CW_USEDEFAULT, pr.right - pr.left, pr.bottom - pr.top,
        nullptr, nullptr, hinst_, this);
    if (!hPopupWnd_) return false;

    // System tray icon
    nid_.cbSize           = sizeof(nid_);
    nid_.hWnd             = hStatusWnd_;
    nid_.uID              = ID_TRAY_ICON;
    nid_.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = WM_TRAY_ICON;
    nid_.hIcon            = LoadIconW(nullptr, IDI_INFORMATION);
    wcsncpy_s(nid_.szTip, L"Sonerie MQTT \u2014 Reconectare...", _TRUNCATE);
    tray_added_ = (Shell_NotifyIconW(NIM_ADD, &nid_) != FALSE);

    return true;
}

void DoorbellUI::show(int nCmdShow) {
    if (!hStatusWnd_) return;
    ShowWindow(hStatusWnd_, nCmdShow);
    UpdateWindow(hStatusWnd_);
}

int DoorbellUI::run_message_loop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (hPopupWnd_ && IsWindowVisible(hPopupWnd_) &&
            (msg.hwnd == hPopupWnd_ || IsChild(hPopupWnd_, msg.hwnd)) &&
            msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_ESCAPE || msg.wParam == 'D') {
                SendMessageW(hPopupWnd_, WM_COMMAND, ID_BTN_DECLINE, 0);
                continue;
            }
            if (msg.wParam == 'A') {
                SendMessageW(hPopupWnd_, WM_COMMAND, ID_BTN_ACCEPT, 0);
                continue;
            }
            if (msg.wParam == VK_RETURN && msg.hwnd != hBtnDecline_) {
                SendMessageW(hPopupWnd_, WM_COMMAND, ID_BTN_ACCEPT, 0);
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void DoorbellUI::cleanup() {
    if (tray_added_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        tray_added_ = false;
    }
    if (hFontTitle_)  { DeleteObject(hFontTitle_);  hFontTitle_  = nullptr; }
    if (hFontNormal_) { DeleteObject(hFontNormal_); hFontNormal_ = nullptr; }
    if (hFontButton_) { DeleteObject(hFontButton_); hFontButton_ = nullptr; }
    if (hFontSmall_)  { DeleteObject(hFontSmall_);  hFontSmall_  = nullptr; }
    if (hBrushBg_)    { DeleteObject(hBrushBg_);    hBrushBg_    = nullptr; }
}

void DoorbellUI::post_connection_status(bool connected) {
    connected_.store(connected);
    if (hStatusWnd_) {
        PostMessageW(hStatusWnd_, WM_MQTT_STATUS, connected ? 1 : 0, 0);
    }
}

void DoorbellUI::post_ring_event() {
    if (hStatusWnd_) {
        PostMessageW(hStatusWnd_, WM_MQTT_RING, 0, 0);
    }
}

void DoorbellUI::update_tray_tooltip() {
    if (!tray_added_) return;
    const wchar_t* tip = connected_.load()
        ? L"Sonerie MQTT \u2014 Conectat"
        : L"Sonerie MQTT \u2014 Reconectare...";
    wcsncpy_s(nid_.szTip, tip, _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid_);
}

void DoorbellUI::show_ring_popup() {
    last_ring_time_ = current_time_str();
    last_event_ = last_ring_time_ + L" \u2014 RING (apel activ)";
    if (hStatusWnd_) {
        InvalidateRect(hStatusWnd_, nullptr, TRUE);
    }

    if (on_ring_sound_) {
        on_ring_sound_();
    }

    if (!hPopupWnd_) return;

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    RECT rc{};
    GetWindowRect(hPopupWnd_, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x = work.left + ((work.right - work.left) - w) / 2;
    int y = work.top + ((work.bottom - work.top) - h) / 2;

    SetWindowPos(hPopupWnd_, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW);
    ShowWindow(hPopupWnd_, SW_SHOWNORMAL);
    SetForegroundWindow(hPopupWnd_);
    InvalidateRect(hPopupWnd_, nullptr, TRUE);

    FLASHWINFO fwi{};
    fwi.cbSize = sizeof(fwi);
    fwi.hwnd = hPopupWnd_;
    fwi.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
    fwi.uCount = 4;
    FlashWindowEx(&fwi);
}

void DoorbellUI::handle_decision(Decision decision) {
    bool ok = on_decision_ ? on_decision_(decision) : false;
    const wchar_t* label = (decision == Decision::Accept) ? L"ACCEPT" : L"DECLINE";
    std::wstring t = current_time_str();
    last_event_ = ok
        ? (t + L" \u2014 Trimis " + label)
        : (t + L" \u2014 Eroare trimitere (deconectat)");

    if (hPopupWnd_) {
        ShowWindow(hPopupWnd_, SW_HIDE);
    }
    if (hStatusWnd_) {
        InvalidateRect(hStatusWnd_, nullptr, TRUE);
    }
}

void DoorbellUI::draw_flat_button(const DRAWITEMSTRUCT* dis) const {
    bool is_accept = (dis->CtlID == ID_BTN_ACCEPT);
    bool pressed   = (dis->itemState & ODS_SELECTED) != 0;
    bool focused   = (dis->itemState & ODS_FOCUS) != 0;

    COLORREF bg = is_accept
        ? (pressed ? RGB(23, 114, 51) : RGB(30, 142, 62))
        : (pressed ? RGB(176, 36, 26) : RGB(217, 48, 37));

    HBRUSH brush = CreateSolidBrush(bg);
    HPEN pen = CreatePen(PS_SOLID, focused ? 2 : 1, focused ? RGB(255, 255, 255) : bg);

    HGDIOBJ oldBrush = SelectObject(dis->hDC, brush);
    HGDIOBJ oldPen   = SelectObject(dis->hDC, pen);

    FillRect(dis->hDC, &dis->rcItem, hBrushBg_);
    RoundRect(dis->hDC,
              dis->rcItem.left, dis->rcItem.top,
              dis->rcItem.right, dis->rcItem.bottom,
              scale(10), scale(10));

    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, RGB(255, 255, 255));
    HGDIOBJ oldFont = SelectObject(dis->hDC, hFontButton_);

    const wchar_t* text = is_accept ? L"ACCEPT" : L"DECLINE";
    RECT textRc = dis->rcItem;
    DrawTextW(dis->hDC, text, -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(dis->hDC, oldFont);
}

LRESULT DoorbellUI::handle_popup_msg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            hBtnAccept_ = CreateWindowExW(
                0, L"BUTTON", L"ACCEPT",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                scale(24), scale(112), scale(156), scale(46),
                hwnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ID_BTN_ACCEPT)),
                hinst_, nullptr);

            hBtnDecline_ = CreateWindowExW(
                0, L"BUTTON", L"DECLINE",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                scale(200), scale(112), scale(156), scale(46),
                hwnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ID_BTN_DECLINE)),
                hinst_, nullptr);
            return 0;

        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (dis && (dis->CtlID == ID_BTN_ACCEPT || dis->CtlID == ID_BTN_DECLINE)) {
                draw_flat_button(dis);
                return TRUE;
            }
            break;
        }

        case WM_COMMAND: {
            UINT id = LOWORD(wp);
            if (id == ID_BTN_ACCEPT) {
                handle_decision(Decision::Accept);
                return 0;
            }
            if (id == ID_BTN_DECLINE) {
                handle_decision(Decision::Decline);
                return 0;
            }
            break;
        }

        case WM_KEYDOWN:
            if (wp == VK_RETURN || wp == 'A') {
                handle_decision(Decision::Accept);
                return 0;
            }
            if (wp == VK_ESCAPE || wp == 'D') {
                handle_decision(Decision::Decline);
                return 0;
            }
            break;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, hBrushBg_);
            SetBkMode(hdc, TRANSPARENT);

            HBRUSH accent = CreateSolidBrush(RGB(37, 99, 235));
            RECT barRc = { 0, 0, rc.right, scale(5) };
            FillRect(hdc, &barRc, accent);
            DeleteObject(accent);

            HGDIOBJ oldFont = SelectObject(hdc, hFontTitle_);
            SetTextColor(hdc, RGB(24, 28, 36));
            RECT titleRc = { scale(20), scale(24), rc.right - scale(20), scale(62) };
            DrawTextW(hdc, L"Cineva sun\u0103 la u\u0219\u0103!", -1, &titleRc,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            SelectObject(hdc, hFontSmall_);
            SetTextColor(hdc, RGB(95, 105, 120));
            std::wstring sub = L"Apel primit la " + last_ring_time_ +
                               L"  \u2022  Enter = Accept, Esc = Decline";
            RECT subRc = { scale(20), scale(64), rc.right - scale(20), scale(94) };
            DrawTextW(hdc, sub.c_str(), -1, &subRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            SelectObject(hdc, oldFont);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CLOSE:
            ShowWindow(hwnd, SW_HIDE);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT DoorbellUI::handle_status_msg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_MQTT_STATUS:
            update_tray_tooltip();
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;

        case WM_MQTT_RING:
            show_ring_popup();
            return 0;

        case WM_SIZE:
            if (wp == SIZE_MINIMIZED) {
                ShowWindow(hwnd, SW_HIDE);
                return 0;
            }
            break;

        case WM_TRAY_ICON:
            if (lp == WM_LBUTTONDBLCLK || lp == WM_LBUTTONUP) {
                ShowWindow(hwnd, SW_SHOWNORMAL);
                SetForegroundWindow(hwnd);
                return 0;
            }
            if (lp == WM_RBUTTONUP) {
                POINT pt{};
                GetCursorPos(&pt);
                HMENU menu = CreatePopupMenu();
                AppendMenuW(menu, MF_STRING, ID_TRAY_SHOW, L"Deschide");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Ie\u0219ire");
                SetForegroundWindow(hwnd);
                TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
                DestroyMenu(menu);
                return 0;
            }
            break;

        case WM_COMMAND: {
            UINT id = LOWORD(wp);
            if (id == ID_TRAY_SHOW) {
                ShowWindow(hwnd, SW_SHOWNORMAL);
                SetForegroundWindow(hwnd);
                return 0;
            }
            if (id == ID_TRAY_EXIT) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, hBrushBg_);
            SetBkMode(hdc, TRANSPARENT);

            HGDIOBJ oldFont = SelectObject(hdc, hFontNormal_);

            SetTextColor(hdc, RGB(40, 46, 56));
            std::wstring brokerLine = L"Broker MQTT:  " + broker_label_;
            RECT r1 = { scale(20), scale(18), rc.right - scale(20), scale(44) };
            DrawTextW(hdc, brokerLine.c_str(), -1, &r1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            bool conn = connected_.load();
            SetTextColor(hdc, conn ? RGB(24, 128, 56) : RGB(197, 81, 0));
            const wchar_t* statusText = conn
                ? L"Status:  \u25cf Conectat (ascult\u0103 sonerie/event)"
                : L"Status:  \u25cb Reconectare la broker...";
            RECT r2 = { scale(20), scale(48), rc.right - scale(20), scale(74) };
            DrawTextW(hdc, statusText, -1, &r2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            SetTextColor(hdc, RGB(40, 46, 56));
            std::wstring evLine = L"Ultimul eveniment:  " + last_event_;
            RECT r3 = { scale(20), scale(82), rc.right - scale(20), scale(108) };
            DrawTextW(hdc, evLine.c_str(), -1, &r3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            SelectObject(hdc, hFontSmall_);
            SetTextColor(hdc, RGB(115, 124, 138));
            RECT r4 = { scale(20), scale(118), rc.right - scale(20), scale(142) };
            DrawTextW(hdc, L"Minimizeaz\u0103 fereastra pentru a o l\u0103sa activ\u0103 \u00een System Tray.",
                      -1, &r4, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            SelectObject(hdc, oldFont);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            if (tray_added_) {
                Shell_NotifyIconW(NIM_DELETE, &nid_);
                tray_added_ = false;
            }
            if (hPopupWnd_) {
                DestroyWindow(hPopupWnd_);
                hPopupWnd_ = nullptr;
            }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK DoorbellUI::status_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    auto* self = reinterpret_cast<DoorbellUI*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self ? self->handle_status_msg(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK DoorbellUI::popup_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    auto* self = reinterpret_cast<DoorbellUI*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self ? self->handle_popup_msg(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace doorbell::host
