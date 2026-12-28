// What Ringo says and when. Only the choosing is in here, no natives, so lines_test can run it.
#pragma once
#include <deque>
#include <random>

namespace lines {

enum When { kOn = 1, kOff = 2, kTurn = 4, kWeak = 8, kFight = 16, kAgain = 32,  // the watch goes on, comes off, a turn: any, nearly dead, in a fight, soon after the last
            kLast = 64 };  // said when it is over, not while it turns

struct Line {
    const char* file;      // assets/lines/<file>.wav, resource kFirst + its place in the list
    const char* english;
    const char* japanese;
    int when;
    int often;             // the short ones more than the long ones
};
constexpr int kFirst = 130;
int count();
const Line& get(int line);
int find(const char* file);  // -1: no such line

class Picker {
public:
    explicit Picker(unsigned seed) : dice_(seed) {}
    int pick(When when);   // -1: nothing this time

private:
    std::minstd_rand dice_;
    std::deque<int> said_;
    int quiet_ = 0;
    bool met_ = false;
};

}  // namespace lines
