#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace doorbell::pi {

enum class Sound {
    None,
    Ring,    // Short "BZZ BZZ"
    Accept,  // Ascending cheerful chime
    Decline  // Low descending rejection tone
};

// Passive buzzer driver (Low Level Trigger) via liblgpio.
// Uses LG_SET_ACTIVE_LOW so logical 0 keeps the physical pin HIGH (silent).
class PassiveBuzzer {
public:
    PassiveBuzzer() = default;
    ~PassiveBuzzer();

    PassiveBuzzer(const PassiveBuzzer&) = delete;
    PassiveBuzzer& operator=(const PassiveBuzzer&) = delete;

    bool init(int chip_handle, int gpio_pin);
    void play(Sound sound);
    void shutdown();

private:
    struct Note {
        float freq_hz; // 0 = pause
        int duration_ms;
    };

    void silence();
    bool sleep_interruptible(int total_ms, uint64_t my_gen);
    void play_notes(const std::vector<Note>& notes, uint64_t my_gen);
    void worker_loop();

    int chip_ = -1;
    int gpio_ = -1;
    std::mutex mtx_;
    std::condition_variable cv_;
    std::thread worker_;
    bool stopping_ = false;
    Sound pending_ = Sound::None;
    std::atomic<uint64_t> generation_{0};
};

} // namespace doorbell::pi
