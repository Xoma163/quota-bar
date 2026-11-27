#pragma once
#include "quota.h"

namespace account::codex {
quota::Snapshot parseUsage(const std::string& json);
void addResetDetails(quota::Snapshot& snapshot, const std::string& json);
}
