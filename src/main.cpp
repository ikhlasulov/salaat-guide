#include "mainwindow.h"
#include "guide.h"
#include "localize.h"
#include "render.h"
#include "resource.h"
#include "settings.h"
#include "util.h"

#include <commctrl.h>

#include <string>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    const std::wstring dataDir = dataDirectory();
    const std::wstring settingsPath = dataDir + L"\\settings.json";

    AppSettings settings;
    settings.load(settingsPath);
    settings.clamp();
    setUiLanguage(settings.language);

    HANDLE mutex =
        CreateMutexW(nullptr, FALSE, L"Local\\SalaatGuideSingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = nullptr;
        for (int attempt = 0; attempt < 60; ++attempt) {
            existing = FindWindowW(MainWindow::className(), nullptr);
            if (existing) break;
            Sleep(50);
        }
        if (existing) {
            const UINT showMessage = MainWindow::showWindowMessage();
            if (showMessage != 0) {
                PostMessageW(existing, showMessage, 0, 0);
            }
            if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
            else ShowWindow(existing, SW_SHOW);
            SetForegroundWindow(existing);
        } else {
            MessageBoxW(nullptr,
                        tr(L"Salaat Guide уже запущен.",
                           L"Salaat Guide is already running.").c_str(),
                        L"Salaat Guide", MB_OK | MB_ICONINFORMATION);
        }
        CloseHandle(mutex);
        return 0;
    }

    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES
        | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&controls);

    if (!loadRichEditLibrary()) {
        MessageBoxW(nullptr,
                    tr(L"Не удалось загрузить системный компонент RichEdit "
                       L"(Msftedit.dll / Riched20.dll).\n\n"
                       L"Установите обновление Windows или переустановите "
                       L"программу.",
                       L"Could not load the system RichEdit component "
                       L"(Msftedit.dll / Riched20.dll).\n\n"
                       L"Install a Windows update or reinstall the program.")
                        .c_str(),
                    L"Salaat Guide", MB_OK | MB_ICONERROR);
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    GuideData guide;
    if (!guide.loadFromResources(GetModuleHandleW(nullptr))) {
        MessageBoxW(nullptr,
                    tr(L"Не удалось загрузить встроенные данные руководства.\n\n"
                       L"Файл программы повреждён — скачайте его заново.",
                       L"Could not load the built-in guide data.\n\n"
                       L"The program file is damaged — download it again.")
                        .c_str(),
                    L"Salaat Guide", MB_OK | MB_ICONERROR);
        if (mutex) CloseHandle(mutex);
        return 1;
    }
    guide.setContentLanguage(settings.language);

    MainWindow window(instance, &settings, &guide, settingsPath);
    if (!window.create(showCommand)) {
        MessageBoxW(nullptr,
                    tr(L"Не удалось создать главное окно программы.",
                       L"Could not create the program's main window.")
                        .c_str(),
                    L"Salaat Guide", MB_OK | MB_ICONERROR);
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    HACCEL accelerators =
        LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDR_ACCEL));

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (window.preTranslate(message)) {
            continue;
        }
        if (accelerators
            && TranslateAcceleratorW(window.hwnd(), accelerators, &message)) {
            continue;
        }
        bool handled = false;
        if (message.message == WM_KEYDOWN && message.wParam == VK_TAB
            && message.hwnd != nullptr) {
            // Only Tab / Shift+Tab go through the dialog manager (focus
            // traversal). Other keys are dispatched normally.
            handled = IsDialogMessageW(window.hwnd(), &message) != FALSE;
        }
        if (!handled) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    if (accelerators) DestroyAcceleratorTable(accelerators);
    if (mutex) CloseHandle(mutex);
    return static_cast<int>(message.wParam);
}
