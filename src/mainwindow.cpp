#include "mainwindow.h"

#include "images.h"
#include "resource.h"
#include "util.h"

#include <commctrl.h>
#include <richedit.h>

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <string>
#include <vector>

#ifndef LVS_EX_DOUBLEBUFFER
#define LVS_EX_DOUBLEBUFFER 0x00010000
#endif

namespace {

const wchar_t *const kWindowTitle = L"Salaat Guide — Намаз";
const wchar_t *const kAppVersion = L"1.0.0";

std::wstring controlText(HWND control) {
    if (!control) return {};
    int length = GetWindowTextLengthW(control);
    if (length <= 0) return {};
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<size_t>(length));
    return text;
}

void setControlText(HWND control, const std::wstring &text) {
    if (!control) return;
    if (controlText(control) == text) return;
    SetWindowTextW(control, text.c_str());
}

int measureTextWidth(HDC dc, HFONT font, const std::wstring &text) {
    if (!dc || !font) return 0;
    HGDIOBJ oldFont = SelectObject(dc, font);
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()),
                          &size);
    SelectObject(dc, oldFont);
    return size.cx;
}

int measureFontHeight(HDC dc, HFONT font) {
    if (!dc || !font) return 16;
    HGDIOBJ oldFont = SelectObject(dc, font);
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);
    SelectObject(dc, oldFont);
    return metrics.tmHeight;
}

void addListColumn(HWND list, int index, const wchar_t *title, int width) {
    LVCOLUMNW column{};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    column.pszText = const_cast<wchar_t *>(title);
    column.cx = width;
    column.fmt = LVCFMT_LEFT;
    column.iSubItem = index;
    ListView_InsertColumn(list, index, &column);
}

void addListRow(HWND list, int row, const std::vector<std::wstring> &values) {
    if (!list || values.empty()) return;
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = row;
    item.iSubItem = 0;
    item.pszText = const_cast<wchar_t *>(values[0].c_str());
    ListView_InsertItem(list, &item);
    for (size_t i = 1; i < values.size(); ++i) {
        ListView_SetItemText(list, row, static_cast<int>(i),
                             const_cast<wchar_t *>(values[i].c_str()));
    }
}

void setListItemData(HWND list, int row, LPARAM value) {
    if (!list || row < 0) return;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = row;
    item.lParam = value;
    ListView_SetItem(list, &item);
}

int listItemIndex(HWND list, int row) {
    if (!list || row < 0) return -1;
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = row;
    if (!ListView_GetItem(list, &item)) return -1;
    return static_cast<int>(item.lParam);
}

void selectListRow(HWND list, int row) {
    if (!list) return;
    ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    if (row >= 0) {
        ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED,
                              LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, row, FALSE);
    }
}

}  // namespace

MainWindow::MainWindow(HINSTANCE instance, AppSettings *settings,
                       GuideData *guide, std::wstring settingsPath)
    : m_instance(instance),
      m_settings(settings),
      m_guide(guide),
      m_settingsPath(std::move(settingsPath)) {}

MainWindow::~MainWindow() = default;

const wchar_t *MainWindow::className() {
    return L"SalaatGuideMainWindow";
}

UINT MainWindow::showWindowMessage() {
    return RegisterWindowMessageW(L"SalaatGuideShowWindow");
}

int MainWindow::sx(int px) const {
    return MulDiv(px, m_dpi, 96);
}

bool MainWindow::create(int showCommand) {
    const HICON largeIcon = LoadIconW(m_instance, MAKEINTRESOURCEW(IDI_APP));
    const HICON smallIcon = static_cast<HICON>(LoadImageW(
        m_instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR));

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &MainWindow::windowProc;
    wc.hInstance = m_instance;
    wc.hIcon = largeIcon;
    wc.hIconSm = smallIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = className();
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    HMENU menu = LoadMenuW(m_instance, MAKEINTRESOURCEW(IDR_MAINMENU));

    HDC screen = GetDC(nullptr);
    const int screenDpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    int width = MulDiv(m_settings->windowW, screenDpi > 0 ? screenDpi : 96, 96);
    int height =
        MulDiv(m_settings->windowH, screenDpi > 0 ? screenDpi : 96, 96);
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    if (m_settings->windowSaved && m_settings->windowW >= 900
        && m_settings->windowH >= 620) {
        width = m_settings->windowW;
        height = m_settings->windowH;
        RECT proposed{m_settings->windowX, m_settings->windowY,
                      m_settings->windowX + width,
                      m_settings->windowY + height};
        HMONITOR monitor = MonitorFromRect(&proposed, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (monitor && GetMonitorInfoW(monitor, &info)) {
            RECT visible{};
            IntersectRect(&visible, &proposed, &info.rcWork);
            if ((visible.right - visible.left) >= 140
                && (visible.bottom - visible.top) >= 90) {
                x = m_settings->windowX;
                y = m_settings->windowY;
            } else {
                x = info.rcWork.left
                    + std::max(0, static_cast<int>(
                          ((info.rcWork.right - info.rcWork.left) - width)
                          / 2));
                y = info.rcWork.top
                    + std::max(0, static_cast<int>(
                          ((info.rcWork.bottom - info.rcWork.top) - height)
                          / 2));
            }
        } else {
            x = m_settings->windowX;
            y = m_settings->windowY;
        }
    }
    if (screen) ReleaseDC(nullptr, screen);

    m_hwnd = CreateWindowExW(
        0, className(), kWindowTitle, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x,
        y, width, height, nullptr, menu, m_instance, this);
    if (!m_hwnd) {
        if (menu) DestroyMenu(menu);
        return false;
    }
    m_menu = menu;

    if (largeIcon) {
        SendMessageW(m_hwnd, WM_SETICON, ICON_BIG,
                     reinterpret_cast<LPARAM>(largeIcon));
    }
    if (smallIcon) {
        SendMessageW(m_hwnd, WM_SETICON, ICON_SMALL,
                     reinterpret_cast<LPARAM>(smallIcon));
    }

    if (m_settings->windowMaximized && showCommand != SW_SHOWMINIMIZED
        && showCommand != SW_SHOWMINNOACTIVE) {
        showCommand = SW_SHOWMAXIMIZED;
    }
    ShowWindow(m_hwnd, showCommand);
    UpdateWindow(m_hwnd);
    return true;
}

LRESULT CALLBACK MainWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam,
                                        LPARAM lParam) {
    MainWindow *self = nullptr;
    if (message == WM_NCCREATE) {
        auto *createStruct = reinterpret_cast<CREATESTRUCTW *>(lParam);
        self = static_cast<MainWindow *>(createStruct->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<MainWindow *>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    return self->handleMessage(message, wParam, lParam);
}

bool MainWindow::onCreate() {
    HDC screen = GetDC(nullptr);
    int dpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen) ReleaseDC(nullptr, screen);
    if (dpi < 72 || dpi > 480) dpi = 96;
    m_dpi = dpi;

    const bool restore = m_settings && m_settings->openLastPosition;
    m_tabIndex = restore ? std::clamp(m_settings->activeTab, 0, 5) : 0;
    const auto &prayers = m_guide->prayers();
    int prayerIndex = restore ? m_guide->prayerIndex(m_settings->lastPrayer) : 0;
    if (prayerIndex < 0 || prayerIndex >= static_cast<int>(prayers.size())) {
        prayerIndex = 0;
    }
    m_prayerSelected = prayerIndex;
    m_prayerStepView = restore && m_settings->lastPrayerInSteps
        && !prayers.empty() && !prayers[static_cast<size_t>(prayerIndex)].steps.empty();
    m_prayerStep = restore ? m_settings->lastPrayerStep : 0;
    if (!prayers.empty()) {
        const int total = static_cast<int>(
            prayers[static_cast<size_t>(prayerIndex)].steps.size());
        m_prayerStep = total > 0 ? std::clamp(m_prayerStep, 0, total - 1) : 0;
    }
    m_prayerFinished = false;
    m_wuduStep = restore ? std::clamp(m_settings->lastWuduStep, 0, 8) : 0;
    m_wuduFinished = false;
    m_positionSelected = 0;
    m_articleSelected = 0;

    if (!m_richEditReady) m_richEditReady = loadRichEditLibrary();
    createControls();
    applyFonts();
    applyTabOrder();
    populatePrayerList();
    populatePositionsList();
    populateAboutList();
    applyInitialDocuments();
    updatePrayerStepView();
    updateWuduView();
    updateMenuChecks();
    refreshActiveTab();

    if (m_tabIndex == 0) {
        if (m_prayerStepView && m_player.next) SetFocus(m_player.next);
        else if (m_prayerList) SetFocus(m_prayerList);
    } else if (m_tabIndex == 1) {
        if (m_wudu.next) SetFocus(m_wudu.next);
    } else if (m_tabIndex == 2) {
        if (m_posList) SetFocus(m_posList);
    } else if (m_tabIndex == 3) {
        if (m_aboutList) SetFocus(m_aboutList);
    } else if (m_tabIndex == 4) {
        if (m_formText) SetFocus(m_formText);
    } else if (m_suraText) {
        SetFocus(m_suraText);
    }
    return true;
}

void MainWindow::onDestroy() {
    saveWindowState();
    clearImageBitmaps();
    if (m_positionImageList) {
        ImageList_Destroy(m_positionImageList);
        m_positionImageList = nullptr;
    }
    if (m_titleFont && m_titleFont != m_font) DeleteObject(m_titleFont);
    if (m_boldFont && m_boldFont != m_font && m_boldFont != m_titleFont) {
        DeleteObject(m_boldFont);
    }
    if (m_font
        && reinterpret_cast<HGDIOBJ>(m_font)
               != GetStockObject(DEFAULT_GUI_FONT)) {
        DeleteObject(m_font);
    }
    m_font = nullptr;
    m_boldFont = nullptr;
    m_titleFont = nullptr;
    m_hwnd = nullptr;
    m_menu = nullptr;
}

void MainWindow::onSize(int width, int height) {
    (void)width;
    (void)height;
    layout();
    RedrawWindow(m_hwnd, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

HWND MainWindow::createStatic(int id, const wchar_t *text, DWORD style) {
    return CreateWindowExW(
        0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, 0, 0, 0, 0, m_hwnd,
        id ? reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)) : nullptr,
        m_instance, nullptr);
}

HWND MainWindow::createButton(int id, const wchar_t *text) {
    return CreateWindowExW(
        0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | BS_PUSHBUTTON, 0,
        0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance, nullptr);
}

HWND MainWindow::createRichEdit(int id) {
    HWND control = CreateWindowExW(
        WS_EX_CLIENTEDGE, richEditClassName(), L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | WS_VSCROLL
            | ES_MULTILINE | ES_READONLY | ES_NOHIDESEL | ES_AUTOVSCROLL,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance, nullptr);
    if (control) {
        SendMessageW(control, EM_EXLIMITTEXT, 0, 0x7FFFFFFE);
        SendMessageW(control, EM_SETUNDOLIMIT, 0, 0);
        SendMessageW(control, EM_SETEVENTMASK, 0, 0);
        SendMessageW(control, EM_SETREADONLY, TRUE, 0);
    }
    return control;
}

HWND MainWindow::createBitmapStatic(int id) {
    return CreateWindowExW(
        WS_EX_CLIENTEDGE, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SS_BITMAP | SS_CENTERIMAGE, 0,
        0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance, nullptr);
}

HWND MainWindow::createProgress(int id) {
    return CreateWindowExW(
        0, PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0,
        0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance, nullptr);
}

HWND MainWindow::createListView(int id, DWORD extraStyle, DWORD viewStyle) {
    HWND list = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | viewStyle, 0, 0,
        0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance, nullptr);
    if (list && extraStyle) ListView_SetExtendedListViewStyle(list, extraStyle);
    return list;
}

