#pragma once
#include "quota.h"
#include <string>

namespace usagecmd {
struct Config { bool enabled=false; std::string text; };
Config load();
void save(const Config& config);
void clear();
std::string run(const std::string& text);
quota::Snapshot parse(const std::string& output);
quota::Snapshot read();
}
