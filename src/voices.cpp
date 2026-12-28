// The watch's sounds, worked out once when the plugin loads. Nothing recorded: clicks are noise and a few ringing tones.
#include "audio.h"

#include <algorithm>
#include <cmath>

namespace audio {

namespace {
constexpr float kRate = 48000, kTurn = 6.2831853f;

struct Noise {
    uint32_t n = 0x1234567;
    float next() { n ^= n << 13, n ^= n >> 17, n ^= n << 5; return static_cast<float>(n) / 2147483648.0f - 1; }
};

struct Sound {
    std::vector<float> v;
    Noise noise;
    explicit Sound(float seconds) : v(static_cast<size_t>(seconds * kRate)) {}

    // A tone that starts at once and dies away: FALL seconds down to a third.
    void ring(float at, float hz, float level, float fall, float bend = 0) {
        double phase = 0;
        for (size_t i = static_cast<size_t>(at * kRate); i < v.size(); i++) {
            const float t = i / kRate - at, e = std::exp(-t / fall);
            if (e < 1e-4f) break;
            phase += (hz + bend * std::exp(-t / 0.045f)) / kRate;
            v[i] += level * e * std::min(t * 4000, 1.0f) * std::sin(kTurn * static_cast<float>(phase - std::floor(phase)));
        }
    }
    // Noise between two frequencies.
    void burst(float at, float low, float high, float level, float fall) {
        float slow = 0, fast = 0;
        const float a = 1 - std::exp(-kTurn * low / kRate), b = 1 - std::exp(-kTurn * high / kRate);
        for (size_t i = static_cast<size_t>(at * kRate); i < v.size(); i++) {
            const float e = std::exp(-(i / kRate - at) / fall);
            if (e < 1e-4f) break;
            const float n = noise.next();
            slow += (n - slow) * a, fast += (n - fast) * b;
            v[i] += level * e * (fast - slow);
        }
    }
    // Small metal on small metal.
    void click(float at, float level, float pitch) {
        burst(at, 1800, 12000, level * 0.9f, 0.0016f);
        ring(at, 3150 * pitch, level * 0.40f, 0.0060f), ring(at, 4720 * pitch, level * 0.28f, 0.0042f);
        ring(at, 7380 * pitch, level * 0.16f, 0.0030f), ring(at, 960 * pitch, level * 0.30f, 0.0110f);
    }
    std::vector<float> done(float peak) {
        float most = 1e-6f;
        for (const float x : v) most = std::max(most, std::fabs(x));
        const size_t tail = std::min<size_t>(v.size(), 480);
        for (float& x : v) x *= peak / most;
        for (size_t i = 0; i < tail; i++) v[v.size() - 1 - i] *= static_cast<float>(i) / tail;
        return std::move(v);
    }
};
}  // namespace

std::vector<float> make(Voice voice) {
    switch (voice) {
        case Voice::Crown: {  // pulled out: two clicks, the second one deeper
            Sound s(0.16f);
            s.click(0, 0.7f, 1.15f), s.click(0.042f, 1, 0.86f);
            return s.done(0.60f);
        }
        case Voice::Wind: {  // the ratchet, faster and faster
            Sound s(0.42f);
            float at = 0, step = 0.052f;
            for (int i = 0; i < 11; i++, at += step, step *= 0.92f) s.click(at, 0.45f + 0.05f * i, 1.02f + 0.022f * i);
            return s.done(0.30f);
        }
        case Voice::Hit: {
            Sound s(1.1f);
            s.ring(0, 41, 1, 0.30f, 95), s.ring(0, 62, 0.35f, 0.20f, 60);
            s.burst(0, 60, 900, 0.9f, 0.045f), s.burst(0, 900, 6000, 0.16f, 0.11f);
            return s.done(0.80f);
        }
        case Voice::Tick: {
            Sound s(0.12f);
            s.click(0, 1, 1), s.click(0.0085f, 0.25f, 1.3f);
            return s.done(0.55f);
        }
        case Voice::Tock: {
            Sound s(0.12f);
            s.click(0, 1, 0.78f), s.click(0.0085f, 0.25f, 1.05f);
            return s.done(0.55f);
        }
        case Voice::Rush: {  // air sucked in, cut off by the last click
            Sound s(0.45f);
            float slow = 0, fast = 0, soft = 0;
            for (size_t i = 0; i < s.v.size(); i++) {
                const float u = static_cast<float>(i) / s.v.size(), high = 350 * std::pow(11.0f, u), low = high * 0.35f, n = s.noise.next();
                slow += (n - slow) * (1 - std::exp(-kTurn * low / kRate)), fast += (n - fast) * (1 - std::exp(-kTurn * high / kRate));
                soft += (fast - slow - soft) * (1 - std::exp(-kTurn * high * 1.5f / kRate));
                s.v[i] = soft * u * u * u * std::min((1 - u) * 60, 1.0f);
            }
            return s.done(0.42f);
        }
        case Voice::Arrive: {  // pushed back in, and the glass rings
            Sound s(1.6f);
            s.click(0, 1, 0.70f), s.click(0.012f, 0.6f, 0.92f);
            s.ring(0, 48, 0.65f, 0.16f, 70), s.burst(0, 80, 1400, 0.5f, 0.030f);
            const float partials[] = {1318.5f, 1979, 2793.8f, 4186, 5274};
            for (int i = 0; i < 5; i++) s.ring(0.004f, partials[i] * (1 + 0.0007f * i), 0.085f / (1 + i * 0.7f), 0.42f / (1 + i * 0.45f));
            return s.done(0.70f);
        }
        case Voice::Dull: {  // nothing to turn back
            Sound s(0.10f);
            s.burst(0, 150, 1100, 1, 0.006f), s.ring(0, 340, 0.4f, 0.014f);
            return s.done(0.40f);
        }
    }
    return {};
}

}  // namespace audio
