#include "dialogs.h"

#include "resource.h"
#include "version.h"

#include <cwchar>
#include <string>

namespace {

void applyDialogIcon(HWND dlg) {
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(
        GetWindowLongPtrW(dlg, GWLP_HINSTANCE));
    HICON large = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
        LR_DEFAULTCOLOR | LR_SHARED));
    HICON small = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR | LR_SHARED));
    if (large) {
        SendMessageW(dlg, WM_SETICON, ICON_BIG,
                     reinterpret_cast<LPARAM>(large));
    }
    if (small) {
        SendMessageW(dlg, WM_SETICON, ICON_SMALL,
                     reinterpret_cast<LPARAM>(small));
    }
}

INT_PTR CALLBACK aboutProc(HWND dlg, UINT message, WPARAM wParam,
                           LPARAM lParam) {
    (void)lParam;
    switch (message) {
    case WM_INITDIALOG: {
        applyDialogIcon(dlg);
        if (HWND icon = GetDlgItem(dlg, IDC_ABOUT_ICON)) {
            HINSTANCE instance = reinterpret_cast<HINSTANCE>(
                GetWindowLongPtrW(dlg, GWLP_HINSTANCE));
            HICON appIcon = static_cast<HICON>(LoadImageW(
                instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
                LR_DEFAULTCOLOR | LR_SHARED));
            if (appIcon) {
                SendMessageW(icon, STM_SETICON,
                             reinterpret_cast<WPARAM>(appIcon), 0);
            }
        }
        const std::wstring text =
            std::wstring(L"Версия ") + APP_VERSION + L"\r\n\r\n"
            L"Пошаговое руководство по намазу для Windows XP и новее.\r\n\r\n"
            L"В программе: шесть намазов по шагам с иллюстрациями, "
            L"малое омовение (вуду), позы намаза, статьи о намазе, "
            L"произносимые формулы и короткие суры.\r\n\r\n"
            L"Все данные встроены в программу; интернет не используется.\r\n\r\n"
            L"Автор: Ikhlasulov. Лицензия: GPL-3.0-or-later.";
        SetDlgItemTextW(dlg, IDC_ABOUT_DIALOG_TEXT, text.c_str());
        if (HWND title = GetDlgItem(dlg, IDC_ABOUT_BOX_TITLE)) {
            SetWindowTextW(title, L"Salaat Guide — пошаговое обучение намазу");
        }
        if (HWND ok = GetDlgItem(dlg, IDOK)) SetFocus(ok);
        return FALSE;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL
            || LOWORD(wParam) == IDCLOSE) {
            EndDialog(dlg, LOWORD(wParam));
            return TRUE;
        }
        break;
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    default:
        break;
    }
    return FALSE;
}

}  // namespace

void showAboutDialog(HINSTANCE instance, HWND owner) {
    DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_ABOUT), owner, aboutProc,
                    0);
}
