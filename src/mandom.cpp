#include "mandom.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace mandom {

namespace {
constexpr double kSpinUp = 0.35;   // seconds from standing still to full speed
constexpr double kSlowDown = 0.30; // and the other way, before the end
constexpr double kSlowest = 0.35;  // or the last bit would take for ever
constexpr double kSnap = 0.13;     // the hand's way from one mark to the next
constexpr double kLinger = 0.7;    // how long the watch stays after it is over
constexpr double kSaid = 0.60;     // his line. 0.3 was right in the middle of the hit
constexpr double kNamed = 0.90;    // there is more time the first time
constexpr double kAfter = 0.35;    // or this long after the end
constexpr double kSpare = 0.3;     // a line that ends closer to the end than this waits for it
constexpr double kRush = 0.60;     // the whoosh starts this long before the end

double smooth(double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); }
}  // namespace

void Turn::begin(double clock, double oldest, const Rules& rules) {
    rules_ = rules;
    step_ = Step::Stop;
    cursor_ = start_ = clock;
    goal_ = std::max(oldest, clock - rules.seconds);
    speed_ = since_ = back_ = 0;
    over_ = ticked_ = 99;
    second_ = static_cast<int>(std::ceil(start_ - goal_ - 1e-6));
    wound_ = rushed_ = named_ = speaks_ = owed_ = false;
    turns_++;
    heard_ = {audio::Voice::Crown, audio::Voice::Hit};
}

bool Turn::step(double dt, bool on) {
    if (step_ == Step::Rest) return false;
    since_ += dt, ticked_ += dt;
    if (!on) return arrive(), false;
    // The first time it gets its name, after that there is a line of its own for the moment.
    if (!named_ && since_ >= (turns_ == 1 ? kNamed : kSaid)) {
        named_ = true;
        if (turns_ == 1) heard_.push_back(audio::Voice::Name);
        else if (rules_.line > 0) (rules_.last || rules_.line + kSpare > lasts() ? owed_ : speaks_) = true;
    }
    if (step_ == Step::Stop) {
        if (!wound_ && since_ >= freeze() - rules_.freeze * 0.6) wound_ = true, heard_.push_back(audio::Voice::Wind);
        if (since_ < freeze()) return true;
        step_ = Step::Back;
        dt = std::min(since_ - freeze(), 0.1);
    }
    back_ += dt;
    const double left = cursor_ - goal_, top = rules_.speed, brake = top / kSlowDown;
    speed_ = std::min(top * smooth(back_ / kSpinUp), std::sqrt(2 * brake * std::max(left, 0.0)));
    speed_ = std::max(speed_, std::min(kSlowest, top));
    cursor_ = std::max(cursor_ - speed_ * dt, goal_);
    const double now = cursor_ - goal_;
    // Slowing down takes its time too, and the whoosh has to end with it.
    const double slowing = top * top / (2 * brake), toGo = std::max(now - slowing, 0.0) / top + (top - std::min(kSlowest, top) / 2) / brake;
    if (!rushed_ && toGo < kRush) rushed_ = true, heard_.push_back(audio::Voice::Rush);
    const int second = static_cast<int>(std::ceil(now - 1e-6));
    if (second < second_) {
        second_ = second, ticked_ = 0;
        if (second > 0) heard_.push_back(second % 2 ? audio::Voice::Tick : audio::Voice::Tock);
    }
    if (now > 1e-9) return true;
    cursor_ = goal_;
    arrive();
    return false;
}

void Turn::arrive() {
    step_ = Step::Rest;
    speed_ = over_ = 0;
    heard_.push_back(audio::Voice::Arrive);
    if (turns_ == 1 || (!named_ && rules_.line > 0)) owed_ = true;
}

double Turn::lasts() const {
    const double top = rules_.speed, brake = top / kSlowDown, slowing = top * top / (2 * brake);
    return std::max(freeze() - since_, 0.0) + kSpinUp / 2 + std::max(cursor_ - goal_ - slowing, 0.0) / top + top / brake;
}

void Turn::rest(double dt) {
    if (over_ < 90) over_ += dt, since_ += dt, ticked_ += dt;
    if (!owed_ || over_ < kAfter) return;
    owed_ = false;
    if (turns_ == 1) heard_.push_back(audio::Voice::Regard);
    else speaks_ = true;
}

void Turn::drop() {
    step_ = Step::Rest;
    speed_ = 0, over_ = 99;
    heard_.clear();
    speaks_ = owed_ = false;
}

std::vector<audio::Voice> Turn::heard() { return std::exchange(heard_, {}); }

// Where the hand is: on a mark, or on its way to the next, a little too far and back.
double Turn::shown() const {
    const double from = start_ - goal_, here = second_, before = std::min(here + 1, from);
    if (ticked_ >= kSnap) return std::min(here, from);
    const double u = ticked_ / kSnap, k = 1 - std::pow(1 - u, 3) * std::cos(u * 7);
    return before + (here - before) * k;
}

Look Turn::look() const {
    Look l;
    l.turns = turns_;
    l.left = step_ == Step::Rest ? static_cast<float>(1 - smooth(over_ / kLinger)) : 1.0f;
    if (l.left <= 0) return l;
    l.on = true;
    l.since = static_cast<float>(since_);
    l.from = static_cast<float>(start_ - goal_);
    l.hand = static_cast<float>(shown());
    const double in = std::clamp((since_ - 0.10) / 0.28, 0.0, 1.0);
    l.solid = static_cast<float>(smooth(in)) * l.left;
    l.grown = static_cast<float>(1 - 0.35 * std::pow(1 - in, 3) * std::cos(in * 6) + (1 - l.left) * 0.10);
    l.tick = static_cast<float>(std::exp(-ticked_ * 9));
    l.hit = since_ < 0.07 ? 1.0f : static_cast<float>(1 - smooth((since_ - 0.07) / 0.13));
    const double fast = rules_.speed > 0 ? speed_ / rules_.speed : 0;
    l.lines = static_cast<float>(step_ == Step::Rest ? 0.5 * l.left * l.left : step_ == Step::Stop ? 1 - 0.55 * smooth(since_ / 0.5) : 0.45 + 0.5 * fast);
    const bool stopped = step_ == Step::Stop;
    l.page = turns_ == 1 && rules_.intro > 0;
    l.back = static_cast<float>(stopped ? 0 : smooth(back_ / 0.22));
    l.gone = static_cast<float>(stopped ? 0 : back_ + (step_ == Step::Rest ? over_ : 0));
    l.pull = static_cast<float>(fast);
    l.arms = static_cast<float>(smooth(since_ / 0.22) * (stopped ? 1 : 1 - smooth(back_ / 0.30)));
    l.flash = step_ == Step::Rest ? static_cast<float>(std::exp(-over_ * 8)) : 0;
    return l;
}

}  // namespace mandom
