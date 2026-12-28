// The watch's counting: always six seconds, never more, and as often as you like.
#include "mandom.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) ((x) ? void() : (printf("FAILED line %d: %s\n", __LINE__, #x), exit(1)))

using audio::Voice;

struct Run { double took = 0, back = 0; int ticks = 0, crowns = 0, arrivals = 0, rushes = 0; float fastest = 0; };

static Run turn(mandom::Turn& t, double clock, double oldest, const mandom::Rules& rules, double dt) {
    Run r;
    t.begin(clock, oldest, rules);
    double last = clock;
    for (bool more = true; more;) {
        more = t.step(dt);
        r.took += dt;
        CHECK(t.cursor() <= last + 1e-12 && t.cursor() >= t.goal());  // only ever back
        last = t.cursor();
        r.fastest = std::max(r.fastest, t.speed());
        const mandom::Look l = t.look();
        CHECK(l.on && std::isfinite(l.hand) && l.hand > -0.5f && l.hand < l.from + 0.01f);
        for (const Voice v : t.heard()) {
            r.ticks += v == Voice::Tick || v == Voice::Tock, r.crowns += v == Voice::Crown;
            r.arrivals += v == Voice::Arrive, r.rushes += v == Voice::Rush;
        }
        CHECK(r.took < 60);
    }
    r.back = clock - t.cursor();
    return r;
}

int main() {
    mandom::Turn t;
    CHECK(!t.look().on && !t.step(0.03));
    const mandom::Rules rules;
    for (const double dt : {1 / 144.0, 1 / 30.0, 0.1}) {
        const Run r = turn(t, 100, 85, rules, dt);
        CHECK(std::fabs(r.back - 6) < 1e-9);
        CHECK(r.ticks == 5 && r.crowns == 1 && r.arrivals == 1 && r.rushes == 1);
        CHECK(r.fastest <= 1.5f + 1e-4f && r.took > 4.5 && r.took < 6);
    }
    // The first time it is stopped for longer, and says what it is. Not again.
    mandom::Turn first;
    const mandom::Rules shown{6, 0.6, 1.5, 2.8, 2};
    for (int i = 0; i < 5; i++) {
        first.begin(100, 85, shown);
        int said = 0, stood = 0, spoke = 0;
        while (first.step(1 / 30.0)) {
            stood += first.now() == mandom::Step::Stop;
            const mandom::Look l = first.look();
            CHECK(l.page == !i && l.arms >= 0 && l.arms <= 1 && l.back >= 0 && l.back <= 1 && (l.back == 0 || l.gone > 0));
            for (const Voice v : first.heard()) said += v == Voice::Name;
            spoke += first.speaks();
        }
        first.heard();
        for (int k = 0; k < 15; k++) first.rest(1 / 30.0), spoke += 10 * first.speaks();
        CHECK(said == !i && spoke == !!i && std::abs(stood - (i ? 17 : 101)) < 3);
        int last = 0;
        for (const Voice v : first.heard()) last += v == Voice::Regard;
        CHECK(last == !i);
    }
    // What he says ends before it does, or waits for the end. Said once, and not at all when there is nothing to say.
    for (const double line : {0.0, 0.7, 2.0, 3.85, 4.3, 5.65})
        for (const bool late : {false, true}) {
            first.begin(100, 85, {6, 0.6, 1.5, 0, line, late});
            double at = 0, said = -1, end = 0;
            int times = 0;
            for (; at < 8; at += 0.01) {
                if (first.now() != mandom::Step::Rest) first.step(0.01), end = at;
                else first.rest(0.01);
                if (first.speaks()) said = at, times++;
            }
            CHECK(times == (line > 0));
            if (line > 0) CHECK(late || line > 4 ? said > end + 0.3 && said < end + 0.4 : said > 0.55 && said < 0.65 && said + line < end);
        }
    // Over: the hand at sixty, everything gone soon after.
    for (int i = 0; i < 6; i++) t.rest(1 / 30.0);
    CHECK(t.look().on && std::fabs(t.look().hand) < 0.01f);
    for (int i = 0; i < 30; i++) t.rest(1 / 30.0);
    CHECK(!t.look().on && t.now() == mandom::Step::Rest);
    // Nothing moves while it is stopped.
    t.begin(50, 0, rules);
    for (int i = 0; i < 17; i++) CHECK(t.step(1 / 30.0) && t.cursor() == 50 && t.speed() == 0);
    t.drop();
    CHECK(!t.look().on && t.heard().empty());
    // Again and again: six more each time, until there is no more of it.
    double clock = 100;
    for (int i = 0; i < 2; i++) CHECK(std::fabs(turn(t, clock, 85, rules, 1 / 30.0).back - 6) < 1e-9), clock = t.cursor();
    CHECK(std::fabs(turn(t, clock, 85, rules, 1 / 30.0).back - 3) < 1e-9);
    // Two and a half seconds is all there is: the hand starts there.
    t.begin(10, 7.5, rules);
    CHECK(std::fabs(t.look().hand - 2.5f) < 1e-4f && std::fabs(t.look().from - 2.5f) < 1e-4f);
    // Let go early.
    t.begin(20, 0, rules);
    for (int i = 0; i < 60; i++) CHECK(t.step(1 / 30.0));
    CHECK(!t.step(1 / 30.0, false) && t.cursor() > 14.1 && t.cursor() < 19.9);
    // No stop at all, slow, long.
    const Run slow = turn(t, 100, 80, {15, 0, 0.5}, 1 / 30.0);
    CHECK(std::fabs(slow.back - 15) < 1e-9 && slow.ticks == 14 && slow.took > 29);
    puts("mandom: ok");
    return 0;
}
