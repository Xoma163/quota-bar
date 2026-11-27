#include "release.h"
#include "http.h"
#include "json.h"

int release::latest() {
    try {
        auto reply = http::send(L"api.github.com", L"/repos/Xoma163/quota-bar/releases/latest", L"Accept: application/vnd.github+json");
        if (reply.status == 404) return 0;
        return number(json::required(json::parse(reply.checked()), "tag_name"));
    } catch (const std::exception&) { return -1; }
}
