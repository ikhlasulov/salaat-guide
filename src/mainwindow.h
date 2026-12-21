#pragma once

#include <map>
#include <string>
#include <vector>

#include "dialogs.h"
#include "guide.h"
#include "render.h"
#include "settings.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>

struct PlayerUi {
    HWND title = nullptr;
    HWND counter = nullptr;
    HWND progress = nullptr;
    HWND image1 = nullptr;
    HWND image2 = nullptr;
    HWND text = nullptr;
    HWND prev = nullptr;
    HWND restart = nullptr;
    HWND next = nullptr;
};

enum class PageKind {
    Overview,
    Prayer,
    Wudu,
    Positions,
    AboutIndex,
    Article,
    Formulas,
    Surahs,
};

// Main window built exclusively from standard Windows controls. See
// IMPORTANT.md: no owner-drawn controls, custom colours or custom icons.
// Structure: menu -> toolbar -> navigation tree (left) + white content page
// (right) -> status bar. Illustrations are content images displayed by
// standard STATIC bitmap controls and a standard ImageList.
class MainWindow {
public:
    MainWindow(HINSTANCE instance, AppSettings *settings, GuideData *guide,
               std::wstring settingsPath);
    ~MainWindow();

    static const wchar_t *className();
    static UINT showWindowMessage();
    bool create(int showCommand);
    HWND hwnd() const { return m_hwnd; }
    bool preTranslate(MSG &message);

private:
    enum class TreeNodeKind {
        Overview,
        Prayer,
        PrayerStep,
        Wudu,
        WuduStep,
        Positions,
        About,
        Article,
        Formulas,
        Surahs,
    };

    struct TreeNodeData {
        TreeNodeKind kind = TreeNodeKind::Overview;
        int index = 0;
        int step = 0;
    };

