#pragma once

#include <windows.h>
#include <string>
#include "account.h"

bool showSignInCode(HWND owner, const std::wstring& code, const std::string& url,bool russian, const account::Ready& ready);
