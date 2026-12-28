#include "lines.h"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <vector>

namespace lines {

namespace {
constexpr Line kLines[] = {
    {"welcome", "Welcome... to the real man's world!", "ようこそ…『男の世界』へ…", kOn, 3},
    {"ahead", "The real man's world lies ahead.", "『男の世界』はこの先にある", kOn, 2},
    {"ringo", "My name is... Ringo Roadagain.", "名は…リンゴォ・ロードアゲイン", kOn, 2},
    {"quit", "You can give up if you want.", "やめるのは自由", kOff, 3},
    {"thanks", "Thank you so much.", "感謝いたします", kOff | kFight, 2},
    {"fine", "That's fine...", "それでもかまわない", kOff | kTurn, 2},
    {"right", "Right!", "よし", kTurn | kFight | kAgain, 3},
    {"amusing", "How amusing.", "おもしろいぞ", kTurn | kFight, 2},
    {"amusing2", "How amusing.", "おもしろいぞ", kAgain | kFight, 2},
    {"correct", "That's also correct.", "それも正しい", kTurn, 3},
    {"path", "There's your path. Take it.", "それが進むべき道", kTurn | kLast, 2},
    {"path2", "There's your path. Take it.", "それが進むべき道だ", kTurn | kWeak | kLast, 1},
    {"onepath", "There's only one right path.", "正しい道はひとつだ", kTurn, 3},
    {"what", "What will it be?", "どうする？", kTurn | kAgain | kLast, 3},
    {"yours", "The decision is yours.", "決めるのは君だ", kTurn | kAgain | kLast, 3},
    {"recognize", "Please, recognize it as such.", "そう認識していただきたい", kTurn, 2},
    {"truly", "Truly... a real man's world.", "まさに…『男の世界』", kTurn | kFight, 2},
    {"fair", "A fair fight drives the doubts from your mind.", "公正なる闘いは内なる不安をとりのぞく", kTurn | kFight, 1},
    {"growth", "Fighting fair separates the men from the boys.", "公正なる『果し合い』は未熟な者を人間的に生長させてくれる", kTurn | kFight, 1},
    {"holy", "This will uplift us to the holy land.", "聖なる領域へと高めてくれる", kTurn, 1},
    {"society", "There are the values of society. And then, there are the values of a man.", "社会的な価値観がある そして『男の価値』がある", kTurn, 1},
    {"value", "To be victorious, you must become a real man.", "『男の価値』が必要だ", kWeak | kFight, 2},
    {"overcome", "Some things in life were made to be overcome.", "乗り越えなくてはならないものがある", kWeak, 3},
    {"shining", "I hope that you will follow the shining path.", "『光輝く道』に辿り着け…オレはそれを祈っているぞ", kWeak, 2},
    {"chance", "You just might win.", "君なら可能性がある", kWeak | kFight, 2},
    {"will", "A fighter must have a pitch black will lurking in their heart.", "バトルをしていいのは『漆黒の意志』が心の中にある者だけだ", kFight, 2},
    {"passive", "There's no room for passiveness here!", "受け身の『対応者』はここでは必要なし", kFight, 3},
    {"orthodox", "You won't make it through with the same old orthodox defense.", "こびりついた『正当なる防衛』では勝ち残れない", kFight, 2},
    {"never", "You'll never leave this place!", "ここからは絶対に出て行けないッ！", kFight, 2},
    {"mind", "You've gotta make up your mind and go for it.", "心を決めなくてはならない", kAgain | kWeak | kLast, 2},
    {"mind2", "You've gotta make up your mind and go for it.", "心を決めなくてはならない", kAgain | kLast, 1},
    {"respond", "You're only trying to respond to it.", "それに『対応』しようとしている", kAgain | kFight, 2},
};
constexpr size_t kLately = 7;  // this many are not said again
}  // namespace

int count() { return static_cast<int>(std::size(kLines)); }
const Line& get(int line) { return kLines[std::clamp(line, 0, count() - 1)]; }
int find(const char* file) {
    for (int i = 0; i < count(); i++) if (std::string_view(kLines[i].file) == file) return i;
    return -1;
}

int Picker::pick(When when) {
    // The first time it goes on it can only be this one.
    if (when == kOn && !met_) return met_ = true, said_.push_back(0), 0;
    if (when != kOn && when != kOff) {
        // Now and then he only turns the watch, but not three times in a row.
        const int silent = when == kTurn ? 35 : when == kAgain ? 50 : 15;
        if (quiet_ < 2 && static_cast<int>(dice_() % 100) < silent) return quiet_++, -1;
        quiet_ = 0;
    }
    std::vector<int> can, words;
    for (int i = 0; i < count(); i++) if (kLines[i].when & when) can.push_back(i);
    // What was said longest ago comes back first when there is nothing else left. The same words twice count as one.
    const auto same = [](int a, int b) { return std::string_view(kLines[a].english) == kLines[b].english; };
    for (size_t lately = std::min(kLately, said_.size());; lately--) {
        words.clear();
        for (const int i : can)
            if (std::none_of(said_.end() - static_cast<std::ptrdiff_t>(lately), said_.end(), [&](int s) { return same(s, i); })) words.push_back(i);
        if (!words.empty() || !lately) break;
    }
    int all = 0;
    for (const int i : words) all += kLines[i].often;
    int at = static_cast<int>(dice_() % static_cast<unsigned>(std::max(all, 1)));
    int line = words.back();
    for (const int i : words) if ((at -= kLines[i].often) < 0) { line = i; break; }
    said_.push_back(line);
    if (said_.size() > kLately) said_.pop_front();
    return line;
}

}  // namespace lines
