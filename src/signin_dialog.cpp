#include "signin_dialog.h"
#include <commctrl.h>
#include <cstring>

namespace {
constexpr int copyButton = 100;

bool copyCode(HWND window, const std::wstring& code) {
    const auto bytes = (code.size() + 1) * sizeof(wchar_t);
    auto block = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!block) return false;
    if (void* text = GlobalLock(block)) {
        std::memcpy(text, code.c_str(), bytes);
        GlobalUnlock(block);
        if (OpenClipboard(window)) {
            bool copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, block);
            if (copied) {
                // Keep the one-time credential out of Windows clipboard history and cloud sync.
                if (auto format = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"))
                    SetClipboardData(format, nullptr);
            }
            CloseClipboard();
            if (copied) return true; // The clipboard now owns the allocation.
        }
    }
    GlobalFree(block);
    return false;
}

struct Context {
    const std::wstring& code;
    bool russian;
    const account::Ready& ready;
    bool finished = false;
};

HRESULT CALLBACK onDialog(HWND window, UINT event, WPARAM button, LPARAM, LONG_PTR data) {
    auto& context = *reinterpret_cast<Context*>(data);
    if (event == TDN_TIMER && !context.finished && context.ready()) {
        context.finished = true;
        SendMessageW(window, TDM_CLICK_BUTTON, IDCANCEL, 0);
    }
    if (event != TDN_BUTTON_CLICKED || button != copyButton) return S_OK;
    bool ok = copyCode(window, context.code);
    const wchar_t* feedback = ok ? (context.russian ? L"Код скопирован." : L"Code copied.")
                                 : (context.russian ? L"Буфер обмена недоступен. Попробуйте ещё раз." : L"Clipboard unavailable. Try again.");
    SendMessageW(window, TDM_SET_ELEMENT_TEXT, TDE_FOOTER, reinterpret_cast<LPARAM>(feedback));
    return S_FALSE; // Copying is not confirmation of sign-in.
}
}

bool showSignInCode(HWND owner, const std::wstring& code, bool russian, const account::Ready& ready) {
    Context context{code, russian, ready};
    TASKDIALOG_BUTTON copy{copyButton, russian ? L"Копировать код" : L"Copy code"};
    TASKDIALOGCONFIG dialog{sizeof dialog};
    dialog.hwndParent = owner;
    dialog.dwFlags = TDF_CALLBACK_TIMER;
    dialog.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    dialog.pszWindowTitle = L"QuotaBar";
    dialog.pszMainInstruction = code.c_str();
    std::string_view url = account::activeProvider().deviceUrl;
    const auto instruction = (russian ? L"Введите код на странице " : L"Enter the code at ") + std::wstring(url.begin(), url.end()) +
        (russian ? L". После подтверждения окно закроется само. Не передавайте код другим людям." : L". This window closes automatically after confirmation. Do not share this code.");
    dialog.pszContent = instruction.c_str();
    dialog.pszFooter = L" ";
    dialog.cButtons = 1;
    dialog.pButtons = &copy;
    dialog.nDefaultButton = copyButton;
    dialog.pfCallback = onDialog;
    dialog.lpCallbackData = reinterpret_cast<LONG_PTR>(&context);
    int result = IDCANCEL;
    return SUCCEEDED(TaskDialogIndirect(&dialog, &result, nullptr, nullptr)) && context.finished;
}
