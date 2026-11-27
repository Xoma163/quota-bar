#pragma once
#include "json.h"

namespace form {
using Object = picojson::object;
void attach(Object& view);
bool apply(Object& state, const std::string& command);
}
