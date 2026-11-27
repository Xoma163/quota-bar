#pragma once
#include "menu.h"

namespace menu {
int trackWithHints(HWND owner, HMENU root, POINT anchor, const State& state);
}
