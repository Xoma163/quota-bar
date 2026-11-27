#pragma once
#include <string>

namespace vault {
std::string load();
void save(const std::string& refreshToken);
void clear();
}
