#pragma once

#include <string>

#include "json.h"

struct AppSettings {
    bool openLastPosition = true;
    bool showArabic = true;
    bool showTransliteration = true;
    bool showExplanations = true;
    std::string language = "ru";

    // Last page: overview, prayer, wudu, positions, about, article,
    // formulas or surahs.
    std::string lastPage = "overview";
    std::string lastPrayer = "fajr";
    int lastPrayerStep = 0;
    int lastWuduStep = 0;
    int lastPosition = 0;
    int lastArticle = 0;

    // Window placement and UI state persisted between runs.
    bool windowSaved = false;
    int windowX = 0;
    int windowY = 0;
    int windowW = 1100;
    int windowH = 720;
    bool windowMaximized = false;

    bool load(const std::wstring &path);
    bool save(const std::wstring &path, std::wstring *error = nullptr) const;
    void clamp();
};

Json settingsToJson(const AppSettings &settings);
void settingsFromJson(const Json &root, AppSettings &settings);

bool isValidPrayerKey(const std::string &key);
bool isValidPageKey(const std::string &key);
