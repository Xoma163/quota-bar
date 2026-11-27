#pragma once

#include <cstddef>
#include <string>

namespace http {
struct Response {
    unsigned status;
    std::string body;
    const std::string& checked() const;
};

Response send(const wchar_t* host, const wchar_t* path, const std::wstring& headers = {},
              const std::string& postBody = {});
#ifdef _WIN32
std::string releaseAsset(const std::wstring& path, std::size_t limit);
#endif
std::string formValue(const std::string& text);
}
