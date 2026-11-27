#include "http.h"
#include <stdexcept>

namespace http {
const std::string& Response::checked() const {
    if (status < 200 || status >= 300) throw std::runtime_error("HTTP " + std::to_string(status));
    return body;
}

std::string formValue(const std::string& text) {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string encoded;
    for (unsigned char c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') encoded += static_cast<char>(c);
        else { encoded += '%'; encoded += hex[c >> 4]; encoded += hex[c & 15]; }
    }
    return encoded;
}
}
