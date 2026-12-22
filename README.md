# Smart Doorbell MQTT (Proiect IDI)

Sistem modular, simplu și failproof de sonerie peste **MQTT** (cu **Eclipse Mosquitto / `libmosquitto`**) între un **Raspberry Pi 4B** și un **Host Windows**, scris în **C++17 nativ**.

## Hardware (Raspberry Pi 4B)

| Componentă | Pin BCM | Detalii |
|---|---|---|
| Buton touch **HW-763** | **GPIO 23** | Active-HIGH (intern pull-down + debounce 30 ms; buzzer max 3/s = 333 ms, MQTT `RING` cooldown 2 s) |
| Buzzer pasiv | **GPIO 24** | **Low Level Trigger** (`LG_SET_ACTIVE_LOW`, idle = HIGH / silențios, unde PWM via `liblgpio`) |

## Protocol MQTT

Broker-ul **Mosquitto** rulează local pe Raspberry Pi (`192.168.1.137:1883`).

| Direcție | Topic | Payload | Efect |
|---|---|---|---|
| Sonerie → Hub | `sonerie/event` | `RING` | Pi face `BZZ BZZ` scurt; Host redă „ding-dong” + popup |
| Hub → Sonerie | `sonerie/cmd` | `ACCEPT` | Host redă chime **ACCEPT**; Pi redă sunetul **ACCEPT** (ton ascendent) |
| Hub → Sonerie | `sonerie/cmd` | `DECLINE` | Host redă ton **DECLINE**; Pi redă sunetul **DECLINED** (ton descendent grav) |

## Structura proiectelor

```text
Proiect IDI/
├── common/
│   └── protocol.hpp              # Constante partajate (topicuri, mesaje, port)
├── pi/                           # Proiect CMake: Raspberry Pi (libmosquitto + liblgpio)
│   ├── CMakeLists.txt
│   ├── include/
│   │   ├── config.hpp
│   │   ├── buzzer.hpp
│   │   ├── touch_button.hpp
│   │   ├── mqtt_service.hpp
│   │   └── doorbell_app.hpp
│   └── src/
│       ├── buzzer.cpp
│       ├── touch_button.cpp
│       ├── mqtt_service.cpp
│       ├── doorbell_app.cpp
│       └── main.cpp
└── host/                         # Proiect CMake: Windows Desktop (Win32 + libmosquitto static)
    ├── CMakeLists.txt
    ├── build.bat
    ├── include/
    │   ├── config.hpp
    │   ├── sound_player.hpp
    │   ├── mqtt_service.hpp
    │   └── doorbell_ui.hpp
    └── src/
        ├── sound_player.cpp
        ├── mqtt_service.cpp
        ├── doorbell_ui.cpp
        └── main.cpp
```

## Compilare și rulare

### 1. Proiectul Raspberry Pi (`/home/pi/Desktop/Proiect IDI/pi`)

```bash
cd "/home/pi/Desktop/Proiect IDI/pi"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/doorbell_pi                      # implicit 127.0.0.1:1883
# sau: ./build/doorbell_pi 192.168.1.137 1883
```

### 2. Proiectul Host Windows (`x64` — compatibil și pe `ARM64` prin Prism)

```bat
host\build.bat               :: compilează host\build\doorbell_host.exe (libmosquitto static + CRT static)
host\build.bat arm64         :: opțional: compilare nativă ARM64 (necesită componenta MSVC ARM64)
```

Rulare:
```bat
host\build\doorbell_host.exe                      :: implicit 192.168.1.137:1883
host\build\doorbell_host.exe 192.168.1.137 1883   :: broker personalizat
```

- **Minimizare**: aplicația rămâne activă în **System Tray**.
- **Popup apel**: `Enter` / `A` sau **ACCEPT** trimite `ACCEPT`; `Esc` / `D` sau **DECLINE** trimite `DECLINE`.
