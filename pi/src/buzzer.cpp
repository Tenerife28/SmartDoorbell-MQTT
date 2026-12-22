#include "buzzer.hpp"

#include <lgpio.h>

#include <chrono>

namespace doorbell::pi {

PassiveBuzzer::~PassiveBuzzer() { shutdown(); }

bool PassiveBuzzer::init(int chip_handle, int gpio_pin) {
    chip_ = chip_handle;
    gpio_ = gpio_pin;

    // Active-low output with logical 0 -> physical HIGH (silent).
    if (lgGpioClaimOutput(chip_, LG_SET_ACTIVE_LOW, gpio_, 0) < 0) {
        chip_ = -1;
        return false;
    }

    stopping_ = false;
    worker_ = std::thread(&PassiveBuzzer::worker_loop, this);
    return true;
}

void PassiveBuzzer::play(Sound sound) {
    if (chip_ < 0 || sound == Sound::None) return;
    {
        std::lock_guard<std::mutex> lock(mtx_);
        pending_ = sound;
        ++generation_;
    }
    cv_.notify_one();
}

void PassiveBuzzer::shutdown() {
    if (chip_ < 0) return;
    {
        std::lock_guard<std::mutex> lock(mtx_);
        stopping_ = true;
        pending_ = Sound::None;
        ++generation_;
    }
    cv_.notify_one();
    if (worker_.joinable()) worker_.join();
    silence();
    lgGpioFree(chip_, gpio_);
    chip_ = -1;
}

void PassiveBuzzer::silence() {
    if (chip_ < 0) return;
    lgTxPwm(chip_, gpio_, 0.0f, 0.0f, 0, 0);
    lgGpioWrite(chip_, gpio_, 0); // logical 0 = physical HIGH (OFF)
}

bool PassiveBuzzer::sleep_interruptible(int total_ms, uint64_t my_gen) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(total_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        if (generation_.load() != my_gen) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return generation_.load() == my_gen;
}

void PassiveBuzzer::play_notes(const std::vector<Note>& notes, uint64_t my_gen) {
    for (const auto& n : notes) {
        if (generation_.load() != my_gen) break;
        if (n.freq_hz > 0.0f) lgTxPwm(chip_, gpio_, n.freq_hz, 50.0f, 0, 0);
        else silence();
        if (!sleep_interruptible(n.duration_ms, my_gen)) break;
    }
    silence();
}

void PassiveBuzzer::worker_loop() {
    while (true) {
        Sound s = Sound::None;
        uint64_t gen = 0;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait(lock, [&] { return stopping_ || pending_ != Sound::None; });
            if (stopping_) break;
            s = pending_;
            pending_ = Sound::None;
            gen = generation_.load();
        }

        if (s == Sound::Ring) {
            play_notes({{880.0f, 160}, {0.0f, 110}, {880.0f, 160}}, gen);
        } else if (s == Sound::Accept) {
            play_notes({{1047.0f, 100}, {0.0f, 30}, {1319.0f, 100}, {0.0f, 30}, {1568.0f, 240}}, gen);
        } else if (s == Sound::Decline) {
            play_notes({{520.0f, 180}, {0.0f, 60}, {340.0f, 320}}, gen);
        }
    }
    silence();
}

} // namespace doorbell::pi