void MainWindow::createControls() {
    m_tab = CreateWindowExW(
        0, WC_TABCONTROLW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS, 0, 0, 0, 0,
        m_hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TAB)),
        m_instance, nullptr);
    const wchar_t *tabTitles[6] = {
        L"Намаз", L"Омовение", L"Позы намаза",
        L"О намазе", L"Формулы", L"Короткие суры",
    };
    for (int i = 0; i < 6; ++i) {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<wchar_t *>(tabTitles[i]);
        TabCtrl_InsertItem(m_tab, i, &item);
    }
    TabCtrl_SetCurSel(m_tab, m_tabIndex);

    // Standard static control gives the tab pages an opaque system window
    // background without any custom painting.
    m_pagePanel = CreateWindowExW(
        0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SS_WHITERECT, 0, 0, 0, 0,
        m_hwnd, nullptr, m_instance, nullptr);

    // ---- Prayers tab: list and detail -----------------------------------
    m_prayerTitle = createStatic(IDC_PRAYER_TITLE, L"Намаз",
                                 SS_LEFT | SS_NOPREFIX);
    m_prayerSubtitle = createStatic(IDC_PRAYER_SUBTITLE,
                                    L"Пошаговое обучение совершению молитвы",
                                    SS_LEFT | SS_NOPREFIX);
    m_prayerList = createListView(
        IDC_PRAYER_LIST, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    addListColumn(m_prayerList, 0, L"Намаз", 160);
    addListColumn(m_prayerList, 1, L"Ракааты", 70);
    addListColumn(m_prayerList, 2, L"Время", 96);
    m_prayerDetail = createRichEdit(IDC_PRAYER_DETAIL);
    m_prayerStart = createButton(IDC_PRAYER_START, L"Начать обучение");

    // ---- Step player for a prayer ---------------------------------------
    m_player.back = createButton(IDC_STEP_BACK, L"‹ К списку намазов");
    m_player.title = createStatic(IDC_STEP_TITLE, L"",
                                  SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE
                                      | SS_ENDELLIPSIS);
    m_player.counter = createStatic(IDC_STEP_COUNTER, L"",
                                    SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_player.progress = createProgress(IDC_STEP_PROGRESS);
    m_player.image1 = createBitmapStatic(IDC_STEP_IMAGE1);
    m_player.image2 = createBitmapStatic(IDC_STEP_IMAGE2);
    m_player.text = createRichEdit(IDC_STEP_TEXT);
    m_player.prev = createButton(IDC_STEP_PREV, L"‹ Назад");
    m_player.next = createButton(IDC_STEP_NEXT, L"Далее ›");

    // ---- Wudu (taharat) tab ---------------------------------------------
    m_wudu.title = createStatic(IDC_WUDU_TITLE, L"",
                                SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE
                                    | SS_ENDELLIPSIS);
    m_wudu.counter = createStatic(IDC_WUDU_COUNTER, L"",
                                  SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_wudu.progress = createProgress(IDC_WUDU_PROGRESS);
    m_wudu.image1 = createBitmapStatic(IDC_WUDU_IMAGE1);
    m_wudu.image2 = createBitmapStatic(IDC_WUDU_IMAGE2);
    m_wudu.text = createRichEdit(IDC_WUDU_TEXT);
    m_wudu.prev = createButton(IDC_WUDU_PREV, L"‹ Назад");
    m_wudu.next = createButton(IDC_WUDU_NEXT, L"Далее ›");

    // ---- Positions tab ---------------------------------------------------
    m_posTitle = createStatic(IDC_POS_TITLE, L"Позы намаза",
                              SS_LEFT | SS_NOPREFIX);
    m_posSubtitle = createStatic(IDC_POS_SUBTITLE,
                                 L"Пошаговое изучение позиций",
                                 SS_LEFT | SS_NOPREFIX);
    m_posList = createListView(
        IDC_POS_LIST, LVS_EX_DOUBLEBUFFER,
        LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_AUTOARRANGE);
    m_posImage = createBitmapStatic(IDC_POS_IMAGE);
    m_posName = createStatic(IDC_POS_NAME, L"", SS_LEFT | SS_NOPREFIX);
    m_posText = createRichEdit(IDC_POS_TEXT);

    // ---- About the prayer tab -------------------------------------------
    m_aboutTitleBar = createStatic(IDC_ABOUT_TITLE_BAR, L"Все о намазе",
                                   SS_LEFT | SS_NOPREFIX);
    m_aboutSubtitle = createStatic(IDC_ABOUT_SUBTITLE, L"Правила и объяснения",
                                   SS_LEFT | SS_NOPREFIX);
    m_aboutList = createListView(
        IDC_ABOUT_LIST, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    addListColumn(m_aboutList, 0, L"Тема", 200);
    addListColumn(m_aboutList, 1, L"О чём", 240);
    m_aboutText = createRichEdit(IDC_ABOUT_TEXT);

    // ---- Formulas tab ----------------------------------------------------
    m_formTitle = createStatic(IDC_FORM_TITLE, L"Произносимые формулы",
                               SS_LEFT | SS_NOPREFIX);
    m_formSubtitle = createStatic(
        IDC_FORM_SUBTITLE, L"Такбир, сана, ташаххуд, салават и дуа в одном месте.",
        SS_LEFT | SS_NOPREFIX);
    m_formText = createRichEdit(IDC_FORM_TEXT);

    // ---- Short surahs tab ------------------------------------------------
    m_suraTitle = createStatic(IDC_SURA_TITLE, L"Короткие суры для намаза",
                               SS_LEFT | SS_NOPREFIX);
    m_suraSubtitle = createStatic(IDC_SURA_SUBTITLE,
                                  L"Транслитерация четырёх сур.",
                                  SS_LEFT | SS_NOPREFIX);
    m_suraText = createRichEdit(IDC_SURA_TEXT);

    m_status = CreateWindowExW(
        0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0,
        0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_STATUS)), m_instance,
        nullptr);
}

void MainWindow::applyFonts() {
    HFONT baseFont = nullptr;
    LOGFONTW baseLog{};
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics),
                              &metrics, 0)) {
        baseFont = CreateFontIndirectW(&metrics.lfMessageFont);
        baseLog = metrics.lfMessageFont;
        if (metrics.lfMessageFont.lfFaceName[0] != L'\0') {
            m_systemFace = metrics.lfMessageFont.lfFaceName;
        }
    }
    if (!baseFont) {
        baseFont = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        GetObjectW(baseFont, sizeof(baseLog), &baseLog);
    }
    m_font = baseFont;

    LOGFONTW boldLog = baseLog;
    boldLog.lfWeight = FW_BOLD;
    m_boldFont = CreateFontIndirectW(&boldLog);
    if (!m_boldFont) m_boldFont = m_font;

    LOGFONTW titleLog = baseLog;
    titleLog.lfWeight = FW_BOLD;
    if (titleLog.lfHeight != 0) titleLog.lfHeight = titleLog.lfHeight * 4 / 3;
    m_titleFont = CreateFontIndirectW(&titleLog);
    if (!m_titleFont) m_titleFont = m_boldFont;

    HWND baseControls[] = {
        m_tab, m_status, m_prayerSubtitle, m_prayerList, m_prayerDetail,
        m_prayerStart, m_player.counter, m_player.text, m_player.prev,
        m_player.next, m_player.back, m_wudu.counter, m_wudu.text, m_wudu.prev,
        m_wudu.next, m_posSubtitle, m_posList, m_posText, m_aboutSubtitle,
        m_aboutList, m_aboutText, m_formSubtitle, m_formText, m_suraSubtitle,
        m_suraText,
    };
    for (HWND control : baseControls) {
        if (control) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(m_font), TRUE);
        }
    }
    HWND titleControls[] = {
        m_prayerTitle, m_player.title, m_wudu.title, m_posTitle,
        m_posName, m_aboutTitleBar, m_formTitle, m_suraTitle,
    };
    for (HWND control : titleControls) {
        if (control) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(m_titleFont), TRUE);
        }
    }
}

