#include "mainwindow.h"

#include "images.h"
#include "localize.h"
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

const wchar_t *const kWindowTitle = L"Salaat Guide";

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
    if ((GetWindowLongPtrW(control, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0) {
        HWND parent = GetParent(control);
        RECT rect{};
        if (parent && GetWindowRect(control, &rect)) {
            MapWindowPoints(nullptr, parent,
                            reinterpret_cast<POINT *>(&rect), 2);
            RedrawWindow(parent, &rect, nullptr,
                         RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN
                             | RDW_UPDATENOW);
        }
    }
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

void addListColumn(HWND list, int index, const wchar_t *title, int width,
                   int fmt = LVCFMT_LEFT) {
    LVCOLUMNW column{};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    column.pszText = const_cast<wchar_t *>(title);
    column.cx = width;
    column.fmt = fmt;
    column.iSubItem = index;
    ListView_InsertColumn(list, index, &column);
}

void setListColumnText(HWND list, int index, const std::wstring &text) {
    if (!list) return;
    LVCOLUMNW column{};
    column.mask = LVCF_TEXT;
    column.iSubItem = index;
    column.pszText = const_cast<wchar_t *>(text.c_str());
    ListView_SetColumn(list, index, &column);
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
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = className();
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    HMENU menu = buildMenu();

    HDC screen = GetDC(nullptr);
    int screenDpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen) ReleaseDC(nullptr, screen);
    if (screenDpi < 72 || screenDpi > 480) screenDpi = 96;
    int width = MulDiv(m_settings->windowW, screenDpi, 96);
    int height = MulDiv(m_settings->windowH, screenDpi, 96);
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    if (m_settings->windowSaved && m_settings->windowW >= 780
        && m_settings->windowH >= 520) {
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
        0, className(), kWindowTitle, WS_OVERLAPPEDWINDOW, x,
        y, width, height, nullptr, menu, m_instance, this);
    if (!m_hwnd) {
        if (menu) DestroyMenu(menu);
        return false;
    }
    m_menu = menu;
    updateMenuChecks();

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
    if (m_boldFont && m_boldFont != m_font) {
        DeleteObject(m_boldFont);
    }
    if (m_font
        && reinterpret_cast<HGDIOBJ>(m_font)
               != GetStockObject(DEFAULT_GUI_FONT)) {
        DeleteObject(m_font);
    }
    m_font = nullptr;
    m_boldFont = nullptr;
    m_hwnd = nullptr;
    m_menu = nullptr;
}

void MainWindow::onSize(int width, int height) {
    (void)width;
    (void)height;
    m_deferTextFit = true;
    m_playerTextCache.clear();
    m_playerTextKeys.clear();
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
}

HWND MainWindow::createStatic(int id, const wchar_t *text, DWORD style) {
    return CreateWindowExW(
        WS_EX_TRANSPARENT, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, 0, 0, 0, 0, m_hwnd,
        id ? reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)) : nullptr,
        m_instance, nullptr);
}

