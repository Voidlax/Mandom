// What he says: never the same twice in a row, everything gets its turn, and only where it belongs.
#include "lines.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#define CHECK(x) ((x) ? void() : (printf("FAILED line %d: %s\n", __LINE__, #x), exit(1)))

int main(int argc, char** argv) {
    for (int i = 0; i < lines::count(); i++) {
        const lines::Line& l = lines::get(i);
        CHECK(*l.english && *l.japanese && l.when && l.often > 0);
        CHECK(!strstr(l.english, "\xE2\x80\x94"));
        if (argc < 2) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s.wav", argv[1], l.file);
        FILE* f = fopen(path, "rb");
        CHECK(f);
        fclose(f);
    }
    std::map<int, int> all;
    for (unsigned seed = 1; seed < 30; seed++) {
        lines::Picker p(seed);
        CHECK(p.pick(lines::kOn) == 0);
        for (const lines::When when : {lines::kTurn, lines::kFight, lines::kWeak, lines::kAgain, lines::kOn, lines::kOff}) {
            const char* last = "";
            int quiet = 0, silent = 0;
            for (int i = 0; i < 400; i++) {
                const int line = p.pick(when);
                if (line < 0) { CHECK(when != lines::kOn && when != lines::kOff && ++quiet <= 2); silent++; continue; }
                quiet = 0;
                CHECK(lines::get(line).when & when);
                CHECK(strcmp(last, lines::get(line).english));
                last = lines::get(line).english, all[line]++;
            }
            if (when == lines::kTurn) CHECK(silent > 60 && silent < 180);
        }
    }
    CHECK(static_cast<int>(all.size()) == lines::count());
    puts("lines: ok");
    return 0;
}
