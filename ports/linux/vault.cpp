#include "vault.h"
#include "route_posix.h"
#include <libsecret/secret.h>
#include <stdexcept>

namespace vault {
namespace {
const SecretSchema schema = {"org.codexquotabar.Account", SECRET_SCHEMA_NONE,
                             {{"service", SECRET_SCHEMA_ATTRIBUTE_STRING}, {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}}};
void check(GError* error) {
    if (error) { g_error_free(error); throw std::runtime_error("Secret Service unavailable"); }
}
}
std::string load() {
    GError* error = nullptr;
    auto* password = secret_password_lookup_sync(&schema, nullptr, &error, "service", routeposix::credentialAccount().c_str(), nullptr);
    check(error);
    if (!password) return {};
    std::string result(password);
    secret_password_free(password);
    return result;
}
void save(const std::string& token) {
    GError* error = nullptr;
    secret_password_store_sync(&schema, SECRET_COLLECTION_DEFAULT, "QuotaBar", token.c_str(),
                               nullptr, &error, "service", routeposix::credentialAccount().c_str(), nullptr);
    check(error);
}
void clear() {
    GError* error = nullptr;
    secret_password_clear_sync(&schema, nullptr, &error, "service", routeposix::credentialAccount().c_str(), nullptr);
    check(error);
}
}
