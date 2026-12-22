#include "sound_player.hpp"

#include <windows.h>
#include <mmsystem.h>

#include <cmath>
#include <cstring>

namespace doorbell::host {

SoundPlayer::~SoundPlayer() {
    stop();
}

void SoundPlayer::init() {
    // Classic soft doorbell "ding-dong" (E5 -> C5)
    ring_wav_ = build_chime_wav(1.15, 0.30, {
        {0.00, 659.25, 0.28},
        {0.34, 523.25, 0.34}
    });

    // Warm ascending confirmation chime (C5 -> E5 -> G5)
    accept_wav_ = build_chime_wav(0.65, 0.28, {
        {0.00, 523.25, 0.16},
        {0.11, 659.25, 0.18},
        {0.22, 783.99, 0.28}
    });

    // Gentle descending decline tone (G4 -> D4)
    decline_wav_ = build_chime_wav(0.60, 0.28, {
        {0.00, 392.00, 0.18},
        {0.16, 293.66, 0.26}
    });
}

void SoundPlayer::play(Chime chime) const {
    const std::vector<uint8_t>* wav = nullptr;
    switch (chime) {
        case Chime::Ring:    wav = &ring_wav_;    break;
        case Chime::Accept:  wav = &accept_wav_;  break;
        case Chime::Decline: wav = &decline_wav_; break;
    }
    if (wav && !wav->empty()) {
        PlaySoundW(reinterpret_cast<LPCWSTR>(wav->data()),
                   nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
}

void SoundPlayer::stop() {
    PlaySoundW(nullptr, nullptr, 0);
}

std::vector<uint8_t> SoundPlayer::build_chime_wav(double duration_sec,
                                                  double volume,
                                                  const std::vector<BellNote>& notes) {
    constexpr uint32_t kRate = 44100;
    constexpr double kPi2 = 6.28318530717958647692;
    const uint32_t num_samples = static_cast<uint32_t>(kRate * duration_sec);
    const uint32_t data_bytes = num_samples * sizeof(int16_t);
    const uint32_t riff_size = 36 + data_bytes;

    std::vector<uint8_t> wav(44 + data_bytes);
    auto write_u16 = [&](size_t off, uint16_t v) { std::memcpy(&wav[off], &v, 2); };
    auto write_u32 = [&](size_t off, uint32_t v) { std::memcpy(&wav[off], &v, 4); };

    std::memcpy(&wav[0],  "RIFF", 4);
    write_u32(4, riff_size);
    std::memcpy(&wav[8],  "WAVE", 4);
    std::memcpy(&wav[12], "fmt ", 4);
    write_u32(16, 16);        // PCM header size
    write_u16(20, 1);         // PCM
    write_u16(22, 1);         // Mono
    write_u32(24, kRate);
    write_u32(28, kRate * 2); // Byte rate
    write_u16(32, 2);         // Block align
    write_u16(34, 16);        // Bits per sample
    std::memcpy(&wav[36], "data", 4);
    write_u32(40, data_bytes);

    auto bell = [&](double t, double freq, double decay) -> double {
        if (t < 0.0) return 0.0;
        double env = (1.0 - std::exp(-t / 0.004)) * std::exp(-t / decay);
        double tone = 0.78 * std::sin(kPi2 * freq * t)
                    + 0.16 * std::sin(kPi2 * (2.0 * freq) * t)
                    + 0.06 * std::sin(kPi2 * (3.0 * freq) * t);
        return env * tone;
    };

    for (uint32_t i = 0; i < num_samples; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(kRate);
        double mix = 0.0;
        for (const auto& n : notes) {
            mix += bell(t - n.start_sec, n.freq_hz, n.decay_sec);
        }
        double sample = volume * mix;
        if (t > duration_sec - 0.02) {
            sample *= (duration_sec - t) / 0.02;
        }
        if (sample > 0.95) sample = 0.95;
        if (sample < -0.95) sample = -0.95;
        int16_t pcm = static_cast<int16_t>(sample * 32767.0);
        std::memcpy(&wav[44 + i * 2], &pcm, 2);
    }
    return wav;
}

} // namespace doorbell::host
