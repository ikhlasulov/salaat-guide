#include "mainwindow.h"

#include "images.h"
#include "resource.h"
#include "util.h"
#include "version.h"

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
#ifndef TVS_NOHSCROLL
#define TVS_NOHSCROLL 0x8000
#endif

namespace {

const wchar_t *const kWindowTitle = L"Salaat Guide — Намаз";
const wchar_t *const kAppVersion = APP_VERSION;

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
        LR_DEFAULTCOLOR | LR_SHARED));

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
    int screenDpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen) ReleaseDC(nullptr, screen);
    if (screenDpi < 72 || screenDpi > 480) screenDpi = 96;
    int width = MulDiv(m_settings->windowW, screenDpi, 96);
    int height = MulDiv(m_settings->windowH, screenDpi, 96);
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    if (m_settings->windowSaved && m_settings->windowW >= 860
        && m_settings->windowH >= 560) {
        const int savedX = MulDiv(m_settings->windowX, screenDpi, 96);
        const int savedY = MulDiv(m_settings->windowY, screenDpi, 96);
        RECT proposed{savedX, savedY, savedX + width, savedY + height};
        HMONITOR monitor = MonitorFromRect(&proposed, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (monitor && GetMonitorInfoW(monitor, &info)) {
            RECT visible{};
            IntersectRect(&visible, &proposed, &info.rcWork);
            if ((visible.right - visible.left) >= MulDiv(200, screenDpi, 96)
                && (visible.bottom - visible.top) >= MulDiv(120, screenDpi, 96)) {
                x = savedX;
                y = savedY;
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
            x = savedX;
            y = savedY;
        }
    }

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
    const auto &prayers = m_guide->prayers();
    m_prayerLastStep.assign(prayers.size(), 0);
    int prayerIndex = restore ? m_guide->prayerIndex(m_settings->lastPrayer) : 0;
    if (prayerIndex < 0 || prayerIndex >= static_cast<int>(prayers.size())) {
        prayerIndex = 0;
    }
    m_prayerSelected = prayerIndex;
    if (!prayers.empty()) {
        const int total = static_cast<int>(
            prayers[static_cast<size_t>(prayerIndex)].steps.size());
        m_prayerStep = restore && total > 0
            ? std::clamp(m_settings->lastPrayerStep, 0, total - 1)
            : 0;
        m_prayerLastStep[static_cast<size_t>(prayerIndex)] = m_prayerStep;
    }
    m_prayerFinished = false;
    m_wuduStep = restore ? std::clamp(m_settings->lastWuduStep, 0, 8) : 0;
    m_wuduFinished = false;
    m_positionSelected = restore ? std::clamp(m_settings->lastPosition, 0, 7) : 0;
    m_articleSelected = restore ? std::clamp(m_settings->lastArticle, 0, 5) : 0;
    m_aboutSelected = m_articleSelected;

    m_page = PageKind::Overview;
    if (restore) {
        const std::string &page = m_settings->lastPage;
        if (page == "prayer") m_page = PageKind::Prayer;
        else if (page == "wudu") m_page = PageKind::Wudu;
        else if (page == "positions") m_page = PageKind::Positions;
        else if (page == "about") m_page = PageKind::AboutIndex;
        else if (page == "article") m_page = PageKind::Article;
        else if (page == "formulas") m_page = PageKind::Formulas;
        else if (page == "surahs") m_page = PageKind::Surahs;
    }

    if (!m_richEditReady) m_richEditReady = loadRichEditLibrary();
    createControls();
    applyFonts();
    applyZOrder();
    buildTree();
    populatePrayerList();
    populatePositionsList();
    populateAboutList();
    applyInitialDocuments();
    updatePrayerStepView();
    updateWuduView();
    updateArticleContent();
    syncTreeToPage();
    refreshActivePage();

    switch (m_page) {
    case PageKind::Overview:
        if (m_prayerList) SetFocus(m_prayerList);
        break;
    case PageKind::Prayer:
        if (m_player.next) SetFocus(m_player.next);
        break;
    case PageKind::Wudu:
        if (m_wudu.next) SetFocus(m_wudu.next);
        break;
    case PageKind::Positions:
        if (m_posList) SetFocus(m_posList);
        break;
    case PageKind::AboutIndex:
        if (m_aboutList) SetFocus(m_aboutList);
        break;
    case PageKind::Article:
        if (m_articleText) SetFocus(m_articleText);
        break;
    case PageKind::Formulas:
        if (m_formText) SetFocus(m_formText);
        break;
    case PageKind::Surahs:
        if (m_suraText) SetFocus(m_suraText);
        break;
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
    m_deferTextFit = true;
    layout();
    SetTimer(m_hwnd, 2, 180, nullptr);
    RedrawWindow(m_hwnd, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void MainWindow::fitActivePlayerText() {
    if (m_deferTextFit) return;
    if (m_page == PageKind::Prayer) {
        applyPlayerText(m_player, true);
    } else if (m_page == PageKind::Wudu) {
        applyPlayerText(m_wudu, false);
    }
    updateStatusBar();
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

HWND MainWindow::createRichEdit(int id, bool scrollable) {
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS
        | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_NOHIDESEL
        | ES_AUTOVSCROLL;
    HWND control = CreateWindowExW(
        WS_EX_CLIENTEDGE, richEditClassName(), L"",
        style,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance, nullptr);
    if (control) {
        SendMessageW(control, EM_EXLIMITTEXT, 0, 0x7FFFFFFE);
        SendMessageW(control, EM_SETUNDOLIMIT, 0, 0);
        SendMessageW(control, EM_SETEVENTMASK, 0, 0);
        SendMessageW(control, EM_SETREADONLY, TRUE, 0);
        if (!scrollable) ShowScrollBar(control, SB_VERT, FALSE);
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
    // Standard push buttons in the top command bar.
    m_barPrev = createButton(IDM_STEP_PREV, L"‹ Назад");
    m_barNext = createButton(IDM_STEP_NEXT, L"Далее ›");
    m_barRestart = createButton(IDM_RESTART, L"Сначала");
    m_barOverview = createButton(IDM_NAV_OVERVIEW, L"К списку намазов");

    m_tree = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | TVS_HASLINES
            | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS
            | TVS_NOHSCROLL,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TREE)), m_instance,
        nullptr);

    // Standard static control gives the content page an opaque white
    // background without any custom painting.
    m_pagePanel = CreateWindowExW(
        0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SS_WHITERECT, 0, 0, 0, 0,
        m_hwnd, nullptr, m_instance, nullptr);

    // ---- Overview page (prayer list) ------------------------------------
    m_overviewTitle = createStatic(IDC_OVERVIEW_TITLE, L"Намаз",
                                   SS_LEFT | SS_NOPREFIX);
    m_overviewSubtitle = createStatic(IDC_OVERVIEW_SUBTITLE,
                                      L"Пошаговое обучение совершению молитвы",
                                      SS_LEFT | SS_NOPREFIX);
    m_prayerList = createListView(
        IDC_PRAYER_LIST, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    addListColumn(m_prayerList, 0, L"Намаз", 150);
    addListColumn(m_prayerList, 1, L"Ракааты", 70);
    addListColumn(m_prayerList, 2, L"Время", 96);
    m_prayerDetail = createRichEdit(IDC_PRAYER_DETAIL);
    m_prayerStart = createButton(IDC_PRAYER_START, L"Открыть урок");

    // ---- Step player for a prayer ---------------------------------------
    m_player.title = createStatic(IDC_STEP_TITLE, L"",
                                  SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE
                                      | SS_ENDELLIPSIS);
    m_player.counter = createStatic(IDC_STEP_COUNTER, L"",
                                    SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_player.progress = createProgress(IDC_STEP_PROGRESS);
    m_player.image1 = createBitmapStatic(IDC_STEP_IMAGE1);
    m_player.image2 = createBitmapStatic(IDC_STEP_IMAGE2);
    m_player.text = createRichEdit(IDC_STEP_TEXT, false);
    m_player.prev = createButton(IDC_STEP_PREV, L"‹ Назад");
    m_player.restart = createButton(IDC_STEP_RESTART, L"Сначала");
    m_player.next = createButton(IDC_STEP_NEXT, L"Далее ›");

    // ---- Wudu (taharat) player ------------------------------------------
    m_wudu.title = createStatic(IDC_WUDU_TITLE, L"",
                                SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE
                                    | SS_ENDELLIPSIS);
    m_wudu.counter = createStatic(IDC_WUDU_COUNTER, L"",
                                  SS_RIGHT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_wudu.progress = createProgress(IDC_WUDU_PROGRESS);
    m_wudu.image1 = createBitmapStatic(IDC_WUDU_IMAGE1);
    m_wudu.image2 = createBitmapStatic(IDC_WUDU_IMAGE2);
    m_wudu.text = createRichEdit(IDC_WUDU_TEXT, false);
    m_wudu.prev = createButton(IDC_WUDU_PREV, L"‹ Назад");
    m_wudu.restart = createButton(IDC_WUDU_RESTART, L"Сначала");
    m_wudu.next = createButton(IDC_WUDU_NEXT, L"Далее ›");

    // ---- Positions page --------------------------------------------------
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

    // ---- About the prayer: index page -----------------------------------
    m_aboutTitleBar = createStatic(IDC_ABOUT_TITLE_BAR, L"Все о намазе",
                                   SS_LEFT | SS_NOPREFIX);
    m_aboutSubtitle = createStatic(IDC_ABOUT_SUBTITLE, L"Правила и объяснения",
                                   SS_LEFT | SS_NOPREFIX);
    m_aboutList = createListView(
        IDC_ABOUT_LIST, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    addListColumn(m_aboutList, 0, L"Тема", 260);
    addListColumn(m_aboutList, 1, L"О чём", 420);
    m_aboutOpen = createButton(IDC_ABOUT_OPEN, L"Открыть статью");

    // ---- Article page ----------------------------------------------------
    m_articleTitle = createStatic(IDC_ARTICLE_TITLE, L"",
                                  SS_LEFT | SS_NOPREFIX);
    m_articleSubtitle = createStatic(IDC_ARTICLE_SUBTITLE, L"",
                                     SS_LEFT | SS_NOPREFIX);
    m_articleText = createRichEdit(IDC_ARTICLE_TEXT);

    // ---- Formulas page ---------------------------------------------------
    m_formTitle = createStatic(IDC_FORM_TITLE, L"Произносимые формулы",
                               SS_LEFT | SS_NOPREFIX);
    m_formSubtitle = createStatic(
        IDC_FORM_SUBTITLE,
        L"Такбир, сана, ташаххуд, салават и дуа в одном месте.",
        SS_LEFT | SS_NOPREFIX);
    m_formText = createRichEdit(IDC_FORM_TEXT);

    // ---- Short surahs page ----------------------------------------------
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
        m_barPrev, m_barNext, m_barRestart, m_barOverview,
        m_tree, m_status, m_overviewSubtitle, m_prayerList,
        m_prayerDetail, m_prayerStart, m_player.counter, m_player.text,
        m_player.prev, m_player.restart, m_player.next, m_wudu.counter,
        m_wudu.text, m_wudu.prev, m_wudu.restart, m_wudu.next, m_posSubtitle,
        m_posList, m_posText, m_aboutSubtitle, m_aboutList, m_aboutOpen,
        m_articleSubtitle, m_articleText, m_formSubtitle, m_formText,
        m_suraSubtitle, m_suraText,
    };
    for (HWND control : baseControls) {
        if (control) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(m_font), TRUE);
        }
    }
    HWND titleControls[] = {
        m_overviewTitle, m_player.title, m_wudu.title, m_posTitle,
        m_posName, m_aboutTitleBar, m_articleTitle, m_formTitle, m_suraTitle,
    };
    for (HWND control : titleControls) {
        if (control) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(m_titleFont), TRUE);
        }
    }
}

void MainWindow::applyZOrder() {
    std::vector<HWND> bottomToTop;
    auto add = [&bottomToTop](HWND w) {
        if (w) bottomToTop.push_back(w);
    };
    add(m_status);
    add(m_tree);
    add(m_pagePanel);

    add(m_overviewTitle);
    add(m_overviewSubtitle);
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
    add(m_articleTitle);
    add(m_articleSubtitle);
    add(m_formTitle);
    add(m_formSubtitle);
    add(m_suraTitle);
    add(m_suraSubtitle);

    std::vector<HWND> interactive = {
        m_prayerList, m_prayerDetail, m_prayerStart,
        m_player.text, m_player.prev, m_player.restart, m_player.next,
        m_wudu.text, m_wudu.prev, m_wudu.restart, m_wudu.next,
        m_posList, m_posText,
        m_aboutList, m_aboutOpen,
        m_articleText, m_formText, m_suraText,
        m_barPrev, m_barNext, m_barRestart, m_barOverview,
    };
    for (auto it = interactive.rbegin(); it != interactive.rend(); ++it) {
        add(*it);
    }
    for (HWND control : bottomToTop) {
        SetWindowPos(control, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

HTREEITEM MainWindow::addTreeItem(HTREEITEM parent, const std::wstring &text,
                                  TreeNodeData data) {
    m_treeData.push_back(data);
    TVINSERTSTRUCTW insert{};
    insert.hParent = parent ? parent : TVI_ROOT;
    insert.hInsertAfter = TVI_LAST;
    insert.item.mask = TVIF_TEXT | TVIF_PARAM;
    insert.item.pszText = const_cast<wchar_t *>(text.c_str());
    insert.item.lParam = static_cast<LPARAM>(m_treeData.size() - 1);
    return TreeView_InsertItem(m_tree, &insert);
}

void MainWindow::buildTree() {
    if (!m_tree) return;
    TreeView_DeleteAllItems(m_tree);
    m_treeData.clear();
    m_prayerNodes.assign(m_guide->prayers().size(), nullptr);
    m_prayerStepNodes.assign(m_guide->prayers().size(), {});
    m_wuduStepNodes.clear();
    m_articleNodes.clear();

    m_treeRootOverview =
        addTreeItem(nullptr, L"Намаз", {TreeNodeKind::Overview, 0, 0});
    for (size_t i = 0; i < m_guide->prayers().size(); ++i) {
        const PrayerInfo &prayer = m_guide->prayers()[i];
        m_prayerNodes[i] = addTreeItem(
            m_treeRootOverview, wide(prayer.name),
            {TreeNodeKind::Prayer, static_cast<int>(i), 0});
        for (size_t s = 0; s < prayer.steps.size(); ++s) {
            const GuideStep &step = prayer.steps[s];
            std::wstring text = std::to_wstring(s + 1) + L". " + wide(step.title);
            if (!step.label.empty()) text += L" · " + wide(step.label);
            m_prayerStepNodes[i].push_back(addTreeItem(
                m_prayerNodes[i], text,
                {TreeNodeKind::PrayerStep, static_cast<int>(i),
                 static_cast<int>(s)}));
        }
    }

    m_treeWudu =
        addTreeItem(nullptr, L"Омовение (вуду)", {TreeNodeKind::Wudu, 0, 0});
    const auto &wudu = m_guide->taharatSteps();
    for (size_t s = 0; s < wudu.size(); ++s) {
        const std::wstring text =
            std::to_wstring(s + 1) + L". " + wide(wudu[s].title);
        m_wuduStepNodes.push_back(addTreeItem(
            m_treeWudu, text, {TreeNodeKind::WuduStep, 0,
                               static_cast<int>(s)}));
    }

    m_treePositions =
        addTreeItem(nullptr, L"Позы намаза", {TreeNodeKind::Positions, 0, 0});
    m_treeAbout = addTreeItem(nullptr, L"О намазе", {TreeNodeKind::About, 0, 0});
    for (size_t i = 0; i < m_guide->articles().size(); ++i) {
        m_articleNodes.push_back(addTreeItem(
            m_treeAbout, wide(m_guide->articles()[i].title),
            {TreeNodeKind::Article, static_cast<int>(i), 0}));
    }
    m_treeFormulas =
        addTreeItem(nullptr, L"Формулы", {TreeNodeKind::Formulas, 0, 0});
    m_treeSurahs =
        addTreeItem(nullptr, L"Короткие суры", {TreeNodeKind::Surahs, 0, 0});

    TreeView_Expand(m_tree, m_treeRootOverview, TVE_EXPAND);
}

const MainWindow::TreeNodeData *MainWindow::nodeData(HTREEITEM item) const {
    if (!m_tree || !item) return nullptr;
    TVITEMW info{};
    info.mask = TVIF_PARAM;
    info.hItem = item;
    if (!TreeView_GetItem(m_tree, &info)) return nullptr;
    const size_t index = static_cast<size_t>(info.lParam);
    if (info.lParam < 0 || index >= m_treeData.size()) return nullptr;
    return &m_treeData[index];
}

void MainWindow::selectTreeItem(HTREEITEM item) {
    if (!m_tree || !item) return;
    m_suppressTreeEvents = true;
    TreeView_SelectItem(m_tree, item);
    TreeView_EnsureVisible(m_tree, item);
    m_suppressTreeEvents = false;
}

void MainWindow::syncTreeToPage() {
    if (!m_tree) return;
    auto collapsePrayers = [this](HTREEITEM keep) {
        for (size_t i = 0; i < m_prayerNodes.size(); ++i) {
            HTREEITEM node = m_prayerNodes[i];
            if (node && node != keep) {
                TreeView_Expand(m_tree, node, TVE_COLLAPSE);
            }
        }
    };
    const bool wuduPage = m_page == PageKind::Wudu;
    const bool aboutPage =
        m_page == PageKind::AboutIndex || m_page == PageKind::Article;
    if (!wuduPage && m_treeWudu) {
        TreeView_Expand(m_tree, m_treeWudu, TVE_COLLAPSE);
    }
    if (!aboutPage && m_treeAbout) {
        TreeView_Expand(m_tree, m_treeAbout, TVE_COLLAPSE);
    }
    switch (m_page) {
    case PageKind::Overview:
        collapsePrayers(nullptr);
        selectTreeItem(m_treeRootOverview);
        break;
    case PageKind::Prayer: {
        if (m_prayerNodes.empty()) break;
        const int index = std::clamp(
            m_prayerSelected, 0, static_cast<int>(m_prayerNodes.size()) - 1);
        HTREEITEM prayerNode = m_prayerNodes[static_cast<size_t>(index)];
        collapsePrayers(prayerNode);
        TreeView_Expand(m_tree, prayerNode, TVE_EXPAND);
        const auto &steps = m_prayerStepNodes[static_cast<size_t>(index)];
        if (!steps.empty()) {
            int step = m_prayerStep;
            if (m_prayerFinished) step = static_cast<int>(steps.size()) - 1;
            step = std::clamp(step, 0, static_cast<int>(steps.size()) - 1);
            selectTreeItem(steps[static_cast<size_t>(step)]);
        }
        break;
    }
    case PageKind::Wudu: {
        if (!m_treeWudu) break;
        collapsePrayers(nullptr);
        TreeView_Expand(m_tree, m_treeWudu, TVE_EXPAND);
        if (!m_wuduStepNodes.empty()) {
            int step = m_wuduStep;
            if (m_wuduFinished) {
                step = static_cast<int>(m_wuduStepNodes.size()) - 1;
            }
            step = std::clamp(step, 0,
                              static_cast<int>(m_wuduStepNodes.size()) - 1);
            selectTreeItem(m_wuduStepNodes[static_cast<size_t>(step)]);
        }
        break;
    }
    case PageKind::Positions:
        collapsePrayers(nullptr);
        selectTreeItem(m_treePositions);
        break;
    case PageKind::AboutIndex:
        collapsePrayers(nullptr);
        TreeView_Expand(m_tree, m_treeAbout, TVE_EXPAND);
        selectTreeItem(m_treeAbout);
        break;
    case PageKind::Article: {
        collapsePrayers(nullptr);
        TreeView_Expand(m_tree, m_treeAbout, TVE_EXPAND);
        if (!m_articleNodes.empty()) {
            const int index = std::clamp(
                m_articleSelected, 0,
                static_cast<int>(m_articleNodes.size()) - 1);
            selectTreeItem(m_articleNodes[static_cast<size_t>(index)]);
        }
        break;
    }
    case PageKind::Formulas:
        collapsePrayers(nullptr);
        selectTreeItem(m_treeFormulas);
        break;
    case PageKind::Surahs:
        collapsePrayers(nullptr);
        selectTreeItem(m_treeSurahs);
        break;
    }
}

void MainWindow::onTreeSelectionChanged() {
    if (m_suppressTreeEvents || !m_tree) return;
    const TreeNodeData *data = nodeData(TreeView_GetSelection(m_tree));
    if (!data) return;
    switch (data->kind) {
    case TreeNodeKind::Overview:
        if (m_page != PageKind::Overview) activateOverview();
        break;
    case TreeNodeKind::Prayer:
        activatePrayer(data->index,
                       data->index >= 0
                               && data->index < static_cast<int>(m_prayerLastStep.size())
                           ? m_prayerLastStep[static_cast<size_t>(data->index)]
                           : 0,
                       false);
        break;
    case TreeNodeKind::PrayerStep:
        activatePrayer(data->index, data->step, false);
        break;
    case TreeNodeKind::Wudu:
        activateWudu(m_wuduStep, false);
        break;
    case TreeNodeKind::WuduStep:
        activateWudu(data->step, false);
        break;
    case TreeNodeKind::Positions:
        if (m_page != PageKind::Positions) activatePositions(m_positionSelected);
        break;
    case TreeNodeKind::About:
        if (m_page != PageKind::AboutIndex) activateAboutIndex();
        break;
    case TreeNodeKind::Article:
        activateArticle(data->index);
        break;
    case TreeNodeKind::Formulas:
        if (m_page != PageKind::Formulas) activateFormulas();
        break;
    case TreeNodeKind::Surahs:
        if (m_page != PageKind::Surahs) activateSurahs();
        break;
    }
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

void MainWindow::layoutOverview(const RECT &inner, HDC dc, int fontH,
                                int titleH) {
    const int contentTop =
        layoutHeading(inner, m_overviewTitle, m_overviewSubtitle, dc, fontH, titleH);
    const int pad = sx(12);
    const int gap = sx(12);
    const int contentBottom = inner.bottom - pad;
    const int contentH = std::max<int>(sx(100), contentBottom - contentTop);
    const int innerW = inner.right - inner.left;
    const int leftW = std::clamp(innerW * 34 / 100, sx(300), sx(380));
    MoveWindow(m_prayerList, inner.left + pad, contentTop, leftW, contentH, TRUE);
    const int colWidth =
        std::max(sx(80), leftW - sx(8) - sx(68) - sx(94));
    ListView_SetColumnWidth(m_prayerList, 0, colWidth);
    ListView_SetColumnWidth(m_prayerList, 1, sx(68));
    ListView_SetColumnWidth(m_prayerList, 2, sx(94));

    const int detailX = inner.left + pad + leftW + gap;
    const int detailW = std::max<int>(sx(180), inner.right - pad - detailX);
    const int btnH = std::max(sx(26), fontH + sx(10));
    const int btnW = std::max(
        sx(140), measureTextWidth(dc, m_font, L"Открыть урок") + sx(34));
    MoveWindow(m_prayerStart, detailX + detailW - btnW, contentBottom - btnH,
               btnW, btnH, TRUE);
    MoveWindow(m_prayerDetail, detailX, contentTop, detailW,
               std::max<int>(sx(80), contentH - btnH - sx(10)), TRUE);
}

void MainWindow::applyPlayerText(PlayerUi &ui, bool prayerPlayer) {
    if (!ui.text) return;
    const bool showArabic = m_settings ? m_settings->showArabic : true;
    const bool showTranslit = m_settings ? m_settings->showTransliteration : true;
    const bool showAr = showArabic || !showTranslit;
    TextDocument doc;
    std::string key;
    if (prayerPlayer) {
        const auto &prayers = m_guide->prayers();
        if (prayers.empty()) return;
        const int idx = std::clamp(
            m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
        const PrayerInfo &prayer = prayers[static_cast<size_t>(idx)];
        key = std::string("p:") + std::to_string(idx) + ":"
            + (showAr ? "a1" : "a0") + (showTranslit ? "t1" : "t0");
        if (m_prayerFinished) {
            key += ":fin";
            doc = buildFinishDocument(
                m_guide->text("namaz.last_info_title", "Намаз завершен"));
        } else if (!prayer.steps.empty()) {
            const int step = std::clamp(
                m_prayerStep, 0, static_cast<int>(prayer.steps.size()) - 1);
            key += ":s" + std::to_string(step);
            doc = buildStepDocument(prayer.steps[static_cast<size_t>(step)],
                                    showAr, showTranslit);
        } else {
            key += ":empty";
            doc = buildFinishDocument("Данные не найдены.");
        }
    } else {
        const auto &steps = m_guide->taharatSteps();
        if (steps.empty()) return;
        key = std::string("w:")
            + (showAr ? "a1" : "a0") + (showTranslit ? "t1" : "t0");
        if (m_wuduFinished) {
            key += ":fin";
            doc = buildFinishDocument("Омовение завершено");
        } else {
            const int step = std::clamp(
                m_wuduStep, 0, static_cast<int>(steps.size()) - 1);
            key += ":s" + std::to_string(step);
            doc = buildStepDocument(steps[static_cast<size_t>(step)], showAr,
                                    showTranslit);
        }
    }
    RECT rc{};
    GetClientRect(ui.text, &rc);
    key += ":" + std::to_string(rc.right - rc.left) + "x"
        + std::to_string(rc.bottom - rc.top);
    auto it = m_playerTextKeys.find(ui.text);
    if (it != m_playerTextKeys.end() && it->second == key) return;
    if (m_deferTextFit) return;
    const bool fitted = applyFittedDocument(ui.text, doc, m_systemFace);
    ShowScrollBar(ui.text, SB_VERT, fitted ? FALSE : TRUE);
    m_playerOverflow = !fitted;
    m_playerTextKeys[ui.text] = key;
    updateStatusBar();
}

void MainWindow::layoutPlayer(const RECT &inner, PlayerUi &ui,
                              const std::vector<std::string> &images,
                              bool vertical, bool prayerPlayer, HDC dc,
                              int fontH, int titleH) {
    (void)dc;
    const int pad = sx(12);
    const int gap = sx(8);
    const int btnH = std::max(sx(26), fontH + sx(10));
    const int rowH = std::max(btnH, titleH + sx(6));
    const int left = inner.left + pad;
    const int right = inner.right - pad;
    const int y = inner.top + pad;
    const int counterW = sx(96);
    const int titleW = std::max<int>(sx(60), right - left - counterW - gap);
    MoveWindow(ui.title, left, y, titleW, rowH, TRUE);
    MoveWindow(ui.counter, right - counterW, y, counterW, rowH, TRUE);

    const int progressY = y + rowH + sx(8);
    const int progressH = sx(16);
    MoveWindow(ui.progress, left, progressY, right - left, progressH, TRUE);

    const int controlsY = inner.bottom - pad - btnH;
    const int prevW = sx(112);
    const int nextW = sx(142);
    const int restartW = sx(112);
    MoveWindow(ui.prev, left, controlsY, prevW, btnH, TRUE);
    MoveWindow(ui.next, right - nextW, controlsY, nextW, btnH, TRUE);
    MoveWindow(ui.restart, right - nextW - gap - restartW, controlsY, restartW,
               btnH, TRUE);

    const int contentTop = progressY + progressH + sx(10);
    const int contentBottom = controlsY - sx(10);
    const int contentH = std::max<int>(sx(80), contentBottom - contentTop);
    const int contentW = std::max<int>(sx(100), right - left);

    if (images.empty()) {
        ShowWindow(ui.image1, SW_HIDE);
        ShowWindow(ui.image2, SW_HIDE);
        MoveWindow(ui.text, left, contentTop, contentW, contentH, TRUE);
        applyPlayerText(ui, prayerPlayer);
        return;
    }
    const int paneW = std::clamp(contentW * 32 / 100, sx(190), sx(320));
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
    MoveWindow(ui.text, textX, contentTop,
               std::max<int>(sx(120), right - textX), contentH, TRUE);
    applyPlayerText(ui, prayerPlayer);
}

void MainWindow::layoutPositions(const RECT &inner, HDC dc, int fontH,
                                 int titleH) {
    const int contentTop =
        layoutHeading(inner, m_posTitle, m_posSubtitle, dc, fontH, titleH);
    const int pad = sx(12);
    const int gap = sx(12);
    const int contentBottom = inner.bottom - pad;
    const int contentH = std::max<int>(sx(100), contentBottom - contentTop);
    const int innerW = inner.right - inner.left;
    const int leftW = std::clamp(innerW * 38 / 100, sx(320), sx(420));
    MoveWindow(m_posList, inner.left + pad, contentTop, leftW, contentH, TRUE);
    ListView_SetIconSpacing(m_posList, sx(98), sx(116));

    const int dx = inner.left + pad + leftW + gap;
    const int dw = std::max<int>(sx(200), inner.right - pad - dx);
    const int imgW = std::clamp(dw * 42 / 100, sx(180), sx(300));
    MoveWindow(m_posImage, dx, contentTop, imgW, contentH, TRUE);
    const int textX = dx + imgW + gap;
    const int textW = std::max<int>(sx(120), dx + dw - textX);
    const int nameH = titleH + sx(6);
    MoveWindow(m_posName, textX, contentTop, textW, nameH, TRUE);
    MoveWindow(m_posText, textX, contentTop + nameH + sx(6), textW,
               std::max<int>(sx(80), contentH - nameH - sx(6)), TRUE);
    if (!m_guide->positions().empty()) {
        const int idx = std::clamp(
            m_positionSelected, 0,
            static_cast<int>(m_guide->positions().size()) - 1);
        setImageBitmap(
            m_posImage, m_guide->positions()[static_cast<size_t>(idx)].imageKey);
    }
}

void MainWindow::layoutAboutIndex(const RECT &inner, HDC dc, int fontH,
                                  int titleH) {
    (void)dc;
    const int contentTop =
        layoutHeading(inner, m_aboutTitleBar, m_aboutSubtitle, dc, fontH, titleH);
    const int pad = sx(12);
    const int contentBottom = inner.bottom - pad;
    const int contentH = std::max<int>(sx(100), contentBottom - contentTop);
    const int x = inner.left + pad;
    const int w = std::max<int>(sx(100), (inner.right - inner.left) - pad * 2);
    const int btnH = std::max(sx(26), fontH + sx(10));
    const int btnW = std::max(
        sx(150), measureTextWidth(dc, m_font, L"Открыть статью") + sx(34));
    MoveWindow(m_aboutOpen, x + w - btnW, contentBottom - btnH, btnW, btnH, TRUE);
    MoveWindow(m_aboutList, x, contentTop, w,
               std::max<int>(sx(80), contentH - btnH - sx(10)), TRUE);
    const int col0 = std::max(sx(180), w * 36 / 100);
    ListView_SetColumnWidth(m_aboutList, 0, col0);
    ListView_SetColumnWidth(m_aboutList, 1,
                            std::max(sx(120), w - col0 - sx(8)));
}

void MainWindow::layout() {
    if (!m_hwnd || !m_status || !m_tree) return;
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

    HDC dc = GetDC(m_hwnd);
    const int fontH = measureFontHeight(dc, m_font);
    const int titleH = measureFontHeight(dc, m_titleFont);
    const int toolbarH = std::max(sx(34), fontH + sx(18));
    const int barBtnH = std::max(sx(26), fontH + sx(10));
    const int barY = (toolbarH - barBtnH) / 2;
    int barX = sx(8);
    auto layoutBarButton = [&](HWND button, const wchar_t *text, int extraGap) {
        if (!button) return;
        barX += extraGap;
        const int btnW = std::max(
            sx(84), measureTextWidth(dc, m_font, text) + sx(30));
        MoveWindow(button, barX, barY, btnW, barBtnH, TRUE);
        barX += btnW + sx(6);
    };
    layoutBarButton(m_barPrev, L"‹ Назад", 0);
    layoutBarButton(m_barNext, L"Далее ›", 0);
    layoutBarButton(m_barRestart, L"Сначала", 0);
    layoutBarButton(m_barOverview, L"К списку намазов", sx(12));

    const int pad = sx(8);
    const int contentTop = toolbarH + sx(4);
    const int contentBottom = height - statusHeight;
    const int treeW = std::clamp(width * 24 / 100, sx(230), sx(310));
    const int treeX = pad;
    const int treeY = contentTop;
    const int treeH = std::max(sx(100), contentBottom - contentTop - sx(4));
    MoveWindow(m_tree, treeX, treeY, treeW, treeH, TRUE);

    const int innerX = treeX + treeW + pad;
    const int innerW = std::max(sx(200), width - innerX - pad);
    const RECT inner{innerX, treeY, innerX + innerW, treeY + treeH};
    if (m_pagePanel) {
        MoveWindow(m_pagePanel, inner.left, inner.top, inner.right - inner.left,
                   inner.bottom - inner.top, TRUE);
    }

    switch (m_page) {
    case PageKind::Overview:
        layoutOverview(inner, dc, fontH, titleH);
        break;
    case PageKind::Prayer:
        layoutPlayer(inner, m_player, prayerImages(), prayerImagesVertical(),
                     true, dc, fontH, titleH);
        break;
    case PageKind::Wudu:
        layoutPlayer(inner, m_wudu, wuduImages(), wuduImagesVertical(), false,
                     dc, fontH, titleH);
        break;
    case PageKind::Positions:
        layoutPositions(inner, dc, fontH, titleH);
        break;
    case PageKind::AboutIndex:
        layoutAboutIndex(inner, dc, fontH, titleH);
        break;
    case PageKind::Article:
        layoutSimplePage(inner, m_articleTitle, m_articleSubtitle, m_articleText,
                         dc, fontH, titleH);
        break;
    case PageKind::Formulas:
        layoutSimplePage(inner, m_formTitle, m_formSubtitle, m_formText, dc,
                         fontH, titleH);
        break;
    case PageKind::Surahs:
        layoutSimplePage(inner, m_suraTitle, m_suraSubtitle, m_suraText, dc,
                         fontH, titleH);
        break;
    }
    if (dc) ReleaseDC(m_hwnd, dc);

    m_minTrackWidth = sx(860);
    m_minTrackHeight = sx(560);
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
                   {wide(prayer.name), wide(prayer.rakaats),
                    wide(prayer.duration)});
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
            const std::vector<unsigned char> *rgba =
                m_guide->loadImageRgbaView(positions[i].imageKey, w, h);
            if (rgba) {
                HBITMAP bmp = createAlphaBitmap(*rgba, w, h, thumb, thumb);
                if (bmp) {
                    imageIndex = ImageList_Add(m_positionImageList, bmp, nullptr);
                    DeleteObject(bmp);
                }
            }
        }
        std::wstring name = wide(positions[i].name);
        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = name.data();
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
    m_aboutSelected = std::clamp(
        m_aboutSelected, 0,
        std::max(0, static_cast<int>(articles.size()) - 1));
    selectListRow(m_aboutList, m_aboutSelected);
    m_suppressListEvents = false;
}

void MainWindow::updatePrayerDetail() {
    const auto &prayers = m_guide->prayers();
    if (prayers.empty() || !m_prayerDetail) return;
    m_prayerSelected = std::clamp(
        m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
    applyTextDocument(
        m_prayerDetail,
        buildPrayerDetailDocument(prayers[static_cast<size_t>(m_prayerSelected)]),
        m_systemFace);
}

void MainWindow::updatePositionsDetail() {
    const auto &positions = m_guide->positions();
    if (positions.empty()) return;
    m_positionSelected = std::clamp(
        m_positionSelected, 0, static_cast<int>(positions.size()) - 1);
    const PositionInfo &position =
        positions[static_cast<size_t>(m_positionSelected)];
    setControlText(m_posName, wide(position.name));
    if (m_posText) {
        applyTextDocument(m_posText, buildPositionDocument(position),
                          m_systemFace);
    }
    setImageBitmap(m_posImage, position.imageKey);
}

void MainWindow::updateArticleContent() {
    const auto &articles = m_guide->articles();
    if (articles.empty() || !m_articleText) return;
    m_articleSelected = std::clamp(
        m_articleSelected, 0, static_cast<int>(articles.size()) - 1);
    const ArticleInfo &article =
        articles[static_cast<size_t>(m_articleSelected)];
    setControlText(m_articleTitle, wide(article.title));
    setControlText(m_articleSubtitle, wide(article.subtitle));
    applyTextDocument(m_articleText, buildArticleDocument(article),
                      m_systemFace);
}

void MainWindow::rebuildReferenceDocuments() {
    const bool showArabic = m_settings ? m_settings->showArabic : true;
    const bool showTranslit = m_settings ? m_settings->showTransliteration : true;
    const bool showAr = showArabic || !showTranslit;
    if (m_formText) {
        applyTextDocument(
            m_formText,
            buildFormulasDocument(m_guide->formulas(),
                                  m_guide->quoteArabicMap(), showAr, showTranslit),
            m_systemFace);
    }
    if (m_suraText) {
        applyTextDocument(
            m_suraText,
            buildSurahsDocument(m_guide->surahs(), showAr, showTranslit),
            m_systemFace);
    }
}

void MainWindow::applyInitialDocuments() {
    rebuildReferenceDocuments();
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
        EnableWindow(m_player.restart, FALSE);
        EnableWindow(m_player.next, FALSE);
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
                     static_cast<WPARAM>(m_prayerFinished ? total
                                                          : m_prayerStep + 1),
                     0);
    }
    EnableWindow(m_player.prev,
                 (m_prayerFinished || m_prayerStep > 0) ? TRUE : FALSE);
    EnableWindow(m_player.restart,
                 (m_prayerFinished || m_prayerStep > 0) ? TRUE : FALSE);
    EnableWindow(m_player.next, TRUE);
    if (m_prayerFinished) {
        setControlText(m_player.next, L"Готово");
    } else {
        setControlText(m_player.next,
                       m_prayerStep == total - 1 ? L"Завершить" : L"Далее ›");
    }
}

void MainWindow::updateWuduView() {
    const auto &steps = m_guide->taharatSteps();
    const int total = static_cast<int>(steps.size());
    if (total <= 0) return;
    setControlText(
        m_wudu.title,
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
    EnableWindow(m_wudu.prev,
                 (m_wuduFinished || m_wuduStep > 0) ? TRUE : FALSE);
    EnableWindow(m_wudu.restart,
                 (m_wuduFinished || m_wuduStep > 0) ? TRUE : FALSE);
    EnableWindow(m_wudu.next, TRUE);
    if (m_wuduFinished) {
        setControlText(m_wudu.next, L"Готово");
    } else {
        setControlText(m_wudu.next,
                       m_wuduStep == total - 1 ? L"Завершить" : L"Далее ›");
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
    const std::vector<unsigned char> *rgba =
        m_guide->loadImageRgbaView(key, srcW, srcH);
    if (!rgba) return;
    HBITMAP bmp = createCompositeBitmap(*rgba, srcW, srcH, w, h,
                                        GetSysColor(COLOR_WINDOW));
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

void MainWindow::updatePageVisibility() {
    auto show = [](HWND control, bool visible) {
        if (control) ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
    };
    const bool overview = m_page == PageKind::Overview;
    const bool prayer = m_page == PageKind::Prayer;
    const bool wudu = m_page == PageKind::Wudu;
    const bool positions = m_page == PageKind::Positions;
    const bool about = m_page == PageKind::AboutIndex;
    const bool article = m_page == PageKind::Article;
    const bool formulas = m_page == PageKind::Formulas;
    const bool surahs = m_page == PageKind::Surahs;

    show(m_overviewTitle, overview);
    show(m_overviewSubtitle, overview);
    show(m_prayerList, overview);
    show(m_prayerDetail, overview);
    show(m_prayerStart, overview);

    show(m_player.title, prayer);
    show(m_player.counter, prayer);
    show(m_player.progress, prayer);
    show(m_player.text, prayer);
    show(m_player.prev, prayer);
    show(m_player.restart, prayer);
    show(m_player.next, prayer);
    if (!prayer) {
        show(m_player.image1, false);
        show(m_player.image2, false);
    }

    show(m_wudu.title, wudu);
    show(m_wudu.counter, wudu);
    show(m_wudu.progress, wudu);
    show(m_wudu.text, wudu);
    show(m_wudu.prev, wudu);
    show(m_wudu.restart, wudu);
    show(m_wudu.next, wudu);
    if (!wudu) {
        show(m_wudu.image1, false);
        show(m_wudu.image2, false);
    }

    show(m_posTitle, positions);
    show(m_posSubtitle, positions);
    show(m_posList, positions);
    show(m_posImage, positions);
    show(m_posName, positions);
    show(m_posText, positions);

    show(m_aboutTitleBar, about);
    show(m_aboutSubtitle, about);
    show(m_aboutList, about);
    show(m_aboutOpen, about);

    show(m_articleTitle, article);
    show(m_articleSubtitle, article);
    show(m_articleText, article);

    show(m_formTitle, formulas);
    show(m_formSubtitle, formulas);
    show(m_formText, formulas);

    show(m_suraTitle, surahs);
    show(m_suraSubtitle, surahs);
    show(m_suraText, surahs);
}

void MainWindow::updateToolbar() {
    bool prev = false;
    bool next = false;
    bool restart = false;
    if (m_page == PageKind::Prayer) {
        const auto &prayers = m_guide->prayers();
        if (!prayers.empty()) {
            const int idx = std::clamp(
                m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
            const int total = static_cast<int>(
                prayers[static_cast<size_t>(idx)].steps.size());
            if (total > 0) {
                prev = m_prayerFinished || m_prayerStep > 0;
                restart = m_prayerFinished || m_prayerStep > 0;
                next = true;
            }
        }
    } else if (m_page == PageKind::Wudu) {
        const int total = static_cast<int>(m_guide->taharatSteps().size());
        if (total > 0) {
            prev = m_wuduFinished || m_wuduStep > 0;
            restart = m_wuduFinished || m_wuduStep > 0;
            next = true;
        }
    }
    if (m_barPrev) EnableWindow(m_barPrev, prev ? TRUE : FALSE);
    if (m_barNext) EnableWindow(m_barNext, next ? TRUE : FALSE);
    if (m_barRestart) EnableWindow(m_barRestart, restart ? TRUE : FALSE);
    if (m_barOverview) EnableWindow(m_barOverview, TRUE);
}

void MainWindow::focusPageDefault() {
    HWND focus = GetFocus();
    if (focus && focus != m_hwnd && IsChild(m_hwnd, focus)
        && IsWindowVisible(focus)) {
        return;
    }
    HWND target = nullptr;
    switch (m_page) {
    case PageKind::Overview: target = m_prayerList; break;
    case PageKind::Prayer: target = m_player.next; break;
    case PageKind::Wudu: target = m_wudu.next; break;
    case PageKind::Positions: target = m_posList; break;
    case PageKind::AboutIndex: target = m_aboutList; break;
    case PageKind::Article: target = m_articleText; break;
    case PageKind::Formulas: target = m_formText; break;
    case PageKind::Surahs: target = m_suraText; break;
    }
    if (target) SetFocus(target);
}

void MainWindow::refreshActivePage() {
    if (m_hwnd) KillTimer(m_hwnd, 2);
    m_deferTextFit = false;
    m_playerOverflow = false;
    updatePageVisibility();
    layout();
    updateToolbar();
    updateMenuChecks();
    refreshWindowTitle();
    updateStatusBar();
    focusPageDefault();
}

void MainWindow::refreshWindowTitle() {
    std::wstring title = kWindowTitle;
    if (m_page == PageKind::Prayer && !m_guide->prayers().empty()) {
        const int idx = std::clamp(
            m_prayerSelected, 0,
            static_cast<int>(m_guide->prayers().size()) - 1);
        title = L"Salaat Guide — "
            + wide(m_guide->prayers()[static_cast<size_t>(idx)].name);
    } else if (m_page == PageKind::Wudu) {
        title = L"Salaat Guide — Омовение (вуду)";
    } else if (m_page == PageKind::Positions) {
        title = L"Salaat Guide — Позы намаза";
    } else if (m_page == PageKind::Article && !m_guide->articles().empty()) {
        const int idx = std::clamp(
            m_articleSelected, 0,
            static_cast<int>(m_guide->articles().size()) - 1);
        title = L"Salaat Guide — "
            + wide(m_guide->articles()[static_cast<size_t>(idx)].title);
    }
    SetWindowTextW(m_hwnd, title.c_str());
}

void MainWindow::updateMenuChecks() {
    if (!m_menu) return;
    const bool openLast = m_settings && m_settings->openLastPosition;
    CheckMenuItem(m_menu, IDM_TOGGLE_OPEN_LAST,
                  MF_BYCOMMAND | (openLast ? MF_CHECKED : MF_UNCHECKED));
    if (m_settings) {
        CheckMenuItem(m_menu, IDM_VIEW_ARABIC,
                      MF_BYCOMMAND
                          | (m_settings->showArabic ? MF_CHECKED : MF_UNCHECKED));
        CheckMenuItem(m_menu, IDM_VIEW_TRANSLIT,
                      MF_BYCOMMAND
                          | (m_settings->showTransliteration ? MF_CHECKED
                                                             : MF_UNCHECKED));
    }
    bool prev = false;
    bool next = false;
    bool restart = false;
    if (m_page == PageKind::Prayer) {
        const auto &prayers = m_guide->prayers();
        if (!prayers.empty()) {
            const int idx = std::clamp(
                m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
            const int total = static_cast<int>(
                prayers[static_cast<size_t>(idx)].steps.size());
            if (total > 0) {
                prev = m_prayerFinished || m_prayerStep > 0;
                restart = m_prayerFinished || m_prayerStep > 0;
                next = true;
            }
        }
    } else if (m_page == PageKind::Wudu) {
        const int total = static_cast<int>(m_guide->taharatSteps().size());
        if (total > 0) {
            prev = m_wuduFinished || m_wuduStep > 0;
            restart = m_wuduFinished || m_wuduStep > 0;
            next = true;
        }
    }
    EnableMenuItem(m_menu, IDM_STEP_PREV,
                   MF_BYCOMMAND | (prev ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(m_menu, IDM_STEP_NEXT,
                   MF_BYCOMMAND | (next ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(m_menu, IDM_RESTART,
                   MF_BYCOMMAND | (restart ? MF_ENABLED : MF_GRAYED));
    DrawMenuBar(m_hwnd);
}

void MainWindow::updateStatusBar() {
    if (!m_status) return;
    std::wstring text;
    switch (m_page) {
    case PageKind::Overview:
        text = L"Намаз · выберите намаз и нажмите «Открыть урок»";
        break;
    case PageKind::Prayer: {
        const auto &prayers = m_guide->prayers();
        if (!prayers.empty()) {
            const int idx = std::clamp(
                m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
            const PrayerInfo &prayer = prayers[static_cast<size_t>(idx)];
            const int total = static_cast<int>(prayer.steps.size());
            text = wide(prayer.name);
            if (m_prayerFinished) {
                text += L" · Намаз завершён";
            } else if (total > 0 && m_prayerStep >= 0
                       && m_prayerStep < total) {
                const GuideStep &step =
                    prayer.steps[static_cast<size_t>(m_prayerStep)];
                text += L" · шаг " + std::to_wstring(m_prayerStep + 1)
                    + L" из " + std::to_wstring(total) + L" · ";
                if (!step.label.empty()) text += wide(step.label) + L": ";
                text += wide(step.title);
                text += L"  ·  стрелки — шаги";
            }
        }
        break;
    }
    case PageKind::Wudu: {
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
        break;
    }
    case PageKind::Positions: {
        text = L"Позы намаза · "
            + std::to_wstring(m_guide->positions().size()) + L" позиций";
        const auto &positions = m_guide->positions();
        if (!positions.empty()) {
            const int idx = std::clamp(
                m_positionSelected, 0,
                static_cast<int>(positions.size()) - 1);
            text += L" · выбрано: "
                + wide(positions[static_cast<size_t>(idx)].name);
        }
        break;
    }
    case PageKind::AboutIndex:
        text = L"О намазе · "
            + std::to_wstring(m_guide->articles().size()) + L" тем";
        break;
    case PageKind::Article:
        if (!m_guide->articles().empty()) {
            const int idx = std::clamp(
                m_articleSelected, 0,
                static_cast<int>(m_guide->articles().size()) - 1);
            text = L"О намазе · "
                + wide(m_guide->articles()[static_cast<size_t>(idx)].title);
        }
        break;
    case PageKind::Formulas:
        text = L"Произносимые формулы · "
            + std::to_wstring(m_guide->formulas().size()) + L" текстов";
        break;
    case PageKind::Surahs:
        text = L"Короткие суры · "
            + std::to_wstring(m_guide->surahs().size()) + L" суры";
        break;
    }
    if (m_playerOverflow
        && (m_page == PageKind::Prayer || m_page == PageKind::Wudu)) {
        text += L" · текст не поместился полностью — включена прокрутка";
    }
    SendMessageW(m_status, SB_SETTEXTW, 0,
                 reinterpret_cast<LPARAM>(text.c_str()));
    const std::wstring version = std::wstring(L"Salaat Guide ") + kAppVersion;
    SendMessageW(m_status, SB_SETTEXTW, 1,
                 reinterpret_cast<LPARAM>(version.c_str()));
}

void MainWindow::activateOverview() {
    m_page = PageKind::Overview;
    updatePrayerDetail();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::activatePrayer(int prayerIndex, int step, bool finished) {
    const auto &prayers = m_guide->prayers();
    if (prayers.empty()) return;
    prayerIndex = std::clamp(prayerIndex, 0,
                             static_cast<int>(prayers.size()) - 1);
    const int total = static_cast<int>(
        prayers[static_cast<size_t>(prayerIndex)].steps.size());
    m_page = PageKind::Prayer;
    m_prayerSelected = prayerIndex;
    m_prayerStep = total > 0 ? std::clamp(step, 0, total - 1) : 0;
    m_prayerFinished = finished && total > 0;
    if (m_prayerLastStep.size() != prayers.size()) {
        m_prayerLastStep.assign(prayers.size(), 0);
    }
    m_prayerLastStep[static_cast<size_t>(prayerIndex)] = m_prayerStep;
    if (m_prayerList) {
        m_suppressListEvents = true;
        selectListRow(m_prayerList, prayerIndex);
        m_suppressListEvents = false;
    }
    updatePrayerStepView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::activateWudu(int step, bool finished) {
    const int total = static_cast<int>(m_guide->taharatSteps().size());
    if (total <= 0) return;
    m_page = PageKind::Wudu;
    m_wuduStep = std::clamp(step, 0, total - 1);
    m_wuduFinished = finished;
    updateWuduView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::activatePositions(int index) {
    const auto &positions = m_guide->positions();
    m_page = PageKind::Positions;
    m_positionSelected = positions.empty()
        ? 0
        : std::clamp(index, 0, static_cast<int>(positions.size()) - 1);
    if (m_posList) {
        m_suppressListEvents = true;
        selectListRow(m_posList, m_positionSelected);
        m_suppressListEvents = false;
    }
    updatePositionsDetail();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::activateAboutIndex() {
    m_page = PageKind::AboutIndex;
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::activateArticle(int index) {
    const auto &articles = m_guide->articles();
    if (articles.empty()) return;
    m_page = PageKind::Article;
    m_articleSelected = std::clamp(index, 0,
                                   static_cast<int>(articles.size()) - 1);
    updateArticleContent();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::activateFormulas() {
    m_page = PageKind::Formulas;
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::activateSurahs() {
    m_page = PageKind::Surahs;
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::openSelectedAboutArticle() {
    const auto &articles = m_guide->articles();
    if (articles.empty()) return;
    const int index = m_aboutSelected >= 0
            && m_aboutSelected < static_cast<int>(articles.size())
        ? m_aboutSelected
        : 0;
    activateArticle(index);
}

void MainWindow::prayerStepNext() {
    if (m_page != PageKind::Prayer) return;
    const auto &prayers = m_guide->prayers();
    if (prayers.empty()) return;
    const int idx = std::clamp(
        m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
    const int total = static_cast<int>(
        prayers[static_cast<size_t>(idx)].steps.size());
    if (total <= 0) return;
    if (m_prayerFinished) {
        activateOverview();
        return;
    }
    if (m_prayerStep < total - 1) {
        ++m_prayerStep;
        m_prayerFinished = false;
    } else {
        m_prayerFinished = true;
    }
    if (m_prayerLastStep.size() == prayers.size()) {
        m_prayerLastStep[static_cast<size_t>(idx)] = m_prayerStep;
    }
    updatePrayerStepView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::prayerStepPrev() {
    if (m_page != PageKind::Prayer) return;
    if (m_prayerFinished) {
        m_prayerFinished = false;
    } else if (m_prayerStep > 0) {
        --m_prayerStep;
        if (m_prayerLastStep.size() == m_guide->prayers().size()) {
            m_prayerLastStep[static_cast<size_t>(m_prayerSelected)] =
                m_prayerStep;
        }
    }
    updatePrayerStepView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::prayerStepRestart() {
    if (m_page != PageKind::Prayer) return;
    m_prayerStep = 0;
    m_prayerFinished = false;
    if (m_prayerLastStep.size() == m_guide->prayers().size()) {
        m_prayerLastStep[static_cast<size_t>(m_prayerSelected)] = 0;
    }
    updatePrayerStepView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::wuduStepNext() {
    if (m_page != PageKind::Wudu) return;
    const int total = static_cast<int>(m_guide->taharatSteps().size());
    if (total <= 0) return;
    if (m_wuduFinished) {
        m_wuduStep = 0;
        m_wuduFinished = false;
        activateOverview();
        return;
    }
    if (m_wuduStep < total - 1) {
        ++m_wuduStep;
        m_wuduFinished = false;
    } else {
        m_wuduFinished = true;
    }
    updateWuduView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::wuduStepPrev() {
    if (m_page != PageKind::Wudu) return;
    if (m_wuduFinished) {
        m_wuduFinished = false;
    } else if (m_wuduStep > 0) {
        --m_wuduStep;
    }
    updateWuduView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::wuduStepRestart() {
    if (m_page != PageKind::Wudu) return;
    m_wuduStep = 0;
    m_wuduFinished = false;
    updateWuduView();
    syncTreeToPage();
    refreshActivePage();
}

void MainWindow::executeCommand(int id) {
    if (!m_settings) return;
    if (id == IDM_EXIT) {
        PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
        return;
    }
    if (id >= IDM_PRAYER_FAJR && id <= IDM_PRAYER_VITIR) {
        const int index = id - IDM_PRAYER_FAJR;
        const int last = index >= 0
                && index < static_cast<int>(m_prayerLastStep.size())
            ? m_prayerLastStep[static_cast<size_t>(index)]
            : 0;
        activatePrayer(index, last, false);
        return;
    }
    switch (id) {
    case IDM_NAV_OVERVIEW:
        activateOverview();
        break;
    case IDM_NAV_WUDU:
        activateWudu(m_wuduFinished ? 0 : m_wuduStep, false);
        break;
    case IDM_NAV_POSITIONS:
        activatePositions(m_positionSelected);
        break;
    case IDM_NAV_ABOUT:
        activateAboutIndex();
        break;
    case IDM_NAV_FORMULAS:
        activateFormulas();
        break;
    case IDM_NAV_SURAHS:
        activateSurahs();
        break;
    case IDM_STEP_PREV:
        if (m_page == PageKind::Prayer) prayerStepPrev();
        else if (m_page == PageKind::Wudu) wuduStepPrev();
        break;
    case IDM_STEP_NEXT:
        if (m_page == PageKind::Prayer) prayerStepNext();
        else if (m_page == PageKind::Wudu) wuduStepNext();
        break;
    case IDM_RESTART:
        if (m_page == PageKind::Prayer) prayerStepRestart();
        else if (m_page == PageKind::Wudu) wuduStepRestart();
        break;
    case IDM_VIEW_ARABIC:
    case IDM_VIEW_TRANSLIT: {
        bool arabic = m_settings->showArabic;
        bool translit = m_settings->showTransliteration;
        if (id == IDM_VIEW_ARABIC) arabic = !arabic;
        else translit = !translit;
        if (!arabic && !translit) {
            MessageBeep(MB_OK);
            updateMenuChecks();
            break;
        }
        m_settings->showArabic = arabic;
        m_settings->showTransliteration = translit;
        saveSettings();
        updateMenuChecks();
        rebuildReferenceDocuments();
        refreshActivePage();
        break;
    }
    case IDM_TOGGLE_OPEN_LAST:
        m_settings->openLastPosition = !m_settings->openLastPosition;
        updateMenuChecks();
        saveSettings();
        break;
    case IDM_ABOUT:
        showAboutDialog(m_instance, m_hwnd);
        break;
    default:
        break;
    }
}

void MainWindow::saveSettings() {
    if (!m_settings || m_settingsPath.empty()) return;
    std::wstring error;
    if (m_settings->save(m_settingsPath, &error)) return;
    const std::wstring message =
        L"Не удалось сохранить параметры:\n" + m_settingsPath + L"\n\n"
        + error;
    MessageBoxW(m_hwnd, message.c_str(), kWindowTitle,
                MB_OK | MB_ICONERROR);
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
    const int dpi = m_dpi > 0 ? m_dpi : 96;
    if (MulDiv(width, 96, dpi) >= 860 && MulDiv(height, 96, dpi) >= 560) {
        m_settings->windowSaved = true;
        m_settings->windowX = MulDiv(rect.left, 96, dpi);
        m_settings->windowY = MulDiv(rect.top, 96, dpi);
        m_settings->windowW = MulDiv(width, 96, dpi);
        m_settings->windowH = MulDiv(height, 96, dpi);
        m_settings->windowMaximized = maximized;
    }
    switch (m_page) {
    case PageKind::Overview: m_settings->lastPage = "overview"; break;
    case PageKind::Prayer: m_settings->lastPage = "prayer"; break;
    case PageKind::Wudu: m_settings->lastPage = "wudu"; break;
    case PageKind::Positions: m_settings->lastPage = "positions"; break;
    case PageKind::AboutIndex: m_settings->lastPage = "about"; break;
    case PageKind::Article: m_settings->lastPage = "article"; break;
    case PageKind::Formulas: m_settings->lastPage = "formulas"; break;
    case PageKind::Surahs: m_settings->lastPage = "surahs"; break;
    }
    const auto &prayers = m_guide->prayers();
    if (!prayers.empty()) {
        const int idx = std::clamp(
            m_prayerSelected, 0, static_cast<int>(prayers.size()) - 1);
        m_settings->lastPrayer = prayers[static_cast<size_t>(idx)].key;
    }
    m_settings->lastPrayerStep = m_prayerStep;
    m_settings->lastWuduStep = m_wuduStep;
    m_settings->lastPosition = m_positionSelected;
    m_settings->lastArticle = m_articleSelected;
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
    if (message.wParam == VK_ESCAPE) {
        if (m_page == PageKind::Prayer || m_page == PageKind::Wudu) {
            activateOverview();
            return true;
        }
        if (m_page == PageKind::Article) {
            activateAboutIndex();
            return true;
        }
        return false;
    }
    const bool inPrayer = m_page == PageKind::Prayer;
    const bool inWudu = m_page == PageKind::Wudu;
    if ((inPrayer || inWudu) && message.hwnd != m_tree) {
        if (message.wParam == VK_LEFT) {
            if (inPrayer) prayerStepPrev();
            else wuduStepPrev();
            return true;
        }
        if (message.wParam == VK_RIGHT) {
            if (inPrayer) prayerStepNext();
            else wuduStepNext();
            return true;
        }
        if (message.wParam == VK_RETURN) {
            HWND focus = GetFocus();
            if ((inPrayer && focus == m_player.text)
                || (inWudu && focus == m_wudu.text)) {
                if (inPrayer) prayerStepNext();
                else wuduStepNext();
                return true;
            }
        }
    }
    return false;
}

LRESULT MainWindow::handleNotify(LPARAM lParam) {
    NMHDR *header = reinterpret_cast<NMHDR *>(lParam);
    if (!header) return 0;
    if (header->hwndFrom == m_tree) {
        if (header->code == TVN_SELCHANGEDW) {
            onTreeSelectionChanged();
        }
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
            const int row =
                ListView_GetNextItem(m_prayerList, -1, LVNI_SELECTED);
            const int index = listItemIndex(m_prayerList, row);
            if (index >= 0) {
                activatePrayer(index,
                               index < static_cast<int>(m_prayerLastStep.size())
                                   ? m_prayerLastStep[static_cast<size_t>(index)]
                                   : 0,
                               false);
            }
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
                    updateStatusBar();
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
                if (index >= 0) m_aboutSelected = index;
            }
            return 0;
        }
        if (header->code == NM_DBLCLK || header->code == NM_RETURN) {
            const int row =
                ListView_GetNextItem(m_aboutList, -1, LVNI_SELECTED);
            const int index = listItemIndex(m_aboutList, row);
            if (index >= 0) {
                m_aboutSelected = index;
                activateArticle(index);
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
    case WM_EXITSIZEMOVE:
        KillTimer(m_hwnd, 2);
        m_deferTextFit = false;
        fitActivePlayerText();
        return 0;
    case WM_TIMER:
        if (wParam == 2) {
            KillTimer(m_hwnd, 2);
            m_deferTextFit = false;
            fitActivePlayerText();
            return 0;
        }
        break;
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
            const int index = m_prayerSelected;
            activatePrayer(index,
                           index >= 0
                                   && index < static_cast<int>(m_prayerLastStep.size())
                               ? m_prayerLastStep[static_cast<size_t>(index)]
                               : 0,
                           false);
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
        if (id == IDC_STEP_RESTART && notification == BN_CLICKED) {
            prayerStepRestart();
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
        if (id == IDC_WUDU_RESTART && notification == BN_CLICKED) {
            wuduStepRestart();
            return 0;
        }
        if (id == IDC_ABOUT_OPEN && notification == BN_CLICKED) {
            openSelectedAboutArticle();
            return 0;
        }
        if (id == IDM_EXIT
            || (id >= IDM_PRAYER_FAJR && id <= IDM_PRAYER_VITIR)
            || (id >= IDM_NAV_OVERVIEW && id <= IDM_NAV_SURAHS)
            || id == IDM_STEP_PREV || id == IDM_STEP_NEXT || id == IDM_RESTART
            || id == IDM_VIEW_ARABIC || id == IDM_VIEW_TRANSLIT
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
