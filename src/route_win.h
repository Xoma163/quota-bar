#pragma once
#include "route.h"
namespace routewin {
void demoMode();
route::Config load();
void save(const route::Config&);
bool test(const route::Config&);
}
