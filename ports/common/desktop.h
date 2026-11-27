#pragma once
#include <string>
#include "account.h"

namespace desktop {
bool russian();
bool online();
bool presentCode(const std::string& code, bool ru, const account::Ready& ready);
void notify(const std::string& message);
}
