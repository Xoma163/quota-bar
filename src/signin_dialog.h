#pragma once

#include <windows.h>
#include <string>
#include "account.h"

bool showSignInCode(HWND owner, const std::wstring& code, bool russian, const account::Ready& ready);