    struct ImageSlot {
        std::string key;
        int width = 0;
        int height = 0;
        HBITMAP bitmap = nullptr;
    };

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam,
                                       LPARAM lParam);

    bool onCreate();
    void onDestroy();
    void onSize(int width, int height);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleNotify(LPARAM lParam);

    void createControls();
    HWND createStatic(int id, const wchar_t *text, DWORD style);
    HWND createButton(int id, const wchar_t *text);
    HWND createRichEdit(int id, bool scrollable = true);
    HWND createBitmapStatic(int id);
    HWND createProgress(int id);
    HWND createListView(int id, DWORD extraStyle, DWORD viewStyle);
    void applyFonts();
    void applyZOrder();

    void buildTree();
    HTREEITEM addTreeItem(HTREEITEM parent, const std::wstring &text,
                          TreeNodeData data);
    const TreeNodeData *nodeData(HTREEITEM item) const;
    void selectTreeItem(HTREEITEM item);
    void syncTreeToPage();
    void onTreeSelectionChanged();

    void layout();
    int layoutHeading(const RECT &inner, HWND title, HWND subtitle, HDC dc,
                      int fontH, int titleH);
    void layoutOverview(const RECT &inner, HDC dc, int fontH, int titleH);
    void layoutPlayer(const RECT &inner, PlayerUi &ui,
                      const std::vector<std::string> &images, bool vertical,
                      bool prayerPlayer, HDC dc, int fontH, int titleH);
    void layoutPositions(const RECT &inner, HDC dc, int fontH, int titleH);
    void layoutAboutIndex(const RECT &inner, HDC dc, int fontH, int titleH);
    void layoutSimplePage(const RECT &inner, HWND title, HWND subtitle,
                          HWND text, HDC dc, int fontH, int titleH);

    void populatePrayerList();
    void populatePositionsList();
    void populateAboutList();
    void updatePrayerDetail();
    void updatePositionsDetail();
    void updateArticleContent();
    void applyInitialDocuments();
    void updatePrayerStepView();
    void updateWuduView();
    void applyPlayerText(PlayerUi &ui, bool prayerPlayer);
    void fitActivePlayerText();
    void rebuildReferenceDocuments();
    void setImageBitmap(HWND control, const std::string &key);
    void clearImageBitmaps();

    void refreshActivePage();
    void focusPageDefault();
    void updatePageVisibility();
    void updateToolbar();
    void updateMenuChecks();
    void updateStatusBar();
    void refreshWindowTitle();

    void executeCommand(int id);
    void activateOverview();
    void activatePrayer(int prayerIndex, int step, bool finished);
    void activateWudu(int step, bool finished);
    void activatePositions(int index);
    void activateAboutIndex();
    void activateArticle(int index);
    void activateFormulas();
    void activateSurahs();

    void prayerStepNext();
    void prayerStepPrev();
    void prayerStepRestart();
    void wuduStepNext();
    void wuduStepPrev();
    void wuduStepRestart();
    void openSelectedAboutArticle();

    const std::vector<std::string> &prayerImages() const;
    bool prayerImagesVertical() const;
    const std::vector<std::string> &wuduImages() const;
    bool wuduImagesVertical() const;

    void saveSettings();
    void saveWindowState();
    int sx(int px) const;

    HINSTANCE m_instance = nullptr;
    AppSettings *m_settings = nullptr;
    GuideData *m_guide = nullptr;
    std::wstring m_settingsPath;

    HMENU m_menu = nullptr;
    HWND m_hwnd = nullptr;
    HWND m_barPrev = nullptr;
    HWND m_barNext = nullptr;
    HWND m_barRestart = nullptr;
    HWND m_barOverview = nullptr;
    HWND m_tree = nullptr;
    HWND m_pagePanel = nullptr;
    HWND m_status = nullptr;

    // Overview page (prayer list).
    HWND m_overviewTitle = nullptr;
    HWND m_overviewSubtitle = nullptr;
    HWND m_prayerList = nullptr;
    HWND m_prayerDetail = nullptr;
    HWND m_prayerStart = nullptr;

    // Step players.
    PlayerUi m_player;
    PlayerUi m_wudu;

    // Positions page.
    HWND m_posTitle = nullptr;
    HWND m_posSubtitle = nullptr;
    HWND m_posList = nullptr;
    HWND m_posImage = nullptr;
    HWND m_posName = nullptr;
    HWND m_posText = nullptr;
    HIMAGELIST m_positionImageList = nullptr;

    // About the prayer: index page and article page.
    HWND m_aboutTitleBar = nullptr;
    HWND m_aboutSubtitle = nullptr;
    HWND m_aboutList = nullptr;
    HWND m_aboutOpen = nullptr;
    HWND m_articleTitle = nullptr;
    HWND m_articleSubtitle = nullptr;
    HWND m_articleText = nullptr;

    // Formulas page.
    HWND m_formTitle = nullptr;
    HWND m_formSubtitle = nullptr;
    HWND m_formText = nullptr;

    // Short surahs page.
    HWND m_suraTitle = nullptr;
    HWND m_suraSubtitle = nullptr;
    HWND m_suraText = nullptr;

    // Navigation tree.
    HTREEITEM m_treeRootOverview = nullptr;
    HTREEITEM m_treeWudu = nullptr;
    HTREEITEM m_treePositions = nullptr;
    HTREEITEM m_treeAbout = nullptr;
    HTREEITEM m_treeFormulas = nullptr;
    HTREEITEM m_treeSurahs = nullptr;
    std::vector<HTREEITEM> m_prayerNodes;
    std::vector<std::vector<HTREEITEM>> m_prayerStepNodes;
    std::vector<HTREEITEM> m_wuduStepNodes;
    std::vector<HTREEITEM> m_articleNodes;
    std::vector<TreeNodeData> m_treeData;
    bool m_suppressTreeEvents = false;

    HFONT m_font = nullptr;
    HFONT m_boldFont = nullptr;
    HFONT m_titleFont = nullptr;
    std::wstring m_systemFace = L"Segoe UI";
    bool m_richEditReady = false;
    bool m_deferTextFit = false;
    bool m_playerOverflow = false;

    int m_dpi = 96;
    int m_minTrackWidth = 1000;
    int m_minTrackHeight = 700;

    // View state.
    PageKind m_page = PageKind::Overview;
    int m_prayerSelected = 0;
    int m_prayerStep = 0;
    bool m_prayerFinished = false;
    std::vector<int> m_prayerLastStep;

    int m_wuduStep = 0;
    bool m_wuduFinished = false;

    int m_positionSelected = 0;
    int m_articleSelected = 0;
    int m_aboutSelected = 0;

    bool m_suppressListEvents = false;

    std::map<HWND, ImageSlot> m_imageSlots;
    std::map<HWND, std::string> m_playerTextKeys;
};
