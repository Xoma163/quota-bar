#include "signin_dialog.h"
#include <commctrl.h>
#include <cstring>

namespace {
constexpr int copyButton = 100;
constexpr int linkButton = 101;

bool copyText(HWND window, const std::wstring& value) {
    const auto bytes = (value.size() + 1) * sizeof(wchar_t);
    auto block = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!block) return false;
    if (void* text = GlobalLock(block)) {
        std::memcpy(text, value.c_str(), bytes);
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
    const std::wstring& link;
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
    if (event != TDN_BUTTON_CLICKED || (button != copyButton && button != linkButton)) return S_OK;
    bool ok = copyText(window, button == copyButton ? context.code : context.link);
    const wchar_t* feedback = !ok ? (context.russian ? L"Буфер обмена недоступен. Попробуйте ещё раз." : L"Clipboard unavailable. Try again.")
        : button == copyButton ? (context.russian ? L"Код скопирован." : L"Code copied.")
                               : (context.russian ? L"Ссылка скопирована." : L"Link copied.");
    SendMessageW(window, TDM_SET_ELEMENT_TEXT, TDE_FOOTER, reinterpret_cast<LPARAM>(feedback));
    return S_FALSE; // Copying is not confirmation of sign-in.
}
}

bool showSignInCode(HWND owner, const std::wstring& code,const std::string& url, bool russian, const account::Ready& ready) {
    const std::wstring link(url.begin(), url.end());
    Context context{code, link, russian, ready};
    TASKDIALOG_BUTTON buttons[] = {{copyButton, russian ? L"Копировать код" : L"Copy code"},
                                   {linkButton, russian ? L"Копировать ссылку" : L"Copy link"}};
    TASKDIALOGCONFIG dialog{sizeof dialog};
    dialog.hwndParent = owner;
    dialog.dwFlags = TDF_CALLBACK_TIMER;
    dialog.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    dialog.pszWindowTitle = L"QuotaBar";
    dialog.pszMainInstruction = code.c_str();
    const auto instruction = (russian ? L"Введите код на странице " : L"Enter the code at ") + link +
        (russian ? L". После подтверждения окно закроется само. Не передавайте код другим людям." : L". This window closes automatically after confirmation. Do not share this code.");
    dialog.pszContent = instruction.c_str();
    dialog.pszFooter = L" ";
    dialog.cButtons = 2;
    dialog.pButtons = buttons;
    dialog.nDefaultButton = copyButton;
    dialog.pfCallback = onDialog;
    dialog.lpCallbackData = reinterpret_cast<LONG_PTR>(&context);
    int result = IDCANCEL;
    return SUCCEEDED(TaskDialogIndirect(&dialog, &result, nullptr, nullptr)) && context.finished;
}
