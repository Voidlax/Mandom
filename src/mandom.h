// The watch: one press stops everything, turns the last six seconds back and is over. Only the counting is in here, no
// natives, so mandom_test can run it. What it looks like is in effect.cpp, the words are in words.cpp.
#pragma once
#include "audio.h"

#include <utility>
#include <vector>

namespace mandom {

struct Rules { double seconds = 6, freeze = 0.6, speed = 1.5, intro = 0, line = 0; bool last = false; };
// intro: this much longer stopped the first time. line: how long what he says takes, 0 for nothing. last: it waits for the end
enum class Step { Rest, Stop, Back };

// What the watch shows in this frame.
struct Look {
    bool on = false;       // there is something of it to see
    float since = 0;       // seconds since the press
    float hand = 0, from = 0;  // seconds: where the hand is, where it started
    float solid = 0;       // the dial, 0 to 1
    float grown = 1;       // its size as it comes in
    float lines = 0, tick = 0, hit = 0, flash = 0;  // 0 to 1
    float left = 1;        // 1, then down to 0 once it is over
    int turns = 0;         // how many since the game started
    bool page = false;     // the first time, with everything that is said on it
    float back = 0;        // 0 stopped, 1 going back
    float gone = 0;        // seconds since it goes back
    float pull = 0;        // how fast, 0 to 1
    float arms = 0;        // the hand at the watch, 0 to 1
};

class Turn {
public:
    // CLOCK is now, OLDEST the first moment there is.
    void begin(double clock, double oldest, const Rules& rules);
    // A frame older. ON false: let go, it stops where it is. False in the frame it arrives.
    bool step(double dt, bool on = true);
    void rest(double dt);  // a frame older, nothing turning
    void drop();           // the player died in it, or changed

    Step now() const { return step_; }
    double cursor() const { return cursor_; }
    double goal() const { return goal_; }
    float speed() const { return static_cast<float>(speed_); }  // seconds of the past a second
    Look look() const;
    std::vector<audio::Voice> heard();  // since the last call
    bool speaks() { return std::exchange(speaks_, false); }  // time for a line, once in a turn

private:
    double shown() const;
    void arrive();

    Rules rules_;
    Step step_ = Step::Rest;
    double cursor_ = 0, goal_ = 0, start_ = 0, speed_ = 0;
    double freeze() const { return rules_.freeze + (turns_ == 1 ? rules_.intro : 0); }
    double lasts() const;  // seconds from now to the end
    double since_ = 0, back_ = 0, over_ = 99, ticked_ = 99;
    int second_ = 0, turns_ = 0;
    bool wound_ = false, rushed_ = false, named_ = false, speaks_ = false, owed_ = false;
    std::vector<audio::Voice> heard_;
};

}  // namespace mandom
