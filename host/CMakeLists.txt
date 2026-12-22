cmake_minimum_required(VERSION 3.16)
cmake_policy(SET CMP0091 NEW)

project(doorbell_host LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static CRT (/MT) so doorbell_host.exe is fully portable (x64 & ARM64 via Prism)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

# --- Eclipse Mosquitto (libmosquitto static) ---
set(WITH_TLS              OFF CACHE BOOL "" FORCE)
set(WITH_TLS_PSK          OFF CACHE BOOL "" FORCE)
set(WITH_EC               OFF CACHE BOOL "" FORCE)
set(WITH_SRV              OFF CACHE BOOL "" FORCE)
set(WITH_CJSON            OFF CACHE BOOL "" FORCE)
set(WITH_SOCKS            OFF CACHE BOOL "" FORCE)
set(WITH_BUNDLED_DEPS     ON  CACHE BOOL "" FORCE)
set(WITH_STATIC_LIBRARIES ON  CACHE BOOL "" FORCE)
set(WITH_THREADING        OFF CACHE BOOL "" FORCE)
set(WITH_CLIENTS          OFF CACHE BOOL "" FORCE)
set(WITH_BROKER           OFF CACHE BOOL "" FORCE)
set(WITH_APPS             OFF CACHE BOOL "" FORCE)
set(WITH_PLUGINS          OFF CACHE BOOL "" FORCE)
set(DOCUMENTATION         OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    mosquitto
    GIT_REPOSITORY https://github.com/eclipse-mosquitto/mosquitto.git
    GIT_TAG        v2.0.21
    GIT_SHALLOW    TRUE
)

# --- FLTK 1.4 (lightweight native C++ GUI library, static) ---
set(FLTK_MSVC_RUNTIME_DLL     OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_TEST           OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_EXAMPLES       OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_FLUID          OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_FLTK_OPTIONS   OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_FORMS          OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_GL             OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_SHARED_LIBS    OFF CACHE BOOL "" FORCE)
set(FLTK_OPTION_PRINT_SUPPORT OFF CACHE BOOL "" FORCE)
set(FLTK_OPTION_SVG           OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_HTML_DOCS      OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_FLUID_DOCS     OFF CACHE BOOL "" FORCE)
set(FLTK_BUILD_PDF_DOCS       OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    fltk
    GIT_REPOSITORY https://github.com/fltk/fltk.git
    GIT_TAG        release-1.4.5
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(mosquitto fltk)

add_executable(doorbell_host WIN32
    src/main.cpp
    src/sound_player.cpp
    src/mqtt_service.cpp
    src/doorbell_ui.cpp
)

target_include_directories(doorbell_host PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../common
    ${mosquitto_SOURCE_DIR}/include
)

target_compile_definitions(doorbell_host PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

if(MSVC)
    target_compile_options(doorbell_host PRIVATE /W4 /EHsc /utf-8)
    target_link_options(doorbell_host PRIVATE /ENTRY:mainCRTStartup)
endif()

target_link_libraries(doorbell_host PRIVATE
    fltk::fltk
    libmosquitto_static
    ws2_32
    winmm
)
