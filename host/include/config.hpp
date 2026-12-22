#pragma once

#include <windows.h>

namespace doorbell::host {

constexpr const char* MQTT_CLIENT_ID = "sonerie-host";
constexpr int MQTT_KEEPALIVE_SEC     = 20;
constexpr int MQTT_RECONNECT_MS      = 2000;

constexpr wchar_t kStatusClass[] = L"SmartDoorbellHostStatusWnd";
constexpr wchar_t kPopupClass[]  = L"SmartDoorbellHostPopupWnd";
constexpr wchar_t kMutexName[]   = L"Local\\SmartDoorbellHostSingleInstance";

constexpr UINT WM_MQTT_STATUS = WM_APP + 1;
constexpr UINT WM_MQTT_RING   = WM_APP + 2;
constexpr UINT WM_TRAY_ICON   = WM_APP + 3;

constexpr UINT ID_TRAY_ICON   = 100;
constexpr UINT ID_TRAY_SHOW   = 101;
constexpr UINT ID_TRAY_EXIT   = 102;
constexpr UINT ID_BTN_ACCEPT  = 201;
constexpr UINT ID_BTN_DECLINE = 202;

} // namespace doorbell::host
