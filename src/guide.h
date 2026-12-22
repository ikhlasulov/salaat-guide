#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "json.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

struct GuideMessage {
    int type = 1;  // 1 = description, 2 = recitation / quote
    std::string text;
    std::string arabic;  // verified Arabic original for recitations
};

struct GuideStep {
    std::string title;
    std::string titleInfo;
    std::string label;  // "Ракаат 1" or "Шаг 1"
    std::vector<std::string> imageKeys;  // e.g. "education/takbir"
    bool vertical = false;
    std::vector<GuideMessage> messages;
};

struct ImageAsset {
    std::string key;  // e.g. "education/takbir"
    int resource = 0;
    int width = 0;
    int height = 0;
};

struct PrayerInfo {
    std::string key;
    std::string name;
    std::string subtitle;
    std::string instruction;
    std::string rakaats;
    std::string duration;
    std::string p1;
    std::string p2;
    std::string p3;
    std::string typeLabel;
    std::string surahNote;
    std::string reciteEarly;
    std::string reciteLate;
    int rakaatsCount = 0;
    std::vector<GuideStep> steps;
};

struct PositionInfo {
    std::string imageKey;
    std::string name;
    std::string description;
};

struct FormulaInfo {
    std::string code;
    std::string name;
    std::string text;
};

struct SurahInfo {
    std::string id;
    std::string name;
    std::string text;
    std::string arabic;
};

struct ArticleBlock {
    std::string type;  // "p", "bullets", "quote", "box"
    std::string text;
    std::string title;
    std::string subtitle;
    std::vector<std::string> items;
    std::vector<ArticleBlock> blocks;
};

struct ArticleInfo {
    std::string title;
    std::string subtitle;
    std::vector<ArticleBlock> blocks;
};

// Resource helpers (also used by the tests).
bool loadResourceBytes(HMODULE module, int resourceId,
                       std::vector<unsigned char> &out);
bool inflateZlib(const unsigned char *data, size_t size, std::string &out,
                 std::string *error = nullptr);
bool loadZlibResource(HMODULE module, int resourceId, std::string &out,
                      std::string *error = nullptr);

// Replaces {placeholders} in step templates (up to eight passes).
std::string fillTemplate(const std::string &text,
                         const std::map<std::string, std::string> &params);

// Resolves one prayer definition into displayable steps (port of the web
// resolvePrayer()).
std::vector<GuideStep> resolvePrayerSteps(const Json &prayer,
                                          const Json &steps,
                                          const Json &surahs,
                                          const Json &quotes,
                                          const Json &arabic);

std::string imageKeyFor(const std::string &key);

class GuideData {
public:
    static const std::vector<std::string> &prayerKeys();

    bool loadFromResources(HMODULE module = nullptr);
    bool loadFromJson(const std::string &json, std::string *error = nullptr);

    // Selects the content locale ("locales"[code]); unknown languages fall
    // back to Russian / legacy "i18n". Rebuilds localized models in place.
    void setContentLanguage(const std::string &code);
    // Effective content language (the requested code when present, else "ru").
    std::string contentLanguage() const;

    const std::vector<PrayerInfo> &prayers() const { return m_prayers; }
    const PrayerInfo *prayer(const std::string &key) const;
    int prayerIndex(const std::string &key) const;
    const std::vector<GuideStep> &taharatSteps() const { return m_taharat; }
    const std::vector<PositionInfo> &positions() const { return m_positions; }
    const std::vector<ArticleInfo> &articles() const { return m_articles; }
    const std::vector<FormulaInfo> &formulas() const { return m_formulas; }
    const std::vector<SurahInfo> &surahs() const { return m_surahs; }
    const std::vector<ImageAsset> &images() const { return m_images; }
    const ImageAsset *image(const std::string &key) const;
    std::string quoteArabic(const std::string &key) const;
    const std::map<std::string, std::string> &quoteArabicMap() const {
        return m_quoteArabic;
    }
    const std::map<std::string, std::string> &surahArabic() const {
        return m_surahArabic;
    }

    // Decodes an embedded illustration (RGBA, 4 bytes per pixel).
    bool loadImageRgba(const std::string &key, int &width, int &height,
                       std::vector<unsigned char> &rgba,
                       std::string *error = nullptr) const;
    // Same lookup without copying the decoded RGBA buffer.
    const std::vector<unsigned char> *loadImageRgbaView(
        const std::string &key, int &width, int &height,
        std::string *error = nullptr) const;

    // Looks up a dotted i18n key such as "namaz.fajr_name".
    std::string text(const std::string &key,
                     const std::string &fallback = {}) const;

private:
    struct CachedImage {
        int width = 0;
        int height = 0;
        std::vector<unsigned char> rgba;
    };

    const Json *localeData(const std::string &code) const;
    const Json *activeLocale() const;
    void rebuildLocalizedContent();
    void parsePrayers();
    void parsePositions();
    void parseArticles();
    void parseTaharat();

    Json m_root;
    std::string m_contentLanguage = "ru";
    std::vector<ImageAsset> m_images;
    std::vector<PrayerInfo> m_prayers;
    std::vector<PositionInfo> m_positions;
    std::vector<ArticleInfo> m_articles;
    std::vector<FormulaInfo> m_formulas;
    std::vector<SurahInfo> m_surahs;
    std::vector<GuideStep> m_taharat;
    std::map<std::string, std::string> m_quoteArabic;
    std::map<std::string, std::string> m_surahArabic;
    mutable std::map<std::string, CachedImage> m_imageCache;
};
