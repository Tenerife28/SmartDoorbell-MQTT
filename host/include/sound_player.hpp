#pragma once

#include <cstdint>
#include <vector>

namespace doorbell::host {

enum class Chime {
    Ring,
    Accept,
    Decline
};

// Pre-synthesizes gentle in-memory WAV chimes and plays them via WinMM.
class SoundPlayer {
public:
    SoundPlayer() = default;
    ~SoundPlayer();

    SoundPlayer(const SoundPlayer&) = delete;
    SoundPlayer& operator=(const SoundPlayer&) = delete;

    void init();
    void play(Chime chime) const;
    void stop();

private:
    struct BellNote {
        double start_sec;
        double freq_hz;
        double decay_sec;
    };

    static std::vector<uint8_t> build_chime_wav(double duration_sec,
                                                double volume,
                                                const std::vector<BellNote>& notes);

    std::vector<uint8_t> ring_wav_;
    std::vector<uint8_t> accept_wav_;
    std::vector<uint8_t> decline_wav_;
};

} // namespace doorbell::host
