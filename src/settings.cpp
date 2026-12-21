#include "settings.h"

#include "util.h"

#include <algorithm>
#include <initializer_list>

namespace {

bool isOneOf(const std::string &value,
             std::initializer_list<const char *> choices) {
    for (const char *choice : choices) {
        if (value == choice) return true;
    }
    return false;
}

}  // namespace

bool isValidPrayerKey(const std::string &key) {
    return isOneOf(key, {"fajr", "dhuhr", "asr", "maghrib", "isha", "vitir"});
}

void AppSettings::clamp() {
    activeTab = std::clamp(activeTab, 0, 5);
    if (!isValidPrayerKey(lastPrayer)) lastPrayer = "fajr";
    lastPrayerStep = std::clamp(lastPrayerStep, 0, 60);
    lastWuduStep = std::clamp(lastWuduStep, 0, 8);
    windowW = std::max(900, windowW);
    windowH = std::max(620, windowH);
}

Json settingsToJson(const AppSettings &s) {
    Json root = Json::makeObject();
    root.set("open_last_position", s.openLastPosition);
    root.set("active_tab", s.activeTab);
    root.set("last_prayer", s.lastPrayer);
    root.set("last_prayer_step", s.lastPrayerStep);
    root.set("last_prayer_in_steps", s.lastPrayerInSteps);
    root.set("last_wudu_step", s.lastWuduStep);
    if (s.windowSaved) {
        root.set("window_x", s.windowX);
        root.set("window_y", s.windowY);
        root.set("window_w", s.windowW);
        root.set("window_h", s.windowH);
        root.set("window_maximized", s.windowMaximized);
    }
    root.set("layout_version", 1);
    return root;
}

void settingsFromJson(const Json &root, AppSettings &s) {
    if (!root.isObject()) return;
    if (root.get("open_last_position").isBool())
        s.openLastPosition = root.get("open_last_position").asBool();
    if (root.get("active_tab").isNumber())
        s.activeTab = root.get("active_tab").asInt();
    if (root.get("last_prayer").isString())
        s.lastPrayer = root.get("last_prayer").asString();
    if (root.get("last_prayer_step").isNumber())
        s.lastPrayerStep = root.get("last_prayer_step").asInt();
    if (root.get("last_prayer_in_steps").isBool())
        s.lastPrayerInSteps = root.get("last_prayer_in_steps").asBool();
    if (root.get("last_wudu_step").isNumber())
        s.lastWuduStep = root.get("last_wudu_step").asInt();
    if (root.get("window_x").isNumber() && root.get("window_y").isNumber()
        && root.get("window_w").isNumber()
        && root.get("window_h").isNumber()) {
        s.windowSaved = true;
        s.windowX = root.get("window_x").asInt();
        s.windowY = root.get("window_y").asInt();
        s.windowW = root.get("window_w").asInt();
        s.windowH = root.get("window_h").asInt();
        if (root.get("window_maximized").isBool())
            s.windowMaximized = root.get("window_maximized").asBool();
    }
    s.clamp();
}

bool AppSettings::load(const std::wstring &path) {
    std::string text;
    if (!readFileUtf8(path, text)) return false;
    std::string error;
    Json root = Json::parse(text, &error);
    if (!root.isObject()) return false;
    settingsFromJson(root, *this);
    clamp();
    return true;
}

bool AppSettings::save(const std::wstring &path) const {
    return writeFileAtomicUtf8(path, settingsToJson(*this).dump(2));
}
