#include "sound_player.hpp"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace doorbell::host {

namespace {

#pragma pack(push, 1)
struct WavHeader {
    char     riff[4]       = {'R', 'I', 'F', 'F'};
    uint32_t riff_size     = 0;
    char     wave[4]       = {'W', 'A', 'V', 'E'};
    char     fmt[4]        = {'f', 'm', 't', ' '};
    uint32_t fmt_size      = 16;
    uint16_t audio_format  = 1;     // PCM
    uint16_t channels      = 1;     // Mono
    uint32_t sample_rate   = 44100;
    uint32_t byte_rate     = 44100 * 2;
    uint16_t block_align   = 2;
    uint16_t bits_per_samp = 16;
    char     data[4]       = {'d', 'a', 't', 'a'};
    uint32_t data_size     = 0;
};
#pragma pack(pop)

} // namespace

SoundPlayer::~SoundPlayer() { stop(); }

void SoundPlayer::init() {
    ring_wav_    = build_chime_wav(1.15, 0.30, {{0.00, 659.25, 0.28}, {0.34, 523.25, 0.34}});
    accept_wav_  = build_chime_wav(0.65, 0.28, {{0.00, 523.25, 0.16}, {0.11, 659.25, 0.18}, {0.22, 783.99, 0.28}});
    decline_wav_ = build_chime_wav(0.60, 0.28, {{0.00, 392.00, 0.18}, {0.16, 293.66, 0.26}});
}

void SoundPlayer::play(Chime chime) const {
    const auto& wav = (chime == Chime::Ring)   ? ring_wav_
                    : (chime == Chime::Accept) ? accept_wav_
                                               : decline_wav_;
    if (!wav.empty()) {
        PlaySoundW(reinterpret_cast<LPCWSTR>(wav.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
}

void SoundPlayer::stop() {
    PlaySoundW(nullptr, nullptr, 0);
}

std::vector<uint8_t> SoundPlayer::build_chime_wav(double duration_sec,
                                                  double volume,
                                                  const std::vector<BellNote>& notes) {
    constexpr double kPi2 = 6.28318530717958647692;
    WavHeader hdr{};
    const uint32_t count = static_cast<uint32_t>(hdr.sample_rate * duration_sec);
    hdr.data_size = count * sizeof(int16_t);
    hdr.riff_size = 36 + hdr.data_size;

    std::vector<uint8_t> wav(sizeof(WavHeader) + hdr.data_size);
    std::memcpy(wav.data(), &hdr, sizeof(WavHeader));

    auto* pcm = reinterpret_cast<int16_t*>(wav.data() + sizeof(WavHeader));
    for (uint32_t i = 0; i < count; ++i) {
        double t = static_cast<double>(i) / hdr.sample_rate;
        double mix = 0.0;
        for (const auto& n : notes) {
            double dt = t - n.start_sec;
            if (dt < 0.0) continue;
            double env = (1.0 - std::exp(-dt / 0.004)) * std::exp(-dt / n.decay_sec);
            mix += env * (0.78 * std::sin(kPi2 * n.freq_hz * dt)
                        + 0.16 * std::sin(kPi2 * 2.0 * n.freq_hz * dt)
                        + 0.06 * std::sin(kPi2 * 3.0 * n.freq_hz * dt));
        }
        double sample = volume * mix * std::min(1.0, (duration_sec - t) / 0.02);
        pcm[i] = static_cast<int16_t>(std::clamp(sample, -0.95, 0.95) * 32767.0);
    }
    return wav;
}

} // namespace doorbell::host
