#pragma once

#include <string>

#include "json.h"

struct AppSettings {
    bool openLastPosition = true;

    int activeTab = 0;
    std::string lastPrayer = "fajr";
    int lastPrayerStep = 0;
    bool lastPrayerInSteps = false;
    int lastWuduStep = 0;

    // Window placement and UI state persisted between runs.
    bool windowSaved = false;
    int windowX = 0;
    int windowY = 0;
    int windowW = 1060;
    int windowH = 730;
    bool windowMaximized = false;

    bool load(const std::wstring &path);
    bool save(const std::wstring &path) const;
    void clamp();
};

Json settingsToJson(const AppSettings &settings);
void settingsFromJson(const Json &root, AppSettings &settings);

bool isValidPrayerKey(const std::string &key);