HWND MainWindow::createButton(int id, const wchar_t *text,
                              bool defaultButton) {
    return CreateWindowExW(
        0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS
            | (defaultButton ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON),
        0, 0, 0, 0, m_hwnd,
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
    m_tree = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | TVS_HASLINES
            | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS,
        0, 0, 0, 0, m_hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TREE)), m_instance,
        nullptr);

    // ---- Overview page (prayer list) ------------------------------------
    m_overviewTitle = createStatic(
        IDC_OVERVIEW_TITLE, tr(L"Уроки намаза", L"Prayer lessons").c_str(),
        SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_overviewSubtitle = createStatic(
        IDC_OVERVIEW_SUBTITLE,
        tr(L"Выберите намаз, чтобы открыть пошаговый урок.",
           L"Select a prayer to open the step-by-step lesson.")
            .c_str(),
        SS_LEFT | SS_NOPREFIX);
    m_prayerList = createListView(
        IDC_PRAYER_LIST, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    addListColumn(m_prayerList, 0, tr(L"Намаз", L"Prayer").c_str(), 150);
    addListColumn(m_prayerList, 1, tr(L"Ракааты", L"Rakaats").c_str(), 70,
                  LVCFMT_RIGHT);
    addListColumn(m_prayerList, 2, tr(L"Время", L"Time").c_str(), 96);
    m_prayerDetail = createRichEdit(IDC_PRAYER_DETAIL, false);
    m_prayerStart = createButton(
        IDC_PRAYER_START, tr(L"Открыть урок", L"Open lesson").c_str(), true);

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
    m_player.prev =
        createButton(IDC_STEP_PREV, tr(L"Назад", L"Back").c_str());
    m_player.restart = createButton(
        IDC_STEP_RESTART, tr(L"Начать сначала", L"Restart").c_str());
    m_player.next =
        createButton(IDC_STEP_NEXT, tr(L"Далее", L"Next").c_str(), true);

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
    m_wudu.prev =
        createButton(IDC_WUDU_PREV, tr(L"Назад", L"Back").c_str());
    m_wudu.restart = createButton(
        IDC_WUDU_RESTART, tr(L"Начать сначала", L"Restart").c_str());
    m_wudu.next =
        createButton(IDC_WUDU_NEXT, tr(L"Далее", L"Next").c_str(), true);

    // ---- Positions page --------------------------------------------------
    m_posTitle = createStatic(
        IDC_POS_TITLE, tr(L"Позы намаза", L"Prayer positions").c_str(),
        SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_posSubtitle = createStatic(
        IDC_POS_SUBTITLE,
        tr(L"Выберите позу, чтобы увидеть иллюстрацию и описание.",
           L"Select a position to see the illustration and description.")
            .c_str(),
        SS_LEFT | SS_NOPREFIX);
    m_posList = createListView(
        IDC_POS_LIST, LVS_EX_DOUBLEBUFFER,
        LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_AUTOARRANGE);
    m_posImage = createBitmapStatic(IDC_POS_IMAGE);
    m_posName = createStatic(IDC_POS_NAME, L"",
                             SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_posText = createStatic(IDC_POS_TEXT, L"", SS_LEFT | SS_NOPREFIX);

    // ---- About the prayer: index page -----------------------------------
    m_aboutTitleBar = createStatic(
        IDC_ABOUT_TITLE_BAR, tr(L"О намазе", L"About prayer").c_str(),
        SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_aboutSubtitle = createStatic(
        IDC_ABOUT_SUBTITLE,
        tr(L"Выберите тему, чтобы открыть статью.",
           L"Select a topic to open the article.")
            .c_str(),
        SS_LEFT | SS_NOPREFIX);
    m_aboutList = createListView(
        IDC_ABOUT_LIST, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS);
    addListColumn(m_aboutList, 0, tr(L"Тема", L"Topic").c_str(), 260);
    addListColumn(m_aboutList, 1, tr(L"О чём", L"About").c_str(), 420);
    m_aboutOpen = createButton(
        IDC_ABOUT_OPEN, tr(L"Открыть статью", L"Open article").c_str(), true);

    // ---- Article page ----------------------------------------------------
    m_articleTitle = createStatic(IDC_ARTICLE_TITLE, L"",
                                  SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_articleSubtitle = createStatic(IDC_ARTICLE_SUBTITLE, L"",
                                     SS_LEFT | SS_NOPREFIX);
    m_articleText = createRichEdit(IDC_ARTICLE_TEXT);

    // ---- Formulas page ---------------------------------------------------
    m_formTitle = createStatic(IDC_FORM_TITLE,
                               tr(L"Формулы", L"Formulas").c_str(),
                               SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_formSubtitle = createStatic(
        IDC_FORM_SUBTITLE,
        tr(L"Такбир, сана, ташаххуд, салават и дуа в одном месте.",
           L"Takbir, sana, tashahhud, salawat and dua in one place.")
            .c_str(),
        SS_LEFT | SS_NOPREFIX);
    m_formText = createRichEdit(IDC_FORM_TEXT);

    // ---- Short surahs page ----------------------------------------------
    m_suraTitle = createStatic(IDC_SURA_TITLE,
                               tr(L"Короткие суры", L"Short surahs").c_str(),
                               SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE);
    m_suraSubtitle = createStatic(
        IDC_SURA_SUBTITLE,
        tr(L"Транслитерация четырёх сур.",
           L"Transliteration of four surahs.")
            .c_str(),
        SS_LEFT | SS_NOPREFIX);
    m_suraText = createRichEdit(IDC_SURA_TEXT);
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

    HWND baseControls[] = {
        m_tree, m_overviewSubtitle, m_prayerList, m_prayerDetail,
        m_prayerStart, m_player.counter, m_player.text, m_player.prev,
        m_player.restart, m_player.next, m_wudu.counter, m_wudu.text,
        m_wudu.prev, m_wudu.restart, m_wudu.next, m_posSubtitle, m_posList,
        m_posText, m_aboutSubtitle, m_aboutList, m_aboutOpen,
        m_articleSubtitle, m_articleText, m_formSubtitle, m_formText,
        m_suraSubtitle, m_suraText,
    };
    for (HWND control : baseControls) {
        if (control) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(m_font), TRUE);
        }
    }
    HWND boldControls[] = {
        m_overviewTitle, m_player.title, m_wudu.title, m_posTitle,
        m_posName, m_aboutTitleBar, m_articleTitle, m_formTitle, m_suraTitle,
    };
    for (HWND control : boldControls) {
        if (control) {
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(m_boldFont), TRUE);
        }
    }
}

void MainWindow::applyZOrder() {
    std::vector<HWND> bottomToTop;
    auto add = [&bottomToTop](HWND w) {
        if (w) bottomToTop.push_back(w);
    };
    add(m_tree);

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
    add(m_posText);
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
        m_posList,
        m_aboutList, m_aboutOpen,
        m_articleText, m_formText, m_suraText,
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
    const bool previousSuppress = m_suppressTreeEvents;
    m_suppressTreeEvents = true;
    TreeView_DeleteAllItems(m_tree);
    m_treeData.clear();
    m_prayerNodes.assign(m_guide->prayers().size(), nullptr);
    m_articleNodes.clear();

    m_treeRootOverview = addTreeItem(
        nullptr, tr(L"Намаз", L"Prayer"), {TreeNodeKind::Overview, 0, 0});
    for (size_t i = 0; i < m_guide->prayers().size(); ++i) {
        const PrayerInfo &prayer = m_guide->prayers()[i];
        m_prayerNodes[i] = addTreeItem(
            m_treeRootOverview, wide(prayer.name),
            {TreeNodeKind::Prayer, static_cast<int>(i), 0});
    }

    m_treeWudu = addTreeItem(
        nullptr, tr(L"Омовение (вуду)", L"Ablution (wudu)"),
        {TreeNodeKind::Wudu, 0, 0});
    m_treePositions = addTreeItem(
        nullptr, tr(L"Позы намаза", L"Prayer positions"),
        {TreeNodeKind::Positions, 0, 0});
    m_treeAbout = addTreeItem(
        nullptr, tr(L"О намазе", L"About prayer"),
        {TreeNodeKind::About, 0, 0});
    for (size_t i = 0; i < m_guide->articles().size(); ++i) {
        m_articleNodes.push_back(addTreeItem(
            m_treeAbout, wide(m_guide->articles()[i].title),
            {TreeNodeKind::Article, static_cast<int>(i), 0}));
    }
    m_treeFormulas = addTreeItem(
        nullptr, tr(L"Формулы", L"Formulas"),
        {TreeNodeKind::Formulas, 0, 0});
    m_treeSurahs = addTreeItem(
        nullptr, tr(L"Короткие суры", L"Short surahs"),
        {TreeNodeKind::Surahs, 0, 0});

    TreeView_Expand(m_tree, m_treeRootOverview, TVE_EXPAND);
    m_suppressTreeEvents = previousSuppress;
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
    if (m_treeRootOverview) {
        TreeView_Expand(m_tree, m_treeRootOverview, TVE_EXPAND);
    }
    const bool aboutPage =
        m_page == PageKind::AboutIndex || m_page == PageKind::Article;
    if (m_treeAbout) {
        TreeView_Expand(m_tree, m_treeAbout, aboutPage ? TVE_EXPAND
                                                       : TVE_COLLAPSE);
    }
    switch (m_page) {
    case PageKind::Overview:
        selectTreeItem(m_treeRootOverview);
        break;
    case PageKind::Prayer: {
        if (m_prayerNodes.empty()) break;
        const int index = std::clamp(
            m_prayerSelected, 0, static_cast<int>(m_prayerNodes.size()) - 1);
        selectTreeItem(m_prayerNodes[static_cast<size_t>(index)]);
        break;
    }
    case PageKind::Wudu:
        selectTreeItem(m_treeWudu);
        break;
    case PageKind::Positions:
        selectTreeItem(m_treePositions);
        break;
    case PageKind::AboutIndex:
        selectTreeItem(m_treeAbout);
        break;
    case PageKind::Article: {
        if (!m_articleNodes.empty()) {
            const int index = std::clamp(
                m_articleSelected, 0,
                static_cast<int>(m_articleNodes.size()) - 1);
            selectTreeItem(m_articleNodes[static_cast<size_t>(index)]);
        }
        break;
    }
    case PageKind::Formulas:
        selectTreeItem(m_treeFormulas);
        break;
    case PageKind::Surahs:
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
    case TreeNodeKind::Wudu:
        activateWudu(m_wuduStep, false);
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

void MainWindow::layoutSimplePage(const RECT &inner, HWND title, HWND subtitle,
                                  HWND text, HDC dc, int fontH, int headingH) {
    (void)dc;
    const int x = inner.left;
    const int w = std::max<int>(sx(100), inner.right - inner.left);
    int y = inner.top;
    if (title) {
        MoveWindow(title, x, y, w, headingH + sx(2), TRUE);
    }
    y += headingH + sx(2);
    if (subtitle && !controlText(subtitle).empty()) {
        y += sx(4);
        MoveWindow(subtitle, x, y, w, fontH + sx(2), TRUE);
        y += fontH + sx(2);
    }
    y += sx(11);
    if (text) {
        MoveWindow(text, x, y, w, std::max<int>(sx(60), inner.bottom - y), TRUE);
    }
}

void MainWindow::layoutOverview(const RECT &inner, HDC dc, int fontH,
                                int headingH) {
    const int x = inner.left;
    const int w = std::max<int>(sx(100), inner.right - inner.left);
    int y = inner.top;
    if (m_overviewTitle) {
        MoveWindow(m_overviewTitle, x, y, w, headingH + sx(2), TRUE);
    }
    y += headingH + sx(2) + sx(4);
    if (m_overviewSubtitle) {
        MoveWindow(m_overviewSubtitle, x, y, w, fontH + sx(2), TRUE);
    }
    y += fontH + sx(2) + sx(11);
    const int listTop = y;

    const int btnH = std::max(sx(23), fontH + sx(6));
    const int descH = std::max(sx(270), fontH * 14 + sx(8));
    const int buttonTextW = dc
        ? measureTextWidth(dc, m_font, tr(L"Открыть урок", L"Open lesson"))
        : sx(80);
    const int btnW = std::max(sx(75), buttonTextW + sx(24));
    const int buttonY = inner.bottom - btnH;
    if (m_prayerStart) {
        MoveWindow(m_prayerStart, x + w - btnW, buttonY, btnW, btnH, TRUE);
        const int selected =
            ListView_GetNextItem(m_prayerList, -1, LVNI_SELECTED);
        EnableWindow(m_prayerStart, selected >= 0 ? TRUE : FALSE);
    }
    const int descY = buttonY - sx(7) - descH;
    if (m_prayerDetail) {
        MoveWindow(m_prayerDetail, x, descY, w, descH, TRUE);
    }
    const int listH = std::max(sx(80), descY - sx(7) - listTop);
    if (m_prayerList) {
        MoveWindow(m_prayerList, x, listTop, w, listH, TRUE);
    }

    if (m_prayerList && dc) {
        int col1 = measureTextWidth(dc, m_font, tr(L"Ракааты", L"Rakaats"));
        int col2 = measureTextWidth(dc, m_font, tr(L"Время", L"Time"));
        for (const PrayerInfo &prayer : m_guide->prayers()) {
            col1 = std::max(col1,
                            measureTextWidth(dc, m_font, wide(prayer.rakaats)));
            col2 = std::max(col2,
                            measureTextWidth(dc, m_font, wide(prayer.duration)));
        }
        col1 = std::max(sx(60), col1 + sx(28));
        col2 = std::max(sx(80), col2 + sx(28));
        RECT rc{};
        GetClientRect(m_prayerList, &rc);
        const int listW = std::max(
            sx(120), static_cast<int>(rc.right - rc.left)
                         - GetSystemMetrics(SM_CXVSCROLL) - sx(4));
        const int col0 = std::max(sx(90), listW - col1 - col2);
        ListView_SetColumnWidth(m_prayerList, 0, col0);
        ListView_SetColumnWidth(m_prayerList, 1, col1);
        ListView_SetColumnWidth(m_prayerList, 2, col2);
    }
}

void MainWindow::applyPlayerText(PlayerUi &ui, bool prayerPlayer) {
    if (!ui.text) return;
    const bool showArabic = m_settings ? m_settings->showArabic : true;
    const bool showTranslit = m_settings ? m_settings->showTransliteration : true;
    const bool showExplanations =
        m_settings ? m_settings->showExplanations : true;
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
            + (showAr ? "a1" : "a0") + (showTranslit ? "t1" : "t0")
            + (showExplanations ? "e1" : "e0");
        if (m_prayerFinished) {
            key += ":fin";
            doc = buildFinishDocument(m_guide->text(
                "namaz.last_info_title",
                utf8(tr(L"Намаз завершен", L"Prayer completed"))));
        } else if (!prayer.steps.empty()) {
            const int step = std::clamp(
                m_prayerStep, 0, static_cast<int>(prayer.steps.size()) - 1);
            key += ":s" + std::to_string(step);
            doc = buildStepDocument(prayer.steps[static_cast<size_t>(step)],
                                    showAr, showTranslit, showExplanations);
        } else {
            key += ":empty";
            doc = buildFinishDocument(
                utf8(tr(L"Данные не найдены.", L"Data not found.")));
        }
    } else {
        const auto &steps = m_guide->taharatSteps();
        if (steps.empty()) return;
        key = std::string("w:")
            + (showAr ? "a1" : "a0") + (showTranslit ? "t1" : "t0")
            + (showExplanations ? "e1" : "e0");
        if (m_wuduFinished) {
            key += ":fin";
            doc = buildFinishDocument(
                utf8(tr(L"Омовение завершено", L"Ablution completed")));
        } else {
            const int step = std::clamp(
                m_wuduStep, 0, static_cast<int>(steps.size()) - 1);
            key += ":s" + std::to_string(step);
            doc = buildStepDocument(steps[static_cast<size_t>(step)], showAr,
                                    showTranslit, showExplanations);
        }
    }
    RECT rc{};
    GetClientRect(ui.text, &rc);
    key = uiLanguageCode() + ":"
        + (m_guide ? m_guide->contentLanguage() : std::string("ru"))
        + ":" + key + ":" + std::to_string(rc.right - rc.left) + "x"
        + std::to_string(rc.bottom - rc.top);
    auto it = m_playerTextKeys.find(ui.text);
    if (it != m_playerTextKeys.end() && it->second == key) return;
    if (m_deferTextFit) return;
    auto cached = m_playerTextCache.find(key);
    if (cached != m_playerTextCache.end()) {
        applyTextDocument(ui.text, cached->second.doc, m_systemFace);
        ShowScrollBar(ui.text, SB_VERT,
                      cached->second.fitted ? FALSE : TRUE);
        m_playerOverflow = !cached->second.fitted;
        m_playerTextKeys[ui.text] = key;
        return;
    }
    TextDocument fittedDoc;
    const bool fitted =
        fitDocumentToWindow(ui.text, doc, m_systemFace, fittedDoc);
    m_playerTextCache.emplace(
        key, CachedPlayerText{std::move(fittedDoc), fitted});
    ShowScrollBar(ui.text, SB_VERT, fitted ? FALSE : TRUE);
    m_playerOverflow = !fitted;
    m_playerTextKeys[ui.text] = key;
}

void MainWindow::layoutPlayer(const RECT &inner, PlayerUi &ui,
                              const std::vector<std::string> &images,
                              bool vertical, bool prayerPlayer, HDC dc,
                              int fontH, int headingH) {
    const int left = inner.left;
    const int right = inner.right;
    const int y = inner.top;
    const int btnH = std::max(sx(23), fontH + sx(6));
    const int titleH = headingH + sx(2);
    const int gap = sx(7);
    const int gapSide = sx(11);

    if (ui.title) {
        const int counterTextW = dc
            ? measureTextWidth(dc, m_font,
                               tr(L"Шаг 210 из 210", L"Step 210 of 210"))
                + sx(8)
            : sx(140);
        const int titleW = std::max<int>(sx(60), right - left - counterTextW - gap);
        MoveWindow(ui.title, left, y, titleW, titleH, TRUE);
        if (ui.counter) {
            MoveWindow(ui.counter, right - counterTextW, y, counterTextW,
                       titleH, TRUE);
        }
    }

    const int progressY = y + titleH + gap;
    const int progressH = sx(15);
    if (ui.progress) {
        MoveWindow(ui.progress, left, progressY, std::max(sx(100), right - left),
                   progressH, TRUE);
    }

    const int controlsY = inner.bottom - btnH;
    if (dc) {
        const int leftW = std::max(
            sx(75),
            std::max(measureTextWidth(dc, m_font, tr(L"Назад", L"Back")),
                     measureTextWidth(dc, m_font,
                                      tr(L"Начать сначала", L"Restart")))
                + sx(24));
        const int nextW = std::max(
            sx(75),
            std::max({measureTextWidth(dc, m_font, tr(L"Далее", L"Next")),
                      measureTextWidth(dc, m_font,
                                       tr(L"Завершить", L"Finish")),
                      measureTextWidth(dc, m_font, tr(L"Готово", L"Done"))})
                + sx(24));
        if (ui.prev) MoveWindow(ui.prev, left, controlsY, leftW, btnH, TRUE);
        if (ui.restart) {
            MoveWindow(ui.restart, left + leftW + gap, controlsY, leftW, btnH,
                       TRUE);
        }
        if (ui.next) {
            MoveWindow(ui.next, right - nextW, controlsY, nextW, btnH, TRUE);
        }
    }

    const int contentTop = progressY + progressH + gapSide;
    const int contentBottom = controlsY - gapSide;
    const int contentH = std::max<int>(sx(80), contentBottom - contentTop);
    const int contentW = std::max<int>(sx(100), right - left);

    if (images.empty()) {
        ShowWindow(ui.image1, SW_HIDE);
        ShowWindow(ui.image2, SW_HIDE);
        MoveWindow(ui.text, left, contentTop, contentW, contentH, TRUE);
        applyPlayerText(ui, prayerPlayer);
        return;
    }
    // Illustration and text panes share equal width and full content height.
    const int paneW = std::max(sx(120), (contentW - gapSide) / 2);
    ShowWindow(ui.image1, SW_SHOW);
    if (images.size() >= 2) {
        ShowWindow(ui.image2, SW_SHOW);
        if (vertical) {
            const int half = (contentH - gap) / 2;
            MoveWindow(ui.image1, left, contentTop, paneW, half, TRUE);
            MoveWindow(ui.image2, left, contentTop + half + gap, paneW,
                       contentH - half - gap, TRUE);
        } else {
            const int half = (paneW - gap) / 2;
            MoveWindow(ui.image1, left, contentTop, half, contentH, TRUE);
            MoveWindow(ui.image2, left + half + gap, contentTop,
                       paneW - half - gap, contentH, TRUE);
        }
        setImageBitmap(ui.image1, images[0]);
        setImageBitmap(ui.image2, images[1]);
    } else {
        ShowWindow(ui.image2, SW_HIDE);
        MoveWindow(ui.image1, left, contentTop, paneW, contentH, TRUE);
        setImageBitmap(ui.image1, images[0]);
    }
    const int textX = left + paneW + gapSide;
    MoveWindow(ui.text, textX, contentTop, paneW, contentH, TRUE);
    applyPlayerText(ui, prayerPlayer);
}

void MainWindow::layoutPositions(const RECT &inner, int fontH,
                                 int headingH) {
    const int x = inner.left;
    const int w = std::max<int>(sx(100), inner.right - inner.left);
    int y = inner.top;
    if (m_posTitle) {
        MoveWindow(m_posTitle, x, y, w, headingH + sx(2), TRUE);
    }
    y += headingH + sx(2) + sx(4);
    if (m_posSubtitle) {
        MoveWindow(m_posSubtitle, x, y, w, fontH + sx(2), TRUE);
    }
    y += fontH + sx(2) + sx(11);
    const int contentTop = y;
    const int contentBottom = inner.bottom;
    const int contentH = std::max<int>(sx(100), contentBottom - contentTop);
    const int gap = sx(11);
    const int galleryW =
        std::clamp(w * 32 / 100, sx(190), sx(320));
    if (m_posList) {
        MoveWindow(m_posList, x, contentTop, galleryW, contentH, TRUE);
        ListView_SetIconSpacing(m_posList, sx(92), sx(116));
    }
    const int dx = x + galleryW + gap;
    const int availableW = std::max<int>(sx(160), inner.right - dx);
    // The illustration and the text column always share the same width and
    // the same full content height, so both scale together with the window.
    const int panelW = std::max<int>(sx(80), (availableW - gap) / 2);
    if (m_posImage) {
        MoveWindow(m_posImage, dx, contentTop, panelW, contentH, TRUE);
    }
    const int textX = dx + panelW + gap;
    const int nameH = headingH + sx(2);
    if (m_posName) {
        MoveWindow(m_posName, textX, contentTop, panelW, nameH, TRUE);
    }
    const int textY = contentTop + nameH + sx(7);
    if (m_posText) {
        const int textH =
            std::max<int>(fontH + sx(2), contentBottom - textY);
        MoveWindow(m_posText, textX, textY, panelW, textH, TRUE);
    }
    if (!m_guide->positions().empty() && m_posImage) {
        const int idx = std::clamp(
            m_positionSelected, 0,
            static_cast<int>(m_guide->positions().size()) - 1);
        setImageBitmap(
            m_posImage, m_guide->positions()[static_cast<size_t>(idx)].imageKey);
    }
}

void MainWindow::layoutAboutIndex(const RECT &inner, HDC dc, int fontH,
                                  int headingH) {
    const int x = inner.left;
    const int w = std::max<int>(sx(100), inner.right - inner.left);
    int y = inner.top;
    if (m_aboutTitleBar) {
        MoveWindow(m_aboutTitleBar, x, y, w, headingH + sx(2), TRUE);
    }
    y += headingH + sx(2) + sx(4);
    if (m_aboutSubtitle) {
        MoveWindow(m_aboutSubtitle, x, y, w, fontH + sx(2), TRUE);
    }
    y += fontH + sx(2) + sx(11);
    const int listTop = y;
    const int btnH = std::max(sx(23), fontH + sx(6));
    const int btnTextW = dc
        ? measureTextWidth(dc, m_font, tr(L"Открыть статью", L"Open article"))
        : sx(90);
    const int btnW = std::max(sx(75), btnTextW + sx(24));
    const int buttonY = inner.bottom - btnH;
    if (m_aboutOpen) {
        MoveWindow(m_aboutOpen, x + w - btnW, buttonY, btnW, btnH, TRUE);
        const int selected =
            ListView_GetNextItem(m_aboutList, -1, LVNI_SELECTED);
        EnableWindow(m_aboutOpen, selected >= 0 ? TRUE : FALSE);
    }
    const int listH = std::max(sx(80), buttonY - sx(11) - listTop);
    if (m_aboutList) {
        MoveWindow(m_aboutList, x, listTop, w, listH, TRUE);
        RECT rc{};
        GetClientRect(m_aboutList, &rc);
        const int listW = std::max(
            sx(120), static_cast<int>(rc.right - rc.left)
                         - GetSystemMetrics(SM_CXVSCROLL) - sx(4));
        const int col0 = std::max(sx(140), w * 45 / 100);
        ListView_SetColumnWidth(m_aboutList, 0, col0);
        ListView_SetColumnWidth(m_aboutList, 1,
                                std::max(sx(100), listW - col0));
    }
}

void MainWindow::layout() {
    if (!m_hwnd || !m_tree) return;
    RECT client{};
    GetClientRect(m_hwnd, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    HDC dc = GetDC(m_hwnd);
    const int fontH = measureFontHeight(dc, m_font);
    const int headingH = measureFontHeight(dc, m_boldFont);

    const int pad = sx(11);
    const int gapSide = sx(11);
    const int treeW = std::clamp(width * 25 / 100, sx(190), sx(310));
    const int treeX = pad;
    const int treeY = pad;
    const int treeH = std::max(sx(100), height - pad * 2);
    MoveWindow(m_tree, treeX, treeY, treeW, treeH, TRUE);

    const int innerX = treeX + treeW + gapSide;
    const int innerW = std::max(sx(200), width - pad - innerX);
    const RECT inner{innerX, treeY, innerX + innerW, treeY + treeH};

    switch (m_page) {
    case PageKind::Overview:
        layoutOverview(inner, dc, fontH, headingH);
        break;
    case PageKind::Prayer:
        layoutPlayer(inner, m_player, prayerImages(), prayerImagesVertical(),
                     true, dc, fontH, headingH);
        break;
    case PageKind::Wudu:
        layoutPlayer(inner, m_wudu, wuduImages(), wuduImagesVertical(), false,
                     dc, fontH, headingH);
        break;
    case PageKind::Positions:
        layoutPositions(inner, fontH, headingH);
        break;
    case PageKind::AboutIndex:
        layoutAboutIndex(inner, dc, fontH, headingH);
        break;
    case PageKind::Article:
        layoutSimplePage(inner, m_articleTitle, m_articleSubtitle, m_articleText,
                         dc, fontH, headingH);
        break;
    case PageKind::Formulas:
        layoutSimplePage(inner, m_formTitle, m_formSubtitle, m_formText, dc,
                         fontH, headingH);
        break;
    case PageKind::Surahs:
        layoutSimplePage(inner, m_suraTitle, m_suraSubtitle, m_suraText, dc,
                         fontH, headingH);
        break;
    }
    if (dc) ReleaseDC(m_hwnd, dc);

    m_minTrackWidth = sx(780);
    m_minTrackHeight = sx(520);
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
    if (m_prayerStart && m_prayerList) {
        const int selected =
            ListView_GetNextItem(m_prayerList, -1, LVNI_SELECTED);
        EnableWindow(m_prayerStart, selected >= 0 ? TRUE : FALSE);
    }
}

void MainWindow::updatePositionsDetail() {
    const auto &positions = m_guide->positions();
    if (positions.empty()) return;
    m_positionSelected = std::clamp(
        m_positionSelected, 0, static_cast<int>(positions.size()) - 1);
    const PositionInfo &position =
        positions[static_cast<size_t>(m_positionSelected)];
    setControlText(m_posName, wide(position.name));
    setControlText(m_posText, wide(position.description));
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
        tr(L"Шаг ", L"Step ")
        + std::to_wstring(m_prayerFinished ? total : m_prayerStep + 1)
        + tr(L" из ", L" of ") + std::to_wstring(total);
    setControlText(m_player.counter, counter);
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
        setControlText(m_player.next, tr(L"Готово", L"Done"));
    } else {
        setControlText(m_player.next,
                       m_prayerStep == total - 1
                           ? tr(L"Завершить", L"Finish")
                           : tr(L"Далее", L"Next"));
    }
}

void MainWindow::updateWuduView() {
    const auto &steps = m_guide->taharatSteps();
    const int total = static_cast<int>(steps.size());
    if (total <= 0) return;
    setControlText(m_wudu.title, tr(L"Омовение (вуду)", L"Ablution (wudu)"));
    m_wuduStep = std::clamp(m_wuduStep, 0, total - 1);
    const std::wstring counter =
        tr(L"Шаг ", L"Step ")
        + std::to_wstring(m_wuduFinished ? total : m_wuduStep + 1)
        + tr(L" из ", L" of ") + std::to_wstring(total);
    setControlText(m_wudu.counter, counter);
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
        setControlText(m_wudu.next, tr(L"Готово", L"Done"));
    } else {
        setControlText(m_wudu.next,
                       m_wuduStep == total - 1
                           ? tr(L"Завершить", L"Finish")
                           : tr(L"Далее", L"Next"));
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
    updateMenuChecks();
    refreshWindowTitle();
    focusPageDefault();
}

void MainWindow::refreshWindowTitle() {
    std::wstring title = L"Salaat Guide";
    switch (m_page) {
    case PageKind::Overview:
        title = L"Salaat Guide";
        break;
    case PageKind::Prayer:
        if (!m_guide->prayers().empty()) {
            const int idx = std::clamp(
                m_prayerSelected, 0,
                static_cast<int>(m_guide->prayers().size()) - 1);
            title = wide(m_guide->prayers()[static_cast<size_t>(idx)].name)
                + L" — Salaat Guide";
        }
        break;
    case PageKind::Wudu:
        title = tr(L"Омовение (вуду)", L"Ablution (wudu)")
            + L" — Salaat Guide";
        break;
    case PageKind::Positions:
        title = tr(L"Позы намаза", L"Prayer positions") + L" — Salaat Guide";
        break;
    case PageKind::AboutIndex:
        title = tr(L"О намазе", L"About prayer") + L" — Salaat Guide";
        break;
    case PageKind::Article:
        if (!m_guide->articles().empty()) {
            const int idx = std::clamp(
                m_articleSelected, 0,
                static_cast<int>(m_guide->articles().size()) - 1);
            title = wide(m_guide->articles()[static_cast<size_t>(idx)].title)
                + L" — Salaat Guide";
        }
        break;
    case PageKind::Formulas:
        title = tr(L"Формулы", L"Formulas") + L" — Salaat Guide";
        break;
    case PageKind::Surahs:
        title = tr(L"Короткие суры", L"Short surahs") + L" — Salaat Guide";
        break;
    }
    SetWindowTextW(m_hwnd, title.c_str());
}

HMENU MainWindow::buildMenu() const {
    HMENU menu = CreateMenu();
    if (!menu) return nullptr;
    auto append = [](HMENU parent, UINT flags, UINT_PTR id,
                     const std::wstring &text) {
        AppendMenuW(parent, flags, id, text.c_str());
    };
    auto addPopup = [](HMENU parent, const std::wstring &title) {
        HMENU sub = CreatePopupMenu();
        AppendMenuW(parent, MF_POPUP | MF_STRING,
                    reinterpret_cast<UINT_PTR>(sub), title.c_str());
        return sub;
    };

    HMENU prayer = addPopup(menu, tr(L"&Намаз", L"&Prayer"));
    append(prayer, MF_STRING, IDM_NAV_OVERVIEW,
           tr(L"Все &уроки\tCtrl+1", L"All &lessons\tCtrl+1"));
    append(prayer, MF_SEPARATOR, 0, L"");
    append(prayer, MF_STRING, IDM_PRAYER_FAJR,
           tr(L"&Фаджр намаз", L"&Fajr prayer"));
    append(prayer, MF_STRING, IDM_PRAYER_DHUHR,
           tr(L"&Зухр намаз", L"&Dhuhr prayer"));
    append(prayer, MF_STRING, IDM_PRAYER_ASR,
           tr(L"&Аср намаз", L"&Asr prayer"));
    append(prayer, MF_STRING, IDM_PRAYER_MAGHRIB,
           tr(L"&Магриб намаз", L"&Maghrib prayer"));
    append(prayer, MF_STRING, IDM_PRAYER_ISHA,
           tr(L"&Иша намаз", L"&Isha prayer"));
    append(prayer, MF_STRING, IDM_PRAYER_VITIR,
           tr(L"&Витр намаз", L"&Witr prayer"));
    append(prayer, MF_SEPARATOR, 0, L"");
    append(prayer, MF_STRING, IDM_EXIT, tr(L"В&ыход", L"E&xit"));

    HMENU lesson = addPopup(menu, tr(L"&Урок", L"&Lesson"));
    append(lesson, MF_STRING, IDM_STEP_PREV, tr(L"&Назад", L"&Back"));
    append(lesson, MF_STRING, IDM_STEP_NEXT, tr(L"&Далее", L"&Next"));
    append(lesson, MF_STRING, IDM_RESTART,
           tr(L"Начать &сначала", L"&Restart"));

    HMENU sections = addPopup(menu, tr(L"&Разделы", L"&Sections"));
    append(sections, MF_STRING, IDM_NAV_WUDU,
           tr(L"&Омовение (вуду)\tCtrl+2", L"&Ablution (wudu)\tCtrl+2"));
    append(sections, MF_STRING, IDM_NAV_POSITIONS,
           tr(L"&Позы намаза\tCtrl+3", L"P&rayer positions\tCtrl+3"));
    append(sections, MF_STRING, IDM_NAV_ABOUT,
           tr(L"О &намазе\tCtrl+4", L"A&bout prayer\tCtrl+4"));
    append(sections, MF_SEPARATOR, 0, L"");
    append(sections, MF_STRING, IDM_NAV_FORMULAS,
           tr(L"&Формулы\tCtrl+5", L"&Formulas\tCtrl+5"));
    append(sections, MF_STRING, IDM_NAV_SURAHS,
           tr(L"&Короткие суры\tCtrl+6", L"&Short surahs\tCtrl+6"));

    HMENU view = addPopup(menu, tr(L"&Вид", L"&View"));
    append(view, MF_STRING, IDM_VIEW_ARABIC,
           tr(L"Показывать &арабский", L"Show &Arabic"));
    append(view, MF_STRING, IDM_VIEW_TRANSLIT,
           tr(L"Показывать &транслитерацию", L"Show &transliteration"));
    append(view, MF_STRING, IDM_VIEW_EXPLANATIONS,
           tr(L"Показывать &пояснения", L"Show &explanations"));
    append(view, MF_SEPARATOR, 0, L"");
    append(view, MF_STRING, IDM_TOGGLE_OPEN_LAST,
           tr(L"&Открывать последнее место", L"&Open last position"));
    append(view, MF_SEPARATOR, 0, L"");
    HMENU language = addPopup(view, tr(L"Я&зык", L"&Language"));
    append(language, MF_STRING, IDM_LANG_RU, L"Русский");
    append(language, MF_STRING, IDM_LANG_EN, L"English");

    HMENU help = addPopup(menu, tr(L"С&правка", L"&Help"));
    append(help, MF_STRING, IDM_ABOUT,
           tr(L"&О программе\tF1", L"&About Salaat Guide\tF1"));
    return menu;
}

void MainWindow::applyLocalization() {
    if (!m_hwnd) return;
    HMENU fresh = buildMenu();
    if (fresh) {
        HMENU old = GetMenu(m_hwnd);
        SetMenu(m_hwnd, fresh);
        if (old && old != fresh) DestroyMenu(old);
        m_menu = fresh;
        DrawMenuBar(m_hwnd);
    }

    setControlText(m_overviewTitle, tr(L"Уроки намаза", L"Prayer lessons"));
    setControlText(m_overviewSubtitle,
                   tr(L"Выберите намаз, чтобы открыть пошаговый урок.",
                      L"Select a prayer to open the step-by-step lesson."));
    setControlText(m_prayerStart, tr(L"Открыть урок", L"Open lesson"));
    setControlText(m_player.prev, tr(L"Назад", L"Back"));
    setControlText(m_player.restart,
                   tr(L"Начать сначала", L"Restart"));
    setControlText(m_player.next, tr(L"Далее", L"Next"));
    setControlText(m_wudu.prev, tr(L"Назад", L"Back"));
    setControlText(m_wudu.restart,
                   tr(L"Начать сначала", L"Restart"));
    setControlText(m_wudu.next, tr(L"Далее", L"Next"));
    setControlText(m_posTitle, tr(L"Позы намаза", L"Prayer positions"));
    setControlText(
        m_posSubtitle,
        tr(L"Выберите позу, чтобы увидеть иллюстрацию и описание.",
           L"Select a position to see the illustration and description."));
    setControlText(m_aboutTitleBar, tr(L"О намазе", L"About prayer"));
    setControlText(m_aboutSubtitle,
                   tr(L"Выберите тему, чтобы открыть статью.",
                      L"Select a topic to open the article."));
    setControlText(m_aboutOpen, tr(L"Открыть статью", L"Open article"));
    setControlText(m_formTitle, tr(L"Формулы", L"Formulas"));
    setControlText(
        m_formSubtitle,
        tr(L"Такбир, сана, ташаххуд, салават и дуа в одном месте.",
           L"Takbir, sana, tashahhud, salawat and dua in one place."));
    setControlText(m_suraTitle, tr(L"Короткие суры", L"Short surahs"));
    setControlText(m_suraSubtitle,
                   tr(L"Транслитерация четырёх сур.",
                      L"Transliteration of four surahs."));

    setListColumnText(m_prayerList, 0, tr(L"Намаз", L"Prayer"));
    setListColumnText(m_prayerList, 1, tr(L"Ракааты", L"Rakaats"));
    setListColumnText(m_prayerList, 2, tr(L"Время", L"Time"));
    setListColumnText(m_aboutList, 0, tr(L"Тема", L"Topic"));
    setListColumnText(m_aboutList, 1, tr(L"О чём", L"About"));

    if (m_guide) {
        buildTree();
        populatePrayerList();
        populatePositionsList();
        populateAboutList();
        updatePrayerStepView();
        updateWuduView();
        applyInitialDocuments();
        syncTreeToPage();
    }
    m_playerTextKeys.clear();
    m_playerTextCache.clear();
    refreshActivePage();
}

void MainWindow::updateMenuChecks() {
    if (!m_menu) return;
    const bool openLast = m_settings && m_settings->openLastPosition;
    CheckMenuItem(m_menu, IDM_TOGGLE_OPEN_LAST,
                  MF_BYCOMMAND | (openLast ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuRadioItem(m_menu, IDM_LANG_RU, IDM_LANG_EN,
                       uiEnglish() ? IDM_LANG_EN : IDM_LANG_RU, MF_BYCOMMAND);
    if (m_settings) {
        CheckMenuItem(m_menu, IDM_VIEW_ARABIC,
                      MF_BYCOMMAND
                          | (m_settings->showArabic ? MF_CHECKED : MF_UNCHECKED));
        CheckMenuItem(m_menu, IDM_VIEW_TRANSLIT,
                      MF_BYCOMMAND
                          | (m_settings->showTransliteration ? MF_CHECKED
                                                             : MF_UNCHECKED));
        CheckMenuItem(m_menu, IDM_VIEW_EXPLANATIONS,
                      MF_BYCOMMAND
                          | (m_settings->showExplanations ? MF_CHECKED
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
    m_prayerLastStep[static_cast<size_t>(prayerIndex)] =
        m_prayerFinished ? 0 : m_prayerStep;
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
        m_prayerLastStep[static_cast<size_t>(idx)] =
            m_prayerFinished ? 0 : m_prayerStep;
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
        m_playerTextKeys.clear();
        m_playerTextCache.clear();
        refreshActivePage();
        break;
    }
    case IDM_VIEW_EXPLANATIONS:
        m_settings->showExplanations = !m_settings->showExplanations;
        saveSettings();
        updateMenuChecks();
        m_playerTextKeys.clear();
        m_playerTextCache.clear();
        refreshActivePage();
        break;
    case IDM_TOGGLE_OPEN_LAST:
        m_settings->openLastPosition = !m_settings->openLastPosition;
        updateMenuChecks();
        saveSettings();
        break;
    case IDM_LANG_RU:
    case IDM_LANG_EN: {
        const std::string code = id == IDM_LANG_EN ? "en" : "ru";
        if (m_settings->language == code && uiLanguageCode() == code) break;
        m_settings->language = code;
        setUiLanguage(code);
        if (m_guide) m_guide->setContentLanguage(code);
        saveSettings();
        applyLocalization();
        break;
    }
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
        tr(L"Не удалось сохранить параметры:\n",
           L"Could not save settings:\n")
        + m_settingsPath + L"\n\n" + error;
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
    if (MulDiv(width, 96, dpi) >= 780 && MulDiv(height, 96, dpi) >= 520) {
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
    m_settings->lastPrayerStep = m_prayerFinished ? 0 : m_prayerStep;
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
            if ((inPrayer
                 && (focus == m_player.text || focus == m_player.next))
                || (inWudu
                    && (focus == m_wudu.text || focus == m_wudu.next))) {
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
                    layout();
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
            if (changed->uChanged & LVIF_STATE) {
                if ((changed->uNewState & LVIS_SELECTED)
                    && !(changed->uOldState & LVIS_SELECTED)) {
                    const int index = listItemIndex(m_aboutList, changed->iItem);
                    if (index >= 0) m_aboutSelected = index;
                }
                if (m_aboutOpen) {
                    const int selected =
                        ListView_GetNextItem(m_aboutList, -1, LVNI_SELECTED);
                    EnableWindow(m_aboutOpen, selected >= 0 ? TRUE : FALSE);
                }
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
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        HWND control = reinterpret_cast<HWND>(lParam);
        wchar_t className[64] = L"";
        if (control) GetClassNameW(control, className, 64);
        const bool windowBackground =
            message == WM_CTLCOLOREDIT
            || _wcsnicmp(className, L"RICHEDIT", 8) == 0
            || _wcsicmp(className, L"EDIT") == 0;
        if (windowBackground) {
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, GetSysColor(COLOR_WINDOW));
            SetTextColor(dc, GetSysColor(
                control && !IsWindowEnabled(control)
                    ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
            return reinterpret_cast<LRESULT>(
                GetSysColorBrush(COLOR_WINDOW));
        }
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(
            control && !IsWindowEnabled(control)
                ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
    }
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        HWND control = reinterpret_cast<HWND>(lParam);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(
            control && !IsWindowEnabled(control)
                ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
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
            || id == IDM_VIEW_EXPLANATIONS
            || id == IDM_LANG_RU || id == IDM_LANG_EN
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
