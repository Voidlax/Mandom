// Offline unit test for the audio reverse ring buffer (audio.cpp).
#include "audio.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) ((x) ? void() : (printf("FAILED line %d: %s\n", __LINE__, #x), exit(1)))

extern "C" uint32_t getGameVersion() { return 0; }
extern "C" void* getGameImage(size_t*) { return nullptr; }
extern "C" int hookInstall(HMODULE, void*, void*, void**, const void*, int) { return 0; }

int main() {
    audio::RingBuffer rb;
    rb.init(1000, 2, 1.0);  // 1000 frames capacity, stereo
    // Push 800 frames with distinct L/R ramps (L = frame index, R = -frame index).
    std::vector<float> in(800 * 2);
    for (int f = 0; f < 800; f++) {
        in[f * 2 + 0] = static_cast<float>(f);
        in[f * 2 + 1] = -static_cast<float>(f);
    }
    rb.pushFloat(in.data(), 800);
    CHECK(std::fabs(rb.recordedSeconds() - 0.8) < 0.001);

    // Rewind 500 frames: frame 799 -> 300 in reverse order (past the 256-frame fade-in, exact values match).
    rb.startRewind();
    std::vector<float> out(500 * 2, 0.0f);
    const uint32_t got = rb.pullReversedFloat(out.data(), 500);
    CHECK(got == 500);
    // First frame has fade-in gain 0; frame 300 of pull corresponds to original frame 499 (gain 1.0, well above tail fade).
    CHECK(std::fabs(out[0]) < 1e-4f);
    CHECK(std::fabs(out[300 * 2 + 0] - 499.0f) < 0.01f);
    CHECK(std::fabs(out[300 * 2 + 1] + 499.0f) < 0.01f);

    // Stop rewind: undone future (frames 300..799) must be discarded, leaving 300 frames recorded (0.3 s).
    rb.stopRewind();
    CHECK(std::fabs(rb.recordedSeconds() - 0.3) < 0.001);
    CHECK(rb.resumeFadeLeft() == 256);

    // Resume fade smoothly ramps 0 -> 1 over 256 frames.
    std::vector<float> live(300 * 2, 1.0f);
    rb.applyResumeFade(live.data(), 300);
    CHECK(live[0] < 0.01f && live[256 * 2] > 0.99f && rb.resumeFadeLeft() == 0);

    // Overflow past capacity (push 1500 frames into 1000-frame ring) wraps cleanly and keeps the newest 1000 frames.
    rb.clear();
    std::vector<float> big(1500 * 2);
    for (int f = 0; f < 1500; f++) big[f * 2] = static_cast<float>(f), big[f * 2 + 1] = 1.0f;
    rb.pushFloat(big.data(), 1500);
    CHECK(std::fabs(rb.recordedSeconds() - 1.0) < 0.001);
    rb.startRewind();
    std::vector<float> tail(400 * 2);
    CHECK(rb.pullReversedFloat(tail.data(), 400) == 400);
    // Frame 300 of pull = original frame 1499 - 300 = 1199.
    CHECK(std::fabs(tail[300 * 2] - 1199.0f) < 0.01f);

    // Standing still is silent and stays where it is; then faster than it was recorded, and it lands where the world did.
    audio::RingBuffer slow;
    slow.init(48000, 1, 4);
    std::vector<float> wave(48000 * 3);
    for (size_t i = 0; i < wave.size(); i++) wave[i] = std::sin(i * 0.02f) * 0.5f;
    slow.pushFloat(wave.data(), static_cast<uint32_t>(wave.size()));
    CHECK(slow.last(0) == wave.back());
    slow.startRewind(0);
    std::vector<float> block(4800, 1.0f);
    CHECK(slow.pullReversedFloat(block.data(), 4800) == 0 && block[0] == 0 && block[4799] == 0);
    slow.setSpeed(1.5f);
    float jump = 0, before = 0, most = 0;
    for (int b = 0; b < 10; b++) {
        slow.pullReversedFloat(block.data(), 4800);
        for (const float v : block) jump = std::max(jump, std::fabs(v - before)), most = std::max(most, std::fabs(v)), before = v;
    }
    CHECK(jump < 0.02f && most > 0.45f && most < 0.51f);  // no click anywhere: the wave itself moves 0.015 a sample at that speed
    slow.stopRewind(1.25);
    CHECK(std::fabs(slow.recordedSeconds() - 1.75) < 1e-4);
    slow.startRewind();
    slow.stopRewind(99);
    CHECK(slow.recordedSeconds() == 0);

    // The watch's sounds: there, not too loud, no click at the end, the same every time.
    for (int i = 0; i < audio::kMade; i++) {
        const std::vector<float> v = audio::make(static_cast<audio::Voice>(i));
        float peak = 0, sum = 0;
        for (const float x : v) CHECK(std::isfinite(x)), peak = std::max(peak, std::fabs(x)), sum += x;
        CHECK(v.size() > 4000 && peak > 0.25f && peak < 0.85f && std::fabs(sum / v.size()) < 0.02f && std::fabs(v.back()) < 1e-3f);
        CHECK(v == audio::make(static_cast<audio::Voice>(i)));
    }

    // A sound file: what it says comes out, and only 48 kHz mono in 16 bit will do.
    std::vector<uint8_t> file{'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0, 0x80, 0xBB, 0, 0, 0, 0x77, 1, 0, 2, 0, 16, 0,
                              'L', 'I', 'S', 'T', 3, 0, 0, 0, 1, 2, 3, 0, 'd', 'a', 't', 'a', 4, 0, 0, 0, 0, 0x40, 0, 0x80};
    CHECK((audio::readWav(file) == std::vector<float>{0.5f, -1.0f}));
    file[52] = 200;  // says it is longer than it is
    CHECK(audio::readWav(file).size() == 2);
    file[22] = 2;
    CHECK(audio::readWav(file).empty() && audio::readWav({}).empty());

    // Two streams with the same channel numbers never share a place.
    std::atomic<void*> known[audio::kMaxStreams] = {};
    int s[audio::kMaxStreams + 1];
    CHECK(audio::streamSlot(known, &s[0]) == 0 && audio::streamSlot(known, &s[1]) == 1 && audio::streamSlot(known, &s[0]) == 0);
    CHECK(audio::streamSlot(known, &s[2]) == 2 && audio::streamSlot(known, &s[3]) == 3 && audio::streamSlot(known, &s[4]) == -1);

    puts("audio: ok");
    return 0;
}
