// The writing over the picture while the watch turns: its name, the menacing sounds and what its owner says.
#pragma once
#include "mandom.h"

namespace words {
enum class Tongue { English, Japanese, None };
void show(const mandom::Look& look, Tongue tongue);  // every frame
void say(int line, float seen, float length, Tongue tongue);  // the line being said, SEEN seconds into it
}
