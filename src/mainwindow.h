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
    HWND back = nullptr;
    HWND title = nullptr;
    HWND counter = nullptr;
    HWND progress = nullptr;
    HWND image1 = nullptr;
    HWND image2 = nullptr;
    HWND text = nullptr;
    HWND prev = nullptr;
    HWND next = nullptr;
};

// Main window built exclusively from standard Windows controls. See
// IMPORTANT.md: no owner-drawn controls, custom colours or custom icons.
// Illustrations are content images displayed by standard STATIC bitmap
// controls; the bitmaps are prepared at runtime for the control's size.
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
    HWND createRichEdit(int id);
    HWND createBitmapStatic(int id);
    HWND createProgress(int id);
    HWND createListView(int id, DWORD extraStyle, DWORD viewStyle);
    void applyFonts();
    void applyTabOrder();
    void updateTabVisibility();
    void layout();
    void layoutPrayersList(const RECT &inner, HDC dc, int fontH, int titleH);
    void layoutPlayer(const RECT &inner, PlayerUi &ui,
                      const std::vector<std::string> &images, bool vertical,
                      HDC dc, int fontH, int titleH);
    void layoutPositions(const RECT &inner, HDC dc, int fontH, int titleH);
    void layoutAbout(const RECT &inner, HDC dc, int fontH, int titleH);
    void layoutSimplePage(const RECT &inner, HWND title, HWND subtitle,
                          HWND text, HDC dc, int fontH, int titleH);
    int layoutHeading(const RECT &inner, HWND title, HWND subtitle, HDC dc,
                      int fontH, int titleH);

    void populatePrayerList();
    void populatePositionsList();
    void populateAboutList();
    void updatePrayerDetail();
    void updatePositionsDetail();
    void updateArticleContent();
    void applyInitialDocuments();
    void updatePrayerStepView();
    void updateWuduView();
    void setImageBitmap(HWND control, const std::string &key);
    void clearImageBitmaps();

    void refreshActiveTab();
    void showTab(int index, bool focusTab);
    void updateMenuChecks();
    void updateStatusBar();
    void refreshWindowTitle();

    void executeCommand(int id);
    void openPrayer(int index);
    void openPrayerByKey(const std::string &key);
    void backToPrayerList();
    void prayerStepNext();
    void prayerStepPrev();
    void wuduStepNext();
    void wuduStepPrev();
    void finishWudu();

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
    HWND m_tab = nullptr;
    HWND m_pagePanel = nullptr;
    HWND m_status = nullptr;

    // Prayers tab: list and detail.
    HWND m_prayerTitle = nullptr;
    HWND m_prayerSubtitle = nullptr;
    HWND m_prayerList = nullptr;
    HWND m_prayerDetail = nullptr;
    HWND m_prayerStart = nullptr;

    // Step player for the selected prayer.
    PlayerUi m_player;

    // Wudu (taharat) tab.
    PlayerUi m_wudu;

    // Positions tab.
    HWND m_posTitle = nullptr;
    HWND m_posSubtitle = nullptr;
    HWND m_posList = nullptr;
    HWND m_posImage = nullptr;
    HWND m_posName = nullptr;
    HWND m_posText = nullptr;
    HIMAGELIST m_positionImageList = nullptr;

    // About the prayer tab.
    HWND m_aboutTitleBar = nullptr;
    HWND m_aboutSubtitle = nullptr;
    HWND m_aboutList = nullptr;
    HWND m_aboutText = nullptr;

    // Formulas tab.
    HWND m_formTitle = nullptr;
    HWND m_formSubtitle = nullptr;
    HWND m_formText = nullptr;

    // Short surahs tab.
    HWND m_suraTitle = nullptr;
    HWND m_suraSubtitle = nullptr;
    HWND m_suraText = nullptr;

    HFONT m_font = nullptr;
    HFONT m_boldFont = nullptr;
    HFONT m_titleFont = nullptr;
    std::wstring m_systemFace = L"Segoe UI";
    bool m_richEditReady = false;

    int m_dpi = 96;
    int m_tabIndex = 0;
    int m_minTrackWidth = 920;
    int m_minTrackHeight = 650;

    // View state.
    bool m_prayerStepView = false;
    int m_prayerSelected = 0;
    int m_prayerStep = 0;
    bool m_prayerFinished = false;

    int m_wuduStep = 0;
    bool m_wuduFinished = false;

    int m_positionSelected = 0;
    int m_articleSelected = 0;

    bool m_suppressListEvents = false;

    std::map<HWND, ImageSlot> m_imageSlots;
};
