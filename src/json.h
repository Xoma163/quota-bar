#pragma once

#include "picojson.h"
#include <stdexcept>

namespace json {
using Value = picojson::value;

inline Value parse(const std::string& text) {
    Value result;
    if (!picojson::parse(result, text).empty() || !result.is<picojson::object>())
        throw std::runtime_error("Invalid JSON response");
    return result;
}

inline std::string required(const Value& object, const char* key) {
    const auto& item = object.get(key);
    if (!item.is<std::string>() || item.get<std::string>().empty())
        throw std::runtime_error("Missing response field");
    return item.get<std::string>();
}
}
