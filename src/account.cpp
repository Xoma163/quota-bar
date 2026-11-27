#include "account.h"

namespace account {
namespace codex { const Provider& provider(); }

const Provider* findProvider(std::string_view id) {
    static const Provider* const providers[]{&codex::provider()};
    for (auto provider : providers) if (provider->id == id) return provider;
    return nullptr;
}

const Provider& activeProvider() { return codex::provider(); }
bool signedIn() { return activeProvider().signedIn(); }
SignOutResult signOut() { return activeProvider().signOut(); }
void signIn(const CodePrompt& prompt, const std::function<bool()>& cancelled) {
    activeProvider().signIn(prompt, cancelled);
}
quota::Snapshot readUsage() { return activeProvider().readUsage(); }
}
