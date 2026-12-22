#include "dialogs.h"

#include "localize.h"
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

struct AboutContext {
    HFONT boldFont = nullptr;
};

INT_PTR CALLBACK aboutProc(HWND dlg, UINT message, WPARAM wParam,
                           LPARAM lParam) {
    AboutContext *ctx = reinterpret_cast<AboutContext *>(
        GetWindowLongPtrW(dlg, GWLP_USERDATA));
    switch (message) {
    case WM_INITDIALOG: {
        ctx = reinterpret_cast<AboutContext *>(lParam);
        SetWindowLongPtrW(dlg, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(ctx));
        SetWindowTextW(
            dlg,
            tr(L"О программе Salaat Guide", L"About Salaat Guide").c_str());
        SetDlgItemTextW(dlg, IDOK, tr(L"ОК", L"OK").c_str());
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
            tr(L"Версия ", L"Version ") + APP_VERSION + L"\r\n\r\n"
            + tr(L"Пошаговое руководство по намазу для Windows XP и новее.",
                 L"A step-by-step guide to prayer for Windows XP and later.")
            + L"\r\n\r\n"
            + tr(L"В программе: шесть намазов по шагам с иллюстрациями, "
                 L"малое омовение (вуду), позы намаза, статьи о намазе, "
                 L"произносимые формулы и короткие суры.",
                 L"The program includes: six prayers step by step with "
                 L"illustrations, minor ablution (wudu), prayer positions, "
                 L"articles about prayer, spoken formulas and short surahs.")
            + L"\r\n\r\n"
            + tr(L"Все данные встроены в программу; интернет не используется.",
                 L"All data is embedded in the program; the internet is not "
                 L"used.")
            + L"\r\n\r\n"
            + tr(L"Автор: Ikhlasulov. Лицензия: GPL-3.0-or-later.",
                 L"Author: Ikhlasulov. License: GPL-3.0-or-later.");
        SetDlgItemTextW(dlg, IDC_ABOUT_DIALOG_TEXT, text.c_str());
        HFONT baseFont = reinterpret_cast<HFONT>(SendMessageW(
            GetDlgItem(dlg, IDOK), WM_GETFONT, 0, 0));
        if (baseFont) {
            LOGFONTW log{};
            if (GetObjectW(baseFont, sizeof(log), &log)) {
                log.lfWeight = FW_BOLD;
                ctx->boldFont = CreateFontIndirectW(&log);
                if (ctx->boldFont) {
                    SendMessageW(GetDlgItem(dlg, IDC_ABOUT_BOX_TITLE),
                                 WM_SETFONT,
                                 reinterpret_cast<WPARAM>(ctx->boldFont),
                                 TRUE);
                }
            }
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
    case WM_DESTROY:
        if (ctx && ctx->boldFont) {
            DeleteObject(ctx->boldFont);
            ctx->boldFont = nullptr;
        }
        return FALSE;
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
    AboutContext ctx;
    DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_ABOUT), owner, aboutProc,
                    reinterpret_cast<LPARAM>(&ctx));
}
