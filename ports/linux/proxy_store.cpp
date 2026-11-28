#include <libsecret/secret.h>
#include <memory>
#include <stdexcept>
#include <string>

namespace proxysettings {
namespace {
const SecretSchema schema = {"org.codexquotabar.NetworkProxy", SECRET_SCHEMA_NONE,
                             {{"service", SECRET_SCHEMA_ATTRIBUTE_STRING}, {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}}};
constexpr char service[] = "network-proxy";
void check(GError* error) {
    if (error) {
        g_error_free(error);
        throw std::runtime_error("Proxy secret store unavailable");
    }
}
}

std::string readSecret() {
    GError* error = nullptr;
    std::unique_ptr<gchar, decltype(&secret_password_free)> password(
        secret_password_lookup_sync(&schema, nullptr, &error, "service", service, nullptr), secret_password_free);
    check(error);
    return password ? std::string(password.get()) : std::string();
}

void writeSecret(const std::string& value) {
    GError* error = nullptr;
    if (value.empty()) {
        secret_password_clear_sync(&schema, nullptr, &error, "service", service, nullptr);
        check(error);
        return;
    }
    if (value.find('\0') != std::string::npos) throw std::runtime_error("Invalid proxy secret");
    auto saved = secret_password_store_sync(&schema, SECRET_COLLECTION_DEFAULT, "QuotaBar network proxy",
                                            value.c_str(), nullptr, &error, "service", service, nullptr);
    check(error);
    if (!saved) throw std::runtime_error("Proxy secret store unavailable");
}
}
