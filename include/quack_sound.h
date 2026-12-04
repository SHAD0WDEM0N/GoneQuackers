// Original procedural duck call: a falling reed buzz, nasal formants and a
// little breath noise. Generated once, with no game audio or external samples.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dq {
inline std::vector<float> make_quack(int sample_rate = 48000) {
    constexpr double pi = 3.14159265358979323846;
    constexpr double duration = 0.39;
    std::vector<float> result(static_cast<size_t>(duration * sample_rate));
    uint32_t noise = 0x71756163;
    double phase = 0, breath = 0;
    float peak = 0;
    for (size_t i = 0; i < result.size(); ++i) {
        const double t = static_cast<double>(i) / sample_rate;
        const double u = t / duration;
        // A short upward catch opens the bill, followed by the characteristic fall.
        const double pitch = 460 - 210 * u + 65 * std::exp(-std::pow((t - .025) / .018, 2));
        phase += pitch / sample_rate;
        phase -= std::floor(phase);
        double reed = 0;
        for (int harmonic = 1; harmonic <= 18; ++harmonic) {
            const double frequency = harmonic * pitch;
            if (frequency > sample_rate * .45) break;
            const double formants = .12 +
                1.5 * std::exp(-std::pow((frequency - (1250 - 450*u)) / 340, 2)) +
                .9 * std::exp(-std::pow((frequency - (2450 - 600*u)) / 600, 2));
            reed += std::sin(2*pi*phase*harmonic) * formants / std::pow(harmonic, .72);
        }
        noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5;
        const double white = static_cast<double>(noise) / 2147483648.0 - 1;
        breath += .22 * (white - breath);
        const double attack = std::min(1.0, t / .012);
        const double tail = std::pow(std::max(0.0, 1-u), .65);
        const double rasp = .85 + .15 * std::sin(2*pi*73*t);
        result[i] = static_cast<float>((reed * rasp + .13*breath) * attack * tail);
        peak = std::max(peak, std::abs(result[i]));
    }
    if (peak > 0) for (auto& sample : result) sample *= .42f / peak;
    // Ease the final few milliseconds to zero even at unusually low rates.
    const size_t fade = std::min(result.size(), static_cast<size_t>(sample_rate * .008));
    for (size_t i = 0; i < fade; ++i) result[result.size()-1-i] *= static_cast<float>(i) / fade;
    return result;
}
}
