#include "update.h"
#include "http.h"
#include <filesystem>
#include <fstream>
#include <windows.h>

namespace http {
std::string releaseAsset(const std::wstring& path,std::size_t) {
    std::ifstream in(std::filesystem::path(path).filename(),std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}
}
int main(int argc,char** argv) {
    if(argc!=2 || std::string(argv[1])!="--privacy") return 2;
    if(GetEnvironmentVariableW(L"QUOTABAR_UPDATE_PARENT",nullptr,0)) {
        update::waitForPreviousInstance(); std::ofstream("restarted")<<"ok"; return 0;
    }
    return update::install(42)?0:1;
}
