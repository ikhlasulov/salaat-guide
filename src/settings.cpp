#include "settings.h"

#include "util.h"

#include <algorithm>
#include <initializer_list>

namespace {

constexpr int kLayoutVersion = 3;

bool isOneOf(const std::string &value,
             std::initializer_list<const char *> choices) {
    for (const char *choice : choices) {
        if (value == choice) return true;
    }
    return false;
}

std::string legacyPageFromTab(const Json &root) {
    const int tab = root.get("active_tab").isNumber()
        ? root.get("active_tab").asInt()
        : 0;
    switch (std::clamp(tab, 0, 5)) {
    case 1: return "wudu";
    case 2: return "positions";
    case 3: return "about";
    case 4: return "formulas";
    case 5: return "surahs";
    default:
        return root.get("last_prayer_in_steps").asBool() ? "prayer" : "overview";
    }
}

}  // namespace

bool isValidPrayerKey(const std::string &key) {
    return isOneOf(key, {"fajr", "dhuhr", "asr", "maghrib", "isha", "vitir"});
}

bool isValidPageKey(const std::string &key) {
    return isOneOf(key, {"overview", "prayer", "wudu", "positions", "about",
                         "article", "formulas", "surahs"});
}

void AppSettings::clamp() {
    if (!showArabic && !showTransliteration) showArabic = true;
    if (language != "ru" && language != "en") language = "ru";
    if (!isValidPageKey(lastPage)) lastPage = "overview";
    if (!isValidPrayerKey(lastPrayer)) lastPrayer = "fajr";
    lastPrayerStep = std::clamp(lastPrayerStep, 0, 60);
    lastWuduStep = std::clamp(lastWuduStep, 0, 8);
    lastPosition = std::clamp(lastPosition, 0, 7);
    lastArticle = std::clamp(lastArticle, 0, 5);
    windowW = std::max(780, windowW);
    windowH = std::max(520, windowH);
}

Json settingsToJson(const AppSettings &s) {
    Json root = Json::makeObject();
    root.set("open_last_position", s.openLastPosition);
    root.set("show_arabic", s.showArabic);
    root.set("show_transliteration", s.showTransliteration);
    root.set("show_explanations", s.showExplanations);
    root.set("language", s.language);
    root.set("last_page", s.lastPage);
    root.set("last_prayer", s.lastPrayer);
    root.set("last_prayer_step", s.lastPrayerStep);
    root.set("last_wudu_step", s.lastWuduStep);
    root.set("last_position", s.lastPosition);
    root.set("last_article", s.lastArticle);
    if (s.windowSaved) {
        root.set("window_x", s.windowX);
        root.set("window_y", s.windowY);
        root.set("window_w", s.windowW);
        root.set("window_h", s.windowH);
        root.set("window_maximized", s.windowMaximized);
    }
    root.set("layout_version", kLayoutVersion);
    return root;
}

void settingsFromJson(const Json &root, AppSettings &s) {
    if (!root.isObject()) return;
    if (root.get("open_last_position").isBool())
        s.openLastPosition = root.get("open_last_position").asBool();
    if (root.get("show_arabic").isBool())
        s.showArabic = root.get("show_arabic").asBool();
    if (root.get("show_transliteration").isBool())
        s.showTransliteration = root.get("show_transliteration").asBool();
    if (root.get("show_explanations").isBool())
        s.showExplanations = root.get("show_explanations").asBool();
    if (root.get("language").isString()) {
        s.language = root.get("language").asString() == "en" ? "en" : "ru";
    }
    if (root.get("last_page").isString()) {
        s.lastPage = root.get("last_page").asString();
    } else if (root.get("active_tab").isNumber()
               || root.get("last_prayer_in_steps").isBool()) {
        // Migrate settings written by the first tab-based layout.
        s.lastPage = legacyPageFromTab(root);
    }
    if (root.get("last_prayer").isString())
        s.lastPrayer = root.get("last_prayer").asString();
    if (root.get("last_prayer_step").isNumber())
        s.lastPrayerStep = root.get("last_prayer_step").asInt();
    if (root.get("last_wudu_step").isNumber())
        s.lastWuduStep = root.get("last_wudu_step").asInt();
    if (root.get("last_position").isNumber())
        s.lastPosition = root.get("last_position").asInt();
    if (root.get("last_article").isNumber())
        s.lastArticle = root.get("last_article").asInt();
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
    bool compatible = root.isObject();
    if (compatible) {
        const Json &layout = root.get("layout_version");
        compatible = layout.isNumber() && layout.asInt() == kLayoutVersion;
    }
    if (!compatible) {
        // Recreate an incompatible or damaged config with safe defaults.
        *this = AppSettings{};
        clamp();
        save(path);
        return false;
    }
    settingsFromJson(root, *this);
    clamp();
    return true;
}

bool AppSettings::save(const std::wstring &path, std::wstring *error) const {
    return writeFileAtomicUtf8(path, settingsToJson(*this).dump(2), error);
}
