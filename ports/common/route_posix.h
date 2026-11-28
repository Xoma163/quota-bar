#pragma once
#include "route.h"

namespace routeposix {
// Each helper command is a separate process. Set once before provider access.
inline route::Config active;
inline std::string credentialAccount() {
    return route::credentialAccount(active);
}
bool test(const route::Config&);
}
