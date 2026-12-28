#include "main.h"

#include "assets.h"
#include "audio.h"
#include "lines.h"

#include <intrin.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

namespace audio {

namespace {

// Build 1.0.2.1 spatial audio output channel copy (called per output channel inside 0x43ADF30 just before
// ISpatialAudioObjectRenderStream::EndUpdatingAudioObjects): copies `byteCount` bytes (float32 mono) for `channel`
// into the ISpatialAudioObject output buffer. Works identically for stereo, 5.1, 7.1/8ch, Spatial Audio and VODKA fallback.
constexpr size_t kCopyChannel = 0x5267620;
constexpr size_t kOutputCalls[] = {0x43AE06C, 0x43AE4BE};  // where the two loops over the output channels call it from
constexpr char kCopyPrologue[] = "\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xec\x58";
constexpr uint32_t kSampleRate = 48000;
constexpr uint32_t kMaxChannels = 12;
constexpr double kRingSeconds = 16.0;
constexpr uint32_t kFadeFrames = 256;  // ~5.3 ms at 48 kHz: smooths rewind entry/exit without clicks

struct SpinLock {
    std::atomic_flag flag = ATOMIC_FLAG_INIT;
    void lock() { while (flag.test_and_set(std::memory_order_acquire)) YieldProcessor(); }
    void unlock() { flag.clear(std::memory_order_release); }
};

using CopyChannelFn = void (*)(void*, float*, uint32_t, uint32_t);

CopyChannelFn g_copyChannel = nullptr;
uintptr_t g_game = 0;
// The game plays several streams at once, each with its own channel 0, 1...: a ring for every channel of every stream.
struct Track {
    SpinLock lock;
    RingBuffer ring;
    bool turned = false;  // the rewind has reached this one
    float drop = 0;       // where the sound was cut, on its way to 0: cut dead it clicks
};
Track g_tracks[kMaxStreams][kMaxChannels];
std::atomic<void*> g_streams[kMaxStreams] = {};
std::atomic<bool> g_rewinding{false};
std::atomic<uint32_t> g_seenChannels{0};
std::atomic<int> g_callbacks{0};

// The watch's sounds: channel 0 of the stream that carries the game's output mixes them, channel 1 takes the same.
constexpr uint32_t kMostBlock = 4096;
struct Playing { const std::vector<float>* sound = nullptr; size_t at = 0; float volume = 0; bool spoken = false, ending = false; float low = 1; };  // low: what is left of it under his voice
constexpr float kLetGo = 1.0f / 1920;  // 40 ms from full to nothing when a line is cut
// Everything makes room while he talks: the hit alone is 8 dB over him.
constexpr float kDown = 1.0f / 3840, kUp = 1.0f / 16800;  // 80 ms, and 350 ms back
constexpr float kGameLow = 0.65f, kBackLow = 0.45f;       // the game itself, and when it plays backwards
SpinLock g_voiceLock;  // these
float g_under = 0, g_gameLow = kGameLow, g_room[kMostBlock];
Playing g_playing[12];
float g_block[kMostBlock];
uint32_t g_blockFrames = 0;
int g_voiceStream = -1;
std::vector<float> g_voices[kVoices], g_lines[64];
struct Heard { std::atomic<ULONGLONG> at{0}; std::atomic<uint32_t> channels{0}; std::atomic<float> loud{0}; };
Heard g_heard[kMaxStreams];

// Most channels, then the loudest: the others are menus, the phone and the like.
int mainStream() {
    int best = -1;
    const ULONGLONG t = GetTickCount64();
    for (int i = 0; i < kMaxStreams; i++) {
        if (!g_heard[i].at || t - g_heard[i].at > 500) continue;
        if (best < 0 || g_heard[i].channels > g_heard[best].channels || (g_heard[i].channels == g_heard[best].channels && g_heard[i].loud > g_heard[best].loud)) best = i;
    }
    return best;
}

// As it is up to 0.7, then bending over instead of being cut off at 1.
float soft(float x) {
    const float a = std::fabs(x);
    return a <= 0.7f ? x : std::copysign(0.7f + 0.3f * std::tanh((a - 0.7f) / 0.3f), x);
}

void mixVoices(int stream, uint32_t channel, float* out, uint32_t frames) {
    if (frames > kMostBlock) return;
    std::lock_guard<SpinLock> lock(g_voiceLock);
    if (stream != g_voiceStream) return;
    if (!channel) {
        bool talks = false, any = g_under > 0;
        for (const Playing& p : g_playing) any |= p.sound != nullptr, talks |= p.sound && p.spoken && !p.ending;
        g_blockFrames = any ? frames : 0;
        if (any) memset(g_block, 0, frames * sizeof(float));
        const float low = g_rewinding.load(std::memory_order_relaxed) ? kBackLow : kGameLow;
        static float under[kMostBlock];
        for (uint32_t i = 0; i < g_blockFrames; i++) {
            under[i] = g_under = talks ? std::min(g_under + kDown, 1.0f) : std::max(g_under - kUp, 0.0f);
            g_gameLow += (low - g_gameLow) * 0.0005f;
            g_room[i] = 1 + (g_gameLow - 1) * g_under;
        }
        for (Playing& p : g_playing) {
            if (!p.sound) continue;
            const size_t n = std::min<size_t>(frames, p.sound->size() - p.at);
            for (size_t i = 0; i < n; i++) {
                if (p.ending) p.volume = std::max(p.volume - kLetGo, 0.0f);
                g_block[i] += (*p.sound)[p.at + i] * p.volume * (1 + (p.low - 1) * under[i]);
            }
            if ((p.at += n) >= p.sound->size() || p.volume <= 0) p.sound = nullptr;
        }
    }
    for (uint32_t i = 0; i < std::min(frames, g_blockFrames); i++) out[i] = channel > 1 ? out[i] * g_room[i] : soft(out[i] * g_room[i] + g_block[i]);
}

template <class F>
void eachTrack(F f) {
    for (auto& stream : g_tracks)
        for (Track& t : stream) {
            t.lock.lock();
            f(t.ring);
            t.lock.unlock();
        }
}

void onCopyChannel(void* ring, float* outBuf, uint32_t byteCount, uint32_t channel) {
    const uintptr_t from = reinterpret_cast<uintptr_t>(_ReturnAddress()) - g_game;
    g_copyChannel(ring, outBuf, byteCount, channel);
    // The game copies sounds on their way INTO its mix with it too: reversed there, or kept with the output, they crackle.
    if (from != kOutputCalls[0] && from != kOutputCalls[1]) return;
    if (!outBuf || byteCount < 4 || (byteCount & 3u) != 0) return;
    const uint32_t frames = byteCount / 4;
    g_callbacks.fetch_add(1, std::memory_order_relaxed);
    const int stream = streamSlot(g_streams, ring);
    if (channel >= kMaxChannels || stream < 0) {
        if (g_rewinding.load(std::memory_order_acquire)) memset(outBuf, 0, byteCount);
        return;
    }
    uint32_t prev = g_seenChannels.load(std::memory_order_relaxed);
    while (channel + 1 > prev && !g_seenChannels.compare_exchange_weak(prev, channel + 1, std::memory_order_relaxed)) {}

    Heard& heard = g_heard[stream];
    heard.at = GetTickCount64();
    if (heard.channels <= channel) heard.channels = channel + 1;
    Track& t = g_tracks[stream][channel];
    t.lock.lock();
    if (!g_rewinding.load(std::memory_order_acquire)) {
        t.turned = false;
        if (!channel) {
            float most = 0;
            for (uint32_t i = 0; i < frames; i += 8) most = std::max(most, std::fabs(outBuf[i]));
            heard.loud = heard.loud * 0.98f + most * 0.02f;
        }
        if (!t.ring.ready()) t.ring.init(kSampleRate, 1, kRingSeconds);
        t.ring.pushFloat(outBuf, frames);
        if (t.ring.resumeFadeLeft() > 0) t.ring.applyResumeFade(outBuf, frames);
    } else {
        if (!t.turned) t.turned = true, t.drop = t.ring.ready() ? t.ring.last(0) : 0;
        t.ring.pullReversedFloat(outBuf, frames);
        for (uint32_t i = 0; i < frames && std::fabs(t.drop) > 1e-5f; i++) outBuf[i] += t.drop, t.drop *= 0.985f;
    }
    t.lock.unlock();
    mixVoices(stream, channel, outBuf, frames);
}

}  // namespace

int streamSlot(std::atomic<void*> (&known)[kMaxStreams], void* stream) {
    for (int i = 0; i < kMaxStreams; i++) {
        void* there = known[i].load(std::memory_order_acquire);
        if (there == stream || (!there && (known[i].compare_exchange_strong(there, stream) || there == stream))) return i;
    }
    return -1;
}

void RingBuffer::init(uint32_t sampleRate, uint32_t channels, double seconds) {
    rate_ = sampleRate;
    channels_ = channels;
    capFrames_ = static_cast<uint32_t>(std::max(1.0, seconds) * sampleRate);
    data_.assign(static_cast<size_t>(capFrames_) * channels_, 0.0f);
    clear();
}

void RingBuffer::clear() {
    writePos_ = 0, avail_ = 0;
    behind_ = 0;
    fadeInDone_ = resumeFade_ = 0;
}

void RingBuffer::pushFloat(const float* samples, uint32_t frames) {
    if (!capFrames_ || !channels_ || !frames) return;
    if (frames >= capFrames_) {
        const uint32_t skip = frames - capFrames_;
        memcpy(data_.data(), samples + static_cast<size_t>(skip) * channels_, static_cast<size_t>(capFrames_) * channels_ * sizeof(float));
        writePos_ = capFrames_;
        avail_ = capFrames_;
        return;
    }
    const uint32_t start = static_cast<uint32_t>(writePos_ % capFrames_);
    const uint32_t first = std::min(frames, capFrames_ - start);
    memcpy(data_.data() + static_cast<size_t>(start) * channels_, samples, static_cast<size_t>(first) * channels_ * sizeof(float));
    if (first < frames) {
        const uint32_t rest = frames - first;
        memcpy(data_.data(), samples + static_cast<size_t>(first) * channels_, static_cast<size_t>(rest) * channels_ * sizeof(float));
    }
    writePos_ += frames;
    avail_ = std::min(capFrames_, avail_ + frames);
}

void RingBuffer::startRewind(float speed) {
    behind_ = 0;
    speed_ = goal_ = speed;
    fadeInDone_ = 0;
    resumeFade_ = 0;
}

uint32_t RingBuffer::pullReversedFloat(float* out, uint32_t frames) {
    if (!capFrames_ || !channels_ || !frames) return 0;
    const float glide = 100.0f / rate_;  // about 10 ms
    // From the end of the recording: 1 is the last frame.
    const auto sample = [&](double back, uint32_t c) {
        back = std::clamp(back, 1.0, static_cast<double>(avail_));
        const uint32_t whole = static_cast<uint32_t>(back);
        const float part = static_cast<float>(back - whole);
        const float a = data_[static_cast<size_t>((writePos_ - whole) % capFrames_) * channels_ + c];
        if (part <= 0 || whole >= avail_) return a;
        return a + (data_[static_cast<size_t>((writePos_ - whole - 1) % capFrames_) * channels_ + c] - a) * part;
    };
    uint32_t produced = 0;
    for (uint32_t f = 0; f < frames; f++) {
        float* dst = out + static_cast<size_t>(f) * channels_;
        speed_ += (goal_ - speed_) * std::min(glide, 1.0f);
        if (std::fabs(goal_ - speed_) < 1e-4f) speed_ = goal_;
        if (speed_ <= 0 || behind_ + speed_ > avail_) {
            for (uint32_t c = 0; c < channels_; c++) dst[c] = 0.0f;
            continue;
        }
        behind_ += speed_;
        float gain = std::min(1.0f, speed_ * 4);  // too slow is only a rumble
        if (fadeInDone_ < kFadeFrames) gain = std::min(gain, static_cast<float>(fadeInDone_) / kFadeFrames);
        gain = std::min(gain, static_cast<float>(avail_ - behind_) / kFadeFrames);
        fadeInDone_++;
        // Faster than it was recorded: the mean of two, or what is too high to be heard folds back as hiss.
        const float two = std::clamp((speed_ - 1) * 2, 0.0f, 0.5f);
        for (uint32_t c = 0; c < channels_; c++) {
            float v = sample(behind_, c);
            if (two > 0) v += (sample(behind_ + speed_ / 2, c) - v) * two;
            dst[c] = v * gain;
        }
        produced++;
    }
    return produced;
}

void RingBuffer::stopRewind(double seconds) {
    // Discard the undone future from the audio timeline too, just like Timeline::cut().
    const uint32_t gone = static_cast<uint32_t>(std::min(seconds >= 0 ? seconds * rate_ + 0.5 : behind_, static_cast<double>(avail_)));
    writePos_ -= gone;
    avail_ -= gone;
    behind_ = 0;
    resumeFade_ = kFadeFrames;
}

void RingBuffer::applyResumeFade(float* samples, uint32_t frames) {
    if (!resumeFade_ || !channels_) return;
    for (uint32_t f = 0; f < frames && resumeFade_ > 0; f++) {
        const float gain = 1.0f - static_cast<float>(resumeFade_) / kFadeFrames;
        resumeFade_--;
        float* dst = samples + static_cast<size_t>(f) * channels_;
        for (uint32_t c = 0; c < channels_; c++) dst[c] *= gain;
    }
}

std::vector<float> readWav(const std::vector<uint8_t>& file) {
    const size_t size = file.size();
    if (size < 12 || memcmp(file.data(), "RIFF", 4) || memcmp(file.data() + 8, "WAVE", 4)) return {};
    bool good = false;
    for (size_t at = 12; at + 8 <= size;) {
        uint32_t length = 0;
        memcpy(&length, &file[at + 4], 4);
        const uint8_t* body = file.data() + at + 8;
        length = static_cast<uint32_t>(std::min<size_t>(length, size - at - 8));
        if (!memcmp(&file[at], "fmt ", 4) && length >= 16) {
            uint16_t kind, channels, bits;
            uint32_t rate;
            memcpy(&kind, body, 2), memcpy(&channels, body + 2, 2), memcpy(&rate, body + 4, 4), memcpy(&bits, body + 14, 2);
            good = kind == 1 && channels == 1 && rate == kSampleRate && bits == 16;
        }
        if (!memcmp(&file[at], "data", 4)) {
            if (!good) return {};
            std::vector<float> out(length / 2);
            for (size_t i = 0; i < out.size(); i++) {
                int16_t s;
                memcpy(&s, body + i * 2, 2);
                out[i] = s / 32768.0f;
            }
            return out;
        }
        at += 8 + static_cast<size_t>(length) + (length & 1);
    }
    return {};
}

bool install(HMODULE module) {
    size_t size = 0;
    if (getGameVersion() != 1794606036) return false;
    auto* game = static_cast<uint8_t*>(getGameImage(&size));
    if (!game || size <= kCopyChannel + 16) return false;
    g_game = reinterpret_cast<uintptr_t>(game);
    for (uint32_t c = 0; c < kMaxChannels; c++) {
        g_tracks[0][c].ring.init(kSampleRate, 1, kRingSeconds);
    }
    g_seenChannels.store(0, std::memory_order_relaxed);
    for (int i = 0; i < kVoices; i++) {
        g_voices[i] = readWav(assets::raw(assets::kSounds + i));
        if (g_voices[i].empty() && i < kMade) g_voices[i] = make(static_cast<Voice>(i));
    }
    for (int i = 0; i < std::min(lines::count(), 64); i++) g_lines[i] = readWav(assets::raw(lines::kFirst + i));
    return hookInstall(module, game + kCopyChannel, reinterpret_cast<void*>(&onCopyChannel),
                       reinterpret_cast<void**>(&g_copyChannel), kCopyPrologue, 12) > 0;
}

void startRewind(float speed) {
    if (!g_copyChannel) return;
    eachTrack([&](RingBuffer& r) { r.startRewind(speed); });
    g_rewinding.store(true, std::memory_order_release);
}

void setSpeed(float speed) {
    if (!g_copyChannel) return;
    eachTrack([&](RingBuffer& r) { r.setSpeed(speed); });
}

void stopRewind(double seconds) {
    if (!g_copyChannel) return;
    const bool was = g_rewinding.exchange(false, std::memory_order_acq_rel);
    if (!was) return;
    eachTrack([&](RingBuffer& r) { r.stopRewind(seconds); });
}

static bool start(const std::vector<float>& sound, float volume, bool spoken, bool hush, float low) {
    if (!g_copyChannel || sound.empty() || volume <= 0) return false;
    const int stream = mainStream();
    std::lock_guard<SpinLock> lock(g_voiceLock);
    if (stream >= 0) g_voiceStream = stream;
    if (hush)  // one line at a time, and none left over from the last turn
        for (Playing& p : g_playing) p.ending |= p.spoken;
    for (Playing& p : g_playing)
        if (!p.sound) return p = {&sound, 0, volume, spoken, false, low}, true;
    return false;
}

void play(Voice voice, float volume) {
    const bool spoken = static_cast<int>(voice) >= kMade;
    start(g_voices[static_cast<int>(voice)], volume, spoken, spoken || voice == Voice::Crown,
          spoken ? 1.0f : voice == Voice::Tick || voice == Voice::Tock ? 0.6f : 0.16f);
}

float seconds(int line) {
    return line < 0 || line >= std::min(lines::count(), 64) ? 0 : static_cast<float>(g_lines[line].size()) / kSampleRate;
}

float speak(int line, float volume) {
    const float length = seconds(line);
    return length > 0 && start(g_lines[line], volume, true, true, 1) ? length : 0;
}

void clear() {
    if (!g_copyChannel) return;
    eachTrack([](RingBuffer& r) { r.clear(); });
}

Stats stats() {
    Stats s{};
    s.sampleRate = static_cast<int>(kSampleRate);
    s.channels = static_cast<int>(g_seenChannels.load(std::memory_order_relaxed));
    s.bitsPerSample = 32;
    g_tracks[0][0].lock.lock();
    s.secondsRecorded = g_tracks[0][0].ring.recordedSeconds();
    g_tracks[0][0].lock.unlock();
    for (const auto& stream : g_streams) s.streams += stream.load() != nullptr;
    s.callbacks = g_callbacks.exchange(0);
    return s;
}

}  // namespace audio
