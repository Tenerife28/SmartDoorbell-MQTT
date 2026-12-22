cmake_minimum_required(VERSION 3.16)
project(doorbell_pi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(doorbell_pi
    src/main.cpp
    src/buzzer.cpp
    src/touch_button.cpp
    src/mqtt_service.cpp
    src/doorbell_app.cpp
)

target_include_directories(doorbell_pi PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../common
)

target_compile_options(doorbell_pi PRIVATE -Wall -Wextra)

target_link_libraries(doorbell_pi PRIVATE
    mosquitto
    lgpio
    Threads::Threads
)
