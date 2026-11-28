#pragma once
#include <stdexcept>
#include <string>
namespace update {
struct RollbackError : std::runtime_error {
    std::wstring backup;
    explicit RollbackError(const std::wstring& path):std::runtime_error("Update rollback failed"),backup(path){}
};
bool install(int build);
void waitForPreviousInstance();
}