void MainWindow::applyTabOrder() {
    std::vector<HWND> bottomToTop;
    auto add = [&bottomToTop](HWND w) {
        if (w) bottomToTop.push_back(w);
    };
    add(m_tab);
    add(m_pagePanel);
    add(m_status);
    add(m_prayerTitle);
    add(m_prayerSubtitle);
    add(m_player.title);
    add(m_player.counter);
    add(m_player.progress);
    add(m_player.image1);
    add(m_player.image2);
    add(m_wudu.title);
    add(m_wudu.counter);
    add(m_wudu.progress);
    add(m_wudu.image1);
    add(m_wudu.image2);
    add(m_posTitle);
    add(m_posSubtitle);
    add(m_posImage);
    add(m_posName);
    add(m_aboutTitleBar);
    add(m_aboutSubtitle);
    add(m_formTitle);
    add(m_formSubtitle);
    add(m_suraTitle);
    add(m_suraSubtitle);

    std::vector<HWND> interactive = {
        m_prayerList, m_prayerDetail, m_prayerStart,
        m_player.back, m_player.text, m_player.prev, m_player.next,
        m_wudu.text, m_wudu.prev, m_wudu.next,
        m_posList, m_posText,
        m_aboutList, m_aboutText,
        m_formText, m_suraText,
    };
    for (auto it = interactive.rbegin(); it != interactive.rend(); ++it) {
        add(*it);
    }
    for (HWND control : bottomToTop) {
        SetWindowPos(control, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

void MainWindow::updateTabVisibility() {
    auto show = [](HWND control, bool visible) {
        if (control) ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
    };
    const bool tab0List = m_tabIndex == 0 && !m_prayerStepView;
    const bool tab0Step = m_tabIndex == 0 && m_prayerStepView;
    const bool tab1 = m_tabIndex == 1;
    const bool tab2 = m_tabIndex == 2;
    const bool tab3 = m_tabIndex == 3;
    const bool tab4 = m_tabIndex == 4;
    const bool tab5 = m_tabIndex == 5;

    show(m_prayerTitle, tab0List);
    show(m_prayerSubtitle, tab0List);
    show(m_prayerList, tab0List);
    show(m_prayerDetail, tab0List);
    show(m_prayerStart, tab0List);

    show(m_player.back, tab0Step);
    show(m_player.title, tab0Step);
    show(m_player.counter, tab0Step);
    show(m_player.progress, tab0Step);
    show(m_player.text, tab0Step);
    show(m_player.prev, tab0Step);
    show(m_player.next, tab0Step);
    if (!tab0Step) {
        show(m_player.image1, false);
        show(m_player.image2, false);
    }

    show(m_wudu.title, tab1);
    show(m_wudu.counter, tab1);
    show(m_wudu.progress, tab1);
    show(m_wudu.text, tab1);
    show(m_wudu.prev, tab1);
    show(m_wudu.next, tab1);
    if (!tab1) {
        show(m_wudu.image1, false);
        show(m_wudu.image2, false);
    }

    show(m_posTitle, tab2);
    show(m_posSubtitle, tab2);
    show(m_posList, tab2);
    show(m_posImage, tab2);
    show(m_posName, tab2);
    show(m_posText, tab2);

    show(m_aboutTitleBar, tab3);
    show(m_aboutSubtitle, tab3);
    show(m_aboutList, tab3);
    show(m_aboutText, tab3);

    show(m_formTitle, tab4);
    show(m_formSubtitle, tab4);
    show(m_formText, tab4);

    show(m_suraTitle, tab5);
    show(m_suraSubtitle, tab5);
    show(m_suraText, tab5);
}

int MainWindow::layoutHeading(const RECT &inner, HWND title, HWND subtitle,
                              HDC dc, int fontH, int titleH) {
    (void)dc;
    const int pad = sx(12);
    const int x = inner.left + pad;
    const int w = std::max<int>(sx(100), (inner.right - inner.left) - pad * 2);
    int y = inner.top + pad;
    if (title) MoveWindow(title, x, y, w, titleH + sx(4), TRUE);
    y += titleH + sx(4) + sx(2);
    if (subtitle) MoveWindow(subtitle, x, y, w, fontH + sx(4), TRUE);
    y += fontH + sx(4) + sx(10);
    return y;
}

void MainWindow::layoutSimplePage(const RECT &inner, HWND title, HWND subtitle,
                                  HWND text, HDC dc, int fontH, int titleH) {
    const int contentTop = layoutHeading(inner, title, subtitle, dc, fontH, titleH);
    const int pad = sx(12);
    const int x = inner.left + pad;
    const int w = std::max<int>(sx(100), (inner.right - inner.left) - pad * 2);
    const int h = std::max<int>(sx(60), inner.bottom - pad - contentTop);
    if (text) MoveWindow(text, x, contentTop, w, h, TRUE);
}

void MainWindow::layoutPrayersList(const RECT &inner, HDC dc, int fontH,
                                   int titleH) {
    const int contentTop =
        layoutHeading(inner, m_prayerTitle, m_prayerSubtitle, dc, fontH, titleH);
    const int pad = sx(12);
    const int gap = sx(12);
    const int contentBottom = inner.bottom - pad;
    const int contentH = std::max(sx(100), contentBottom - contentTop);
    const int innerW = inner.right - inner.left;
    const int leftW = std::clamp(innerW * 32 / 100, sx(280), sx(360));
    MoveWindow(m_prayerList, inner.left + pad, contentTop, leftW, contentH, TRUE);
    const int colWidth =
        std::max(sx(80), leftW - sx(8) - sx(70) - sx(96));
    ListView_SetColumnWidth(m_prayerList, 0, colWidth);
    ListView_SetColumnWidth(m_prayerList, 1, sx(70));
    ListView_SetColumnWidth(m_prayerList, 2, sx(96));

    const int detailX = inner.left + pad + leftW + gap;
    const int detailW = std::max<int>(sx(180), inner.right - pad - detailX);
    const int btnH = std::max(sx(26), fontH + sx(10));
    const int btnW = std::max(sx(160),
                              measureTextWidth(dc, m_font, L"Начать обучение")
                                  + sx(34));
    MoveWindow(m_prayerStart, detailX + detailW - btnW,
               contentBottom - btnH, btnW, btnH, TRUE);
    MoveWindow(m_prayerDetail, detailX, contentTop, detailW,
               std::max(sx(80), contentH - btnH - sx(10)), TRUE);
}

void MainWindow::layoutPlayer(const RECT &inner, PlayerUi &ui,
                              const std::vector<std::string> &images,
                              bool vertical, HDC dc, int fontH, int titleH) {
    const int pad = sx(12);
    const int gap = sx(8);
    const int btnH = std::max(sx(26), fontH + sx(10));
    const int rowH = std::max(btnH, titleH + sx(6));
    const int left = inner.left + pad;
    const int right = inner.right - pad;
    int x = left;
    const int y = inner.top + pad;

    if (ui.back) {
        const int backW =
            std::max(sx(120), measureTextWidth(dc, m_font, L"‹ К списку намазов")
                                  + sx(24));
        MoveWindow(ui.back, x, y + (rowH - btnH) / 2, backW, btnH, TRUE);
        x += backW + sx(10);
    }
    const int counterW = sx(96);
    const int titleW = std::max(sx(60), right - x - counterW - gap);
    MoveWindow(ui.title, x, y, titleW, rowH, TRUE);
    MoveWindow(ui.counter, right - counterW, y, counterW, rowH, TRUE);

    const int progressY = y + rowH + sx(8);
    const int progressH = sx(16);
    MoveWindow(ui.progress, left, progressY, right - left, progressH, TRUE);

    const int controlsY = inner.bottom - pad - btnH;
    const int prevW = sx(112);
    const int nextW = sx(142);
    MoveWindow(ui.prev, left, controlsY, prevW, btnH, TRUE);
    MoveWindow(ui.next, right - nextW, controlsY, nextW, btnH, TRUE);

    const int contentTop = progressY + progressH + sx(10);
    const int contentBottom = controlsY - sx(10);
    const int contentH = std::max(sx(80), contentBottom - contentTop);
    const int contentW = std::max(sx(100), right - left);

    if (images.empty()) {
        ShowWindow(ui.image1, SW_HIDE);
        ShowWindow(ui.image2, SW_HIDE);
        MoveWindow(ui.text, left, contentTop, contentW, contentH, TRUE);
        return;
    }
    const int paneW =
        std::clamp(contentW * 38 / 100, sx(230), sx(400));
    ShowWindow(ui.image1, SW_SHOW);
    if (images.size() >= 2) {
        ShowWindow(ui.image2, SW_SHOW);
        if (vertical) {
            const int half = (contentH - sx(8)) / 2;
            MoveWindow(ui.image1, left, contentTop, paneW, half, TRUE);
            MoveWindow(ui.image2, left, contentTop + half + sx(8), paneW,
                       contentH - half - sx(8), TRUE);
        } else {
            const int half = (paneW - sx(8)) / 2;
            MoveWindow(ui.image1, left, contentTop, half, contentH, TRUE);
            MoveWindow(ui.image2, left + half + sx(8), contentTop,
                       paneW - half - sx(8), contentH, TRUE);
        }
        setImageBitmap(ui.image1, images[0]);
        setImageBitmap(ui.image2, images[1]);
    } else {
        ShowWindow(ui.image2, SW_HIDE);
        MoveWindow(ui.image1, left, contentTop, paneW, contentH, TRUE);
        setImageBitmap(ui.image1, images[0]);
    }
    const int textX = left + paneW + sx(12);
    MoveWindow(ui.text, textX, contentTop, std::max<int>(sx(120), right - textX),
               contentH, TRUE);
}

void MainWindow::layoutPositions(const RECT &inner, HDC dc, int fontH,
                                 int titleH) {
    const int contentTop =
        layoutHeading(inner, m_posTitle, m_posSubtitle, dc, fontH, titleH);
    const int pad = sx(12);
    const int gap = sx(12);
    const int contentBottom = inner.bottom - pad;
    const int contentH = std::max(sx(100), contentBottom - contentTop);
    const int innerW = inner.right - inner.left;
    const int leftW = std::clamp(innerW * 42 / 100, sx(300), sx(470));
    MoveWindow(m_posList, inner.left + pad, contentTop, leftW, contentH, TRUE);
    ListView_SetIconSpacing(m_posList, sx(106), sx(118));

    const int dx = inner.left + pad + leftW + gap;
    const int dw = std::max<int>(sx(200), inner.right - pad - dx);
    const int imgW = std::clamp(dw * 40 / 100, sx(200), sx(310));
    MoveWindow(m_posImage, dx, contentTop, imgW, contentH, TRUE);
    const int textX = dx + imgW + gap;
    const int textW = std::max<int>(sx(120), dx + dw - textX);
    const int nameH = titleH + sx(6);
    MoveWindow(m_posName, textX, contentTop, textW, nameH, TRUE);
    MoveWindow(m_posText, textX, contentTop + nameH + sx(6), textW,
               std::max(sx(80), contentH - nameH - sx(6)), TRUE);
    if (!m_guide->positions().empty()) {
        const int idx = std::clamp(m_positionSelected, 0,
                                   static_cast<int>(m_guide->positions().size()) - 1);
        setImageBitmap(m_posImage, m_guide->positions()[static_cast<size_t>(idx)].imageKey);
    }
}

void MainWindow::layoutAbout(const RECT &inner, HDC dc, int fontH, int titleH) {
    const int contentTop =
        layoutHeading(inner, m_aboutTitleBar, m_aboutSubtitle, dc, fontH, titleH);
    const int pad = sx(12);
    const int gap = sx(12);
    const int contentBottom = inner.bottom - pad;
    const int contentH = std::max(sx(100), contentBottom - contentTop);
    const int innerW = inner.right - inner.left;
    const int leftW = std::clamp(innerW * 42 / 100, sx(300), sx(440));
    MoveWindow(m_aboutList, inner.left + pad, contentTop, leftW, contentH, TRUE);
    const int col0 = std::max(sx(120), leftW * 52 / 100);
    ListView_SetColumnWidth(m_aboutList, 0, col0);
    ListView_SetColumnWidth(m_aboutList, 1,
                            std::max(sx(80), leftW - col0 - sx(8)));
    const int dx = inner.left + pad + leftW + gap;
    const int dw = std::max<int>(sx(180), inner.right - pad - dx);
    MoveWindow(m_aboutText, dx, contentTop, dw, contentH, TRUE);
}

void MainWindow::layout() {
    if (!m_hwnd || !m_tab || !m_status) return;
    RECT client{};
    GetClientRect(m_hwnd, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    RECT statusRect{};
    GetWindowRect(m_status, &statusRect);
    int statusHeight = statusRect.bottom - statusRect.top;
    if (statusHeight <= 0) statusHeight = sx(24);
    MoveWindow(m_status, 0, height - statusHeight, width, statusHeight, TRUE);
    {
        int parts[2] = {std::max(sx(60), width - sx(190)), -1};
        SendMessageW(m_status, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(parts));
    }

    const int tabX = sx(8);
    const int tabY = sx(4);
    const int tabW = std::max(sx(100), width - tabX * 2);
    const int tabH = std::max(sx(100), height - statusHeight - tabY - sx(4));
    MoveWindow(m_tab, tabX, tabY, tabW, tabH, TRUE);

    RECT content{0, 0, tabW, tabH};
    TabCtrl_AdjustRect(m_tab, FALSE, &content);
    POINT origin{content.left, content.top};
    MapWindowPoints(m_tab, m_hwnd, &origin, 1);
    const int cx = origin.x;
    const int cy = origin.y;
    const int cw =
        std::max(sx(50), static_cast<int>(content.right - content.left));
    const int ch =
        std::max(sx(50), static_cast<int>(content.bottom - content.top));
    if (m_pagePanel) MoveWindow(m_pagePanel, cx, cy, cw, ch, TRUE);
    const RECT inner{cx, cy, cx + cw, cy + ch};

    HDC dc = GetDC(m_hwnd);
    const int fontH = measureFontHeight(dc, m_font);
    const int titleH = measureFontHeight(dc, m_titleFont);

    switch (m_tabIndex) {
    case 0:
        if (m_prayerStepView) {
            layoutPlayer(inner, m_player, prayerImages(), prayerImagesVertical(),
                         dc, fontH, titleH);
        } else {
            layoutPrayersList(inner, dc, fontH, titleH);
        }
        break;
    case 1:
        layoutPlayer(inner, m_wudu, wuduImages(), wuduImagesVertical(), dc,
                     fontH, titleH);
        break;
    case 2:
        layoutPositions(inner, dc, fontH, titleH);
        break;
    case 3:
        layoutAbout(inner, dc, fontH, titleH);
        break;
    case 4:
        layoutSimplePage(inner, m_formTitle, m_formSubtitle, m_formText, dc,
                         fontH, titleH);
        break;
    case 5:
        layoutSimplePage(inner, m_suraTitle, m_suraSubtitle, m_suraText, dc,
                         fontH, titleH);
        break;
    default:
        break;
    }
    if (dc) ReleaseDC(m_hwnd, dc);

    m_minTrackWidth = sx(920);
    m_minTrackHeight = sx(650);
    updateStatusBar();
}

void MainWindow::populatePrayerList() {
    if (!m_prayerList) return;
    m_suppressListEvents = true;
    ListView_DeleteAllItems(m_prayerList);
    const auto &prayers = m_guide->prayers();
    for (size_t i = 0; i < prayers.size(); ++i) {
        const PrayerInfo &prayer = prayers[i];
        addListRow(m_prayerList, static_cast<int>(i),
                   {wide(prayer.name), wide(prayer.rakaats), wide(prayer.duration)});
        setListItemData(m_prayerList, static_cast<int>(i),
                        static_cast<LPARAM>(i));
    }
    selectListRow(m_prayerList, m_prayerSelected);
    m_suppressListEvents = false;
}

void MainWindow::populatePositionsList() {
    if (!m_posList) return;
    m_suppressListEvents = true;
    ListView_DeleteAllItems(m_posList);
    if (m_positionImageList) {
        ListView_SetImageList(m_posList, nullptr, LVSIL_NORMAL);
        ImageList_Destroy(m_positionImageList);
        m_positionImageList = nullptr;
    }
    const auto &positions = m_guide->positions();
    const int thumb = sx(88);
    m_positionImageList = ImageList_Create(
        thumb, thumb, ILC_COLOR32 | ILC_MASK,
        std::max(1, static_cast<int>(positions.size())), 1);
    for (size_t i = 0; i < positions.size(); ++i) {
        int imageIndex = -1;
        if (m_positionImageList) {
            int w = 0, h = 0;
            std::vector<unsigned char> rgba;
            if (m_guide->loadImageRgba(positions[i].imageKey, w, h, rgba)) {
                HBITMAP bmp = createAlphaBitmap(rgba, w, h, thumb, thumb);
                if (bmp) {
                    imageIndex = ImageList_Add(m_positionImageList, bmp, nullptr);
                    DeleteObject(bmp);
                }
            }
        }
        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<wchar_t *>(wide(positions[i].name).c_str());
        item.iImage = imageIndex;
        item.lParam = static_cast<LPARAM>(i);
        ListView_InsertItem(m_posList, &item);
    }
    if (m_positionImageList) {
        ListView_SetImageList(m_posList, m_positionImageList, LVSIL_NORMAL);
    }
    m_positionSelected = std::clamp(
        m_positionSelected, 0,
        std::max(0, static_cast<int>(positions.size()) - 1));
    selectListRow(m_posList, m_positionSelected);
    m_suppressListEvents = false;
}

void MainWindow::populateAboutList() {
    if (!m_aboutList) return;
    m_suppressListEvents = true;
    ListView_DeleteAllItems(m_aboutList);
    const auto &articles = m_guide->articles();
    for (size_t i = 0; i < articles.size(); ++i) {
        addListRow(m_aboutList, static_cast<int>(i),
                   {wide(articles[i].title), wide(articles[i].subtitle)});
        setListItemData(m_aboutList, static_cast<int>(i),
                        static_cast<LPARAM>(i));
    }
    m_articleSelected = std::clamp(
        m_articleSelected, 0,
        std::max(0, static_cast<int>(articles.size()) - 1));
    selectListRow(m_aboutList, m_articleSelected);
    m_suppressListEvents = false;
}

void MainWindow::updatePrayerDetail() {
    const auto &prayers = m_guide->prayers();
    if (prayers.empty() || !m_prayerDetail) return;
    m_prayerSelected = std::clamp(
        m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
    applyTextDocument(m_prayerDetail,
                      buildPrayerDetailDocument(prayers[static_cast<size_t>(m_prayerSelected)]),
                      m_systemFace);
}

void MainWindow::updatePositionsDetail() {
    const auto &positions = m_guide->positions();
    if (positions.empty()) return;
    m_positionSelected = std::clamp(
        m_positionSelected, 0, static_cast<int>(positions.size()) - 1);
    const PositionInfo &position = positions[static_cast<size_t>(m_positionSelected)];
    setControlText(m_posName, wide(position.name));
    if (m_posText) {
        applyTextDocument(m_posText, buildPositionDocument(position),
                          m_systemFace);
    }
    setImageBitmap(m_posImage, position.imageKey);
    updateStatusBar();
}

void MainWindow::updateArticleContent() {
    const auto &articles = m_guide->articles();
    if (articles.empty() || !m_aboutText) return;
    m_articleSelected = std::clamp(
        m_articleSelected, 0, static_cast<int>(articles.size()) - 1);
    applyTextDocument(m_aboutText,
                      buildArticleDocument(articles[static_cast<size_t>(m_articleSelected)]),
                      m_systemFace);
}

void MainWindow::applyInitialDocuments() {
    if (m_formText) {
        applyTextDocument(m_formText,
                          buildFormulasDocument(m_guide->formulas()),
                          m_systemFace);
    }
    if (m_suraText) {
        applyTextDocument(m_suraText, buildSurahsDocument(m_guide->surahs()),
                          m_systemFace);
    }
    updatePrayerDetail();
    updatePositionsDetail();
    updateArticleContent();
}

const std::vector<std::string> &MainWindow::prayerImages() const {
    static const std::vector<std::string> empty;
    const auto &prayers = m_guide->prayers();
    if (m_prayerFinished || m_prayerSelected < 0
        || m_prayerSelected >= static_cast<int>(prayers.size())) {
        return empty;
    }
    const auto &steps = prayers[static_cast<size_t>(m_prayerSelected)].steps;
    if (m_prayerStep < 0 || m_prayerStep >= static_cast<int>(steps.size())) {
        return empty;
    }
    return steps[static_cast<size_t>(m_prayerStep)].imageKeys;
}

bool MainWindow::prayerImagesVertical() const {
    const auto &prayers = m_guide->prayers();
    if (m_prayerFinished || m_prayerSelected < 0
        || m_prayerSelected >= static_cast<int>(prayers.size())) {
        return false;
    }
    const auto &steps = prayers[static_cast<size_t>(m_prayerSelected)].steps;
    if (m_prayerStep < 0 || m_prayerStep >= static_cast<int>(steps.size())) {
        return false;
    }
    return steps[static_cast<size_t>(m_prayerStep)].vertical;
}

const std::vector<std::string> &MainWindow::wuduImages() const {
    static const std::vector<std::string> empty;
    if (m_wuduFinished) return empty;
    const auto &steps = m_guide->taharatSteps();
    if (m_wuduStep < 0 || m_wuduStep >= static_cast<int>(steps.size())) {
        return empty;
    }
    return steps[static_cast<size_t>(m_wuduStep)].imageKeys;
}

bool MainWindow::wuduImagesVertical() const {
    const auto &steps = m_guide->taharatSteps();
    if (m_wuduFinished || m_wuduStep < 0
        || m_wuduStep >= static_cast<int>(steps.size())) {
        return false;
    }
    return steps[static_cast<size_t>(m_wuduStep)].vertical;
}

void MainWindow::updatePrayerStepView() {
    const auto &prayers = m_guide->prayers();
    if (prayers.empty()) return;
    m_prayerSelected = std::clamp(
        m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
    const PrayerInfo &prayer = prayers[static_cast<size_t>(m_prayerSelected)];
    const int total = static_cast<int>(prayer.steps.size());
    setControlText(m_player.title, wide(prayer.name));
    if (total == 0) {
        setControlText(m_player.counter, L"");
        if (m_player.progress) {
            SendMessageW(m_player.progress, PBM_SETRANGE32, 0, 1);
            SendMessageW(m_player.progress, PBM_SETPOS, 0, 0);
        }
        EnableWindow(m_player.prev, FALSE);
        EnableWindow(m_player.next, FALSE);
        applyTextDocument(m_player.text, buildFinishDocument("Данные не найдены."),
                          m_systemFace);
        return;
    }
    m_prayerStep = std::clamp(m_prayerStep, 0, total - 1);
    const std::wstring counter =
        std::to_wstring(m_prayerFinished ? total : m_prayerStep + 1) + L" / "
        + std::to_wstring(total);
    setControlText(m_player.counter, counter.c_str());
    if (m_player.progress) {
        SendMessageW(m_player.progress, PBM_SETRANGE32, 0, total);
        SendMessageW(m_player.progress, PBM_SETPOS,
                     static_cast<WPARAM>(m_prayerFinished ? total : m_prayerStep + 1),
                     0);
    }
    EnableWindow(m_player.prev,
                 (m_prayerFinished || m_prayerStep > 0) ? TRUE : FALSE);
    EnableWindow(m_player.next, TRUE);
    if (m_prayerFinished) {
        setControlText(m_player.next, L"Готово");
        applyTextDocument(
            m_player.text,
            buildFinishDocument(m_guide->text("namaz.last_info_title",
                                              "Намаз завершен")),
            m_systemFace);
    } else {
        setControlText(m_player.next,
                       m_prayerStep == total - 1 ? L"Завершить" : L"Далее ›");
        applyTextDocument(m_player.text,
                          buildStepDocument(prayer.steps[static_cast<size_t>(m_prayerStep)]),
                          m_systemFace);
    }
}

void MainWindow::updateWuduView() {
    const auto &steps = m_guide->taharatSteps();
    const int total = static_cast<int>(steps.size());
    if (total <= 0) return;
    setControlText(m_wudu.title,
                   wide(m_guide->text("taharat.wudu_title", "Омовение (Вуду)")));
    m_wuduStep = std::clamp(m_wuduStep, 0, total - 1);
    const std::wstring counter =
        std::to_wstring(m_wuduFinished ? total : m_wuduStep + 1) + L" / "
        + std::to_wstring(total);
    setControlText(m_wudu.counter, counter.c_str());
    if (m_wudu.progress) {
        SendMessageW(m_wudu.progress, PBM_SETRANGE32, 0, total);
        SendMessageW(m_wudu.progress, PBM_SETPOS,
                     static_cast<WPARAM>(m_wuduFinished ? total : m_wuduStep + 1),
                     0);
    }
    EnableWindow(m_wudu.prev, (m_wuduFinished || m_wuduStep > 0) ? TRUE : FALSE);
    EnableWindow(m_wudu.next, TRUE);
    if (m_wuduFinished) {
        setControlText(m_wudu.next, L"Готово");
        applyTextDocument(m_wudu.text,
                          buildFinishDocument("Омовение завершено"), m_systemFace);
    } else {
        setControlText(m_wudu.next,
                       m_wuduStep == total - 1 ? L"Завершить" : L"Далее ›");
        applyTextDocument(m_wudu.text,
                          buildStepDocument(steps[static_cast<size_t>(m_wuduStep)]),
                          m_systemFace);
    }
}

void MainWindow::setImageBitmap(HWND control, const std::string &key) {
    if (!control || key.empty()) return;
    RECT rc{};
    if (!GetClientRect(control, &rc)) return;
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w <= 2 || h <= 2) return;
    ImageSlot &slot = m_imageSlots[control];
    if (slot.key == key && slot.width == w && slot.height == h) return;
    int srcW = 0, srcH = 0;
    std::vector<unsigned char> rgba;
    if (!m_guide->loadImageRgba(key, srcW, srcH, rgba)) return;
    HBITMAP bmp =
        createCompositeBitmap(rgba, srcW, srcH, w, h, GetSysColor(COLOR_WINDOW));
    if (!bmp) return;
    HBITMAP old = reinterpret_cast<HBITMAP>(SendMessageW(
        control, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(bmp)));
    if (old) DeleteObject(old);
    slot.key = key;
    slot.width = w;
    slot.height = h;
    slot.bitmap = bmp;
}

void MainWindow::clearImageBitmaps() {
    for (auto &entry : m_imageSlots) {
        if (entry.second.bitmap) {
            DeleteObject(entry.second.bitmap);
            entry.second.bitmap = nullptr;
        }
    }
    m_imageSlots.clear();
}

void MainWindow::refreshActiveTab() {
    updateTabVisibility();
    layout();
    updateMenuChecks();
    refreshWindowTitle();
}

void MainWindow::refreshWindowTitle() {
    SetWindowTextW(m_hwnd, kWindowTitle);
}

void MainWindow::showTab(int index, bool focusTab) {
    m_tabIndex = std::clamp(index, 0, 5);
    if (m_tab) TabCtrl_SetCurSel(m_tab, m_tabIndex);
    refreshActiveTab();
    if (!focusTab) return;
    switch (m_tabIndex) {
    case 0:
        if (m_prayerStepView && m_player.next) SetFocus(m_player.next);
        else if (m_prayerList) SetFocus(m_prayerList);
        break;
    case 1:
        if (m_wudu.next) SetFocus(m_wudu.next);
        break;
    case 2:
        if (m_posList) SetFocus(m_posList);
        break;
    case 3:
        if (m_aboutList) SetFocus(m_aboutList);
        break;
    case 4:
        if (m_formText) SetFocus(m_formText);
        break;
    case 5:
        if (m_suraText) SetFocus(m_suraText);
        break;
    default:
        break;
    }
}

void MainWindow::updateMenuChecks() {
    if (!m_menu) return;
    const bool openLast = m_settings && m_settings->openLastPosition;
    CheckMenuItem(m_menu, IDM_TOGGLE_OPEN_LAST,
                  MF_BYCOMMAND | (openLast ? MF_CHECKED : MF_UNCHECKED));
    const int tabIds[6] = {IDM_TAB_NAMAZ, IDM_TAB_WUDU, IDM_TAB_POSITIONS,
                           IDM_TAB_ABOUT, IDM_TAB_FORMULAS, IDM_TAB_SURAHS};
    for (int i = 0; i < 6; ++i) {
        CheckMenuItem(m_menu, tabIds[i],
                      MF_BYCOMMAND | (i == m_tabIndex ? MF_CHECKED : MF_UNCHECKED));
    }
    DrawMenuBar(m_hwnd);
}

void MainWindow::updateStatusBar() {
    if (!m_status) return;
    std::wstring text;
    if (m_tabIndex == 0) {
        if (m_prayerStepView) {
            const auto &prayers = m_guide->prayers();
            if (!prayers.empty()) {
                const PrayerInfo &prayer =
                    prayers[static_cast<size_t>(std::clamp(
                        m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1))];
                const int total = static_cast<int>(prayer.steps.size());
                text = wide(prayer.name);
                if (m_prayerFinished) {
                    text += L" · Намаз завершён";
                } else if (total > 0
                           && m_prayerStep >= 0 && m_prayerStep < total) {
                    const GuideStep &step = prayer.steps[static_cast<size_t>(m_prayerStep)];
                    text += L" · шаг " + std::to_wstring(m_prayerStep + 1)
                        + L" из " + std::to_wstring(total) + L" · ";
                    if (!step.label.empty()) text += wide(step.label) + L": ";
                    text += wide(step.title);
                    text += L"  ·  стрелки — шаги";
                }
            }
        } else {
            text = L"Выберите намаз и нажмите «Начать обучение»";
        }
    } else if (m_tabIndex == 1) {
        const auto &steps = m_guide->taharatSteps();
        const int total = static_cast<int>(steps.size());
        text = L"Омовение";
        if (m_wuduFinished) {
            text += L" · завершено";
        } else if (total > 0 && m_wuduStep >= 0 && m_wuduStep < total) {
            const GuideStep &step = steps[static_cast<size_t>(m_wuduStep)];
            text += L" · шаг " + std::to_wstring(m_wuduStep + 1) + L" из "
                + std::to_wstring(total) + L" · " + wide(step.title)
                + L"  ·  стрелки — шаги";
        }
    } else if (m_tabIndex == 2) {
        text = L"Позы намаза · " + std::to_wstring(m_guide->positions().size())
            + L" позиций";
        const auto &positions = m_guide->positions();
        if (!positions.empty()) {
            const int idx = std::clamp(m_positionSelected, 0,
                                       static_cast<int>(positions.size()) - 1);
            text += L" · выбрано: " + wide(positions[static_cast<size_t>(idx)].name);
        }
    } else if (m_tabIndex == 3) {
        text = L"Все о намазе · " + std::to_wstring(m_guide->articles().size())
            + L" тем";
    } else if (m_tabIndex == 4) {
        text = L"Произносимые формулы · "
            + std::to_wstring(m_guide->formulas().size()) + L" текстов";
    } else {
        text = L"Короткие суры · " + std::to_wstring(m_guide->surahs().size())
            + L" суры";
    }
    SendMessageW(m_status, SB_SETTEXTW, 0,
                 reinterpret_cast<LPARAM>(text.c_str()));
    const std::wstring version = std::wstring(L"Salaat Guide ") + kAppVersion;
    SendMessageW(m_status, SB_SETTEXTW, 1,
                 reinterpret_cast<LPARAM>(version.c_str()));
}

void MainWindow::openPrayer(int index) {
    const auto &prayers = m_guide->prayers();
    if (prayers.empty()) return;
    index = std::clamp(index, 0, static_cast<int>(prayers.size()) - 1);
    m_prayerSelected = index;
    m_prayerStep = 0;
    m_prayerFinished = false;
    m_prayerStepView = true;
    if (m_tabIndex != 0) {
        m_tabIndex = 0;
        if (m_tab) TabCtrl_SetCurSel(m_tab, 0);
    }
    if (m_prayerList) selectListRow(m_prayerList, m_prayerSelected);
    updatePrayerStepView();
    refreshActiveTab();
    if (m_player.next) SetFocus(m_player.next);
}

void MainWindow::openPrayerByKey(const std::string &key) {
    const int index = m_guide->prayerIndex(key);
    if (index >= 0) openPrayer(index);
}

void MainWindow::backToPrayerList() {
    m_prayerStepView = false;
    m_prayerFinished = false;
    updatePrayerDetail();
    refreshActiveTab();
    if (m_prayerList) SetFocus(m_prayerList);
}

void MainWindow::prayerStepNext() {
    if (!(m_tabIndex == 0 && m_prayerStepView)) return;
    const auto &prayers = m_guide->prayers();
    if (prayers.empty()) return;
    const int total = static_cast<int>(
        prayers[static_cast<size_t>(std::clamp(
            m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1))].steps.size());
    if (total <= 0) return;
    if (m_prayerFinished) {
        backToPrayerList();
        return;
    }
    if (m_prayerStep < total - 1) {
        ++m_prayerStep;
        m_prayerFinished = false;
    } else {
        m_prayerFinished = true;
    }
    updatePrayerStepView();
    refreshActiveTab();
}

void MainWindow::prayerStepPrev() {
    if (!(m_tabIndex == 0 && m_prayerStepView)) return;
    if (m_prayerFinished) {
        m_prayerFinished = false;
    } else if (m_prayerStep > 0) {
        --m_prayerStep;
    }
    updatePrayerStepView();
    refreshActiveTab();
}

void MainWindow::wuduStepNext() {
    if (m_tabIndex != 1) return;
    const int total = static_cast<int>(m_guide->taharatSteps().size());
    if (total <= 0) return;
    if (m_wuduFinished) {
        finishWudu();
        return;
    }
    if (m_wuduStep < total - 1) {
        ++m_wuduStep;
        m_wuduFinished = false;
    } else {
        m_wuduFinished = true;
    }
    updateWuduView();
    refreshActiveTab();
}

void MainWindow::wuduStepPrev() {
    if (m_tabIndex != 1) return;
    if (m_wuduFinished) {
        m_wuduFinished = false;
    } else if (m_wuduStep > 0) {
        --m_wuduStep;
    }
    updateWuduView();
    refreshActiveTab();
}

void MainWindow::finishWudu() {
    m_wuduFinished = false;
    m_wuduStep = 0;
    updateWuduView();
    m_prayerStepView = false;
    m_prayerFinished = false;
    updatePrayerDetail();
    showTab(0, true);
}

void MainWindow::executeCommand(int id) {
    if (!m_settings) return;
    if (id == IDM_EXIT) {
        PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
        return;
    }
    if (id >= IDM_PRAYER_FAJR && id <= IDM_PRAYER_VITIR) {
        const int index = id - IDM_PRAYER_FAJR;
        const auto &keys = GuideData::prayerKeys();
        if (index >= 0 && index < static_cast<int>(keys.size())) {
            openPrayerByKey(keys[static_cast<size_t>(index)]);
        }
        return;
    }
    if (id == IDM_BACK_TO_LIST) {
        m_prayerStepView = false;
        m_prayerFinished = false;
        updatePrayerDetail();
        showTab(0, true);
        return;
    }
    if (id >= IDM_TAB_NAMAZ && id <= IDM_TAB_SURAHS) {
        showTab(id - IDM_TAB_NAMAZ, true);
        return;
    }
    if (id == IDM_TOGGLE_OPEN_LAST) {
        m_settings->openLastPosition = !m_settings->openLastPosition;
        updateMenuChecks();
        saveSettings();
        return;
    }
    if (id == IDM_ABOUT) {
        showAboutDialog(m_instance, m_hwnd);
        return;
    }
}

void MainWindow::saveSettings() {
    if (!m_settings || m_settingsPath.empty()) return;
    m_settings->save(m_settingsPath);
}

void MainWindow::saveWindowState() {
    if (!m_hwnd || !m_settings) return;
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    RECT rect{};
    bool maximized = false;
    if (GetWindowPlacement(m_hwnd, &placement)) {
        maximized = placement.showCmd == SW_SHOWMAXIMIZED;
        if (placement.showCmd == SW_SHOWMINIMIZED
            || placement.showCmd == SW_SHOWMAXIMIZED) {
            rect = placement.rcNormalPosition;
        } else if (!GetWindowRect(m_hwnd, &rect)) {
            rect = placement.rcNormalPosition;
        }
    } else if (!GetWindowRect(m_hwnd, &rect)) {
        return;
    }
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    if (width >= 900 && height >= 620) {
        m_settings->windowSaved = true;
        m_settings->windowX = rect.left;
        m_settings->windowY = rect.top;
        m_settings->windowW = width;
        m_settings->windowH = height;
        m_settings->windowMaximized = maximized;
    }
    m_settings->activeTab = m_tabIndex;
    const auto &prayers = m_guide->prayers();
    if (!prayers.empty()) {
        const int idx = std::clamp(m_prayerSelected, 0,
                                   static_cast<int>(prayers.size()) - 1);
        m_settings->lastPrayer = prayers[static_cast<size_t>(idx)].key;
    }
    m_settings->lastPrayerStep = m_prayerStep;
    m_settings->lastPrayerInSteps = m_prayerStepView;
    m_settings->lastWuduStep = m_wuduStep;
    m_settings->clamp();
    saveSettings();
}

bool MainWindow::preTranslate(MSG &message) {
    if (message.message != WM_KEYDOWN && message.message != WM_SYSKEYDOWN) {
        return false;
    }
    if (message.wParam == VK_F1) {
        showAboutDialog(m_instance, m_hwnd);
        return true;
    }
    const bool inPrayerStep = m_tabIndex == 0 && m_prayerStepView;
    const bool inWudu = m_tabIndex == 1;
    if (inPrayerStep || inWudu) {
        if (message.wParam == VK_LEFT) {
            if (inPrayerStep) prayerStepPrev();
            else wuduStepPrev();
            return true;
        }
        if (message.wParam == VK_RIGHT) {
            if (inPrayerStep) prayerStepNext();
            else wuduStepNext();
            return true;
        }
        if (message.wParam == VK_RETURN) {
            HWND focus = GetFocus();
            if ((inPrayerStep && focus == m_player.text)
                || (inWudu && focus == m_wudu.text)) {
                if (inPrayerStep) prayerStepNext();
                else wuduStepNext();
                return true;
            }
        }
        if (message.wParam == VK_ESCAPE && inPrayerStep) {
            backToPrayerList();
            return true;
        }
    }
    return false;
}

LRESULT MainWindow::handleNotify(LPARAM lParam) {
    NMHDR *header = reinterpret_cast<NMHDR *>(lParam);
    if (!header) return 0;
    if (header->hwndFrom == m_tab && header->code == TCN_SELCHANGE) {
        showTab(TabCtrl_GetCurSel(m_tab), true);
        return 0;
    }
    if (header->hwndFrom == m_prayerList) {
        if (header->code == LVN_ITEMCHANGED) {
            if (m_suppressListEvents) return 0;
            auto *changed = reinterpret_cast<NMLISTVIEW *>(lParam);
            if ((changed->uChanged & LVIF_STATE)
                && (changed->uNewState & LVIS_SELECTED)
                && !(changed->uOldState & LVIS_SELECTED)) {
                const int index = listItemIndex(m_prayerList, changed->iItem);
                if (index >= 0 && index != m_prayerSelected) {
                    m_prayerSelected = index;
                    updatePrayerDetail();
                    updateStatusBar();
                }
            }
            return 0;
        }
        if (header->code == NM_DBLCLK || header->code == NM_RETURN) {
            const int row = ListView_GetNextItem(m_prayerList, -1, LVNI_SELECTED);
            const int index = listItemIndex(m_prayerList, row);
            if (index >= 0) openPrayer(index);
            return 0;
        }
        return 0;
    }
    if (header->hwndFrom == m_posList) {
        if (header->code == LVN_ITEMCHANGED) {
            if (m_suppressListEvents) return 0;
            auto *changed = reinterpret_cast<NMLISTVIEW *>(lParam);
            if ((changed->uChanged & LVIF_STATE)
                && (changed->uNewState & LVIS_SELECTED)
                && !(changed->uOldState & LVIS_SELECTED)) {
                const int index = listItemIndex(m_posList, changed->iItem);
                if (index >= 0) {
                    m_positionSelected = index;
                    updatePositionsDetail();
                }
            }
            return 0;
        }
        return 0;
    }
    if (header->hwndFrom == m_aboutList) {
        if (header->code == LVN_ITEMCHANGED) {
            if (m_suppressListEvents) return 0;
            auto *changed = reinterpret_cast<NMLISTVIEW *>(lParam);
            if ((changed->uChanged & LVIF_STATE)
                && (changed->uNewState & LVIS_SELECTED)
                && !(changed->uOldState & LVIS_SELECTED)) {
                const int index = listItemIndex(m_aboutList, changed->iItem);
                if (index >= 0) {
                    m_articleSelected = index;
                    updateArticleContent();
                    updateStatusBar();
                }
            }
            return 0;
        }
        return 0;
    }
    return 0;
}

LRESULT MainWindow::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        return onCreate() ? 0 : -1;
    case WM_ERASEBKGND: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        RECT rc{};
        GetClientRect(m_hwnd, &rc);
        FillRect(dc, &rc, GetSysColorBrush(COLOR_BTNFACE));
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetBkColor(dc, GetSysColor(COLOR_WINDOW));
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_SIZE:
        onSize(LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_GETMINMAXINFO: {
        auto *info = reinterpret_cast<MINMAXINFO *>(lParam);
        info->ptMinTrackSize.x = m_minTrackWidth;
        info->ptMinTrackSize.y = m_minTrackHeight;
        return 0;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        const int notification = HIWORD(wParam);
        if (id == IDC_PRAYER_START && notification == BN_CLICKED) {
            openPrayer(m_prayerSelected);
            return 0;
        }
        if (id == IDC_STEP_BACK && notification == BN_CLICKED) {
            backToPrayerList();
            return 0;
        }
        if (id == IDC_STEP_PREV && notification == BN_CLICKED) {
            prayerStepPrev();
            return 0;
        }
        if (id == IDC_STEP_NEXT && notification == BN_CLICKED) {
            prayerStepNext();
            return 0;
        }
        if (id == IDC_WUDU_PREV && notification == BN_CLICKED) {
            wuduStepPrev();
            return 0;
        }
        if (id == IDC_WUDU_NEXT && notification == BN_CLICKED) {
            wuduStepNext();
            return 0;
        }
        if (id == IDM_EXIT
            || (id >= IDM_PRAYER_FAJR && id <= IDM_BACK_TO_LIST)
            || (id >= IDM_TAB_NAMAZ && id <= IDM_TAB_SURAHS)
            || id == IDM_TOGGLE_OPEN_LAST || id == IDM_ABOUT) {
            executeCommand(id);
            return 0;
        }
        break;
    }
    case WM_NOTIFY:
        return handleNotify(lParam);
    case WM_CLOSE:
        DestroyWindow(m_hwnd);
        return 0;
    case WM_DESTROY:
        onDestroy();
        PostQuitMessage(0);
        return 0;
    default:
        if (message == showWindowMessage() && message != 0) {
            if (IsIconic(m_hwnd)) ShowWindow(m_hwnd, SW_RESTORE);
            else ShowWindow(m_hwnd, SW_SHOW);
            SetForegroundWindow(m_hwnd);
            return 0;
        }
        break;
    }
    return DefWindowProcW(m_hwnd, message, wParam, lParam);
}
