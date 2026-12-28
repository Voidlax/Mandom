// Reverses the game's live audio output during a rewind at the copy of each channel to Windows' spatial audio.
// Records a rolling 16-second PCM ring buffer on the audio render thread and plays it backwards while rewinding, at the
// speed the world goes back. The watch's own sounds are made here too and go on top, never into the recording.
#pragma once
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <vector>

namespace audio {

constexpr int kMaxStreams = 4;
// Which of the known streams this is, a new one taking the next free place; -1: no place left.
int streamSlot(std::atomic<void*> (&known)[kMaxStreams], void* stream);

// Pure PCM ring buffer exposed for offline unit testing (audio_test.cpp).
class RingBuffer {
public:
    void init(uint32_t sampleRate, uint32_t channels, double seconds = 16.0);
    void clear();
    void pushFloat(const float* samples, uint32_t frames);
    // SPEED: seconds of the past a second, 0 stands still and is silent. It glides to a new one, as a tape does.
    void startRewind(float speed = 1);
    void setSpeed(float speed) { goal_ = speed; }
    // Pulls up to FRAMES reversed frames into OUT (zero-fills once the recorded history runs out).
    // Returns how many non-silent history frames were produced.
    uint32_t pullReversedFloat(float* out, uint32_t frames);
    void stopRewind(double seconds = -1);  // how far the world went back, when it is known better than from here

    float last(uint32_t channel) const { return avail_ ? data_[static_cast<size_t>((writePos_ - 1) % capFrames_) * channels_ + channel] : 0; }
    bool ready() const { return rate_ != 0; }
    uint32_t sampleRate() const { return rate_; }
    uint32_t channels() const { return channels_; }
    double recordedSeconds() const { return rate_ ? static_cast<double>(avail_) / rate_ : 0.0; }
    uint32_t resumeFadeLeft() const { return resumeFade_; }
    void applyResumeFade(float* samples, uint32_t frames);

private:
    std::vector<float> data_;
    uint32_t rate_ = 0, channels_ = 0, capFrames_ = 0;
    uint64_t writePos_ = 0;
    double behind_ = 0;  // frames gone back
    float speed_ = 1, goal_ = 1;
    uint32_t avail_ = 0;
    uint32_t fadeInDone_ = 0, resumeFade_ = 0;
};

// The watch.
enum class Voice { Crown, Wind, Hit, Tick, Tock, Rush, Arrive, Dull, Name, Regard };
constexpr int kVoices = 10, kMade = 8;  // the ones after kMade are spoken: there is no making those
std::vector<float> make(Voice voice);  // mono at 48 kHz, the same every time
std::vector<float> readWav(const std::vector<uint8_t>& file);  // 16 bit mono at 48 kHz, empty for anything else
void play(Voice voice, float volume);
float seconds(int line);  // how long one of lines.cpp is, 0: there is none
float speak(int line, float volume);  // one of lines.cpp, instead of what is being said. Its length in seconds, 0: not said

struct Stats {
    int sampleRate = 0, channels = 0, bitsPerSample = 0;
    double secondsRecorded = 0;
    int callbacks = 0, streams = 0;
};

bool install(HMODULE module);
void startRewind(float speed = 1);
void setSpeed(float speed);
void stopRewind(double seconds = -1);
void clear();
Stats stats();

}  // namespace audio
