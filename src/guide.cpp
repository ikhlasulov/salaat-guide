#include "guide.h"

#include "data_ids.h"
#include "localize.h"
#include "util.h"

#include "miniz.h"

#include <cstdio>
#include <cstring>

namespace {

const char *const kPrayerKeys[] = {"fajr", "dhuhr", "asr",
                                   "maghrib", "isha", "vitir"};

bool parseArticleBlocks(const Json &items, std::vector<ArticleBlock> &out) {
    if (!items.isArray()) return false;
    for (const Json &item : items.array()) {
        if (!item.isObject()) continue;
        ArticleBlock block;
        block.type = item.get("type").asString();
        block.text = item.get("text").asString();
        block.title = item.get("title").asString();
        block.subtitle = item.get("subtitle").asString();
        for (const Json &entry : item.get("items").array()) {
            if (entry.isString()) block.items.push_back(entry.asString());
        }
        if (item.get("blocks").isArray()) {
            parseArticleBlocks(item.get("blocks"), block.blocks);
        }
        out.push_back(std::move(block));
    }
    return true;
}

std::string stringOr(const Json &object, const char *key,
                     const std::string &fallback = {}) {
    const Json &value = object.get(key);
    return value.isString() ? value.asString() : fallback;
}

bool lookupLocaleText(const Json *root, const std::string &key,
                      std::string &out) {
    if (!root) return false;
    const Json *node = root;
    size_t pos = 0;
    while (pos <= key.size()) {
        size_t dot = key.find('.', pos);
        const std::string part = key.substr(
            pos, dot == std::string::npos ? std::string::npos : dot - pos);
        if (!node->isObject()) return false;
        const Json &child = node->get(part);
        if (child.isNull()) return false;
        node = &child;
        if (dot == std::string::npos) break;
        pos = dot + 1;
    }
    if (!node->isString()) return false;
    const std::string value = node->asString();
    if (value.empty()) return false;
    out = value;
    return true;
}

}  // namespace

bool loadResourceBytes(HMODULE module, int resourceId,
                       std::vector<unsigned char> &out) {
    if (!module) module = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(module, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (!res) return false;
    DWORD size = SizeofResource(module, res);
    if (size == 0) return false;
    HGLOBAL handle = LoadResource(module, res);
    if (!handle) return false;
    const void *data = LockResource(handle);
    if (!data) return false;
    out.assign(static_cast<const unsigned char *>(data),
               static_cast<const unsigned char *>(data) + size);
    return true;
}

bool inflateZlib(const unsigned char *data, size_t size, std::string &out,
                 std::string *error) {
    out.clear();
    if (!data || size == 0) {
        if (error) *error = "empty zlib stream";
        return false;
    }
    mz_stream stream{};
    if (mz_inflateInit(&stream) != MZ_OK) {
        if (error) *error = "mz_inflateInit failed";
        return false;
    }
    stream.next_in = const_cast<unsigned char *>(data);
    stream.avail_in = static_cast<mz_uint>(size);
    unsigned char buffer[32768];
    int status = MZ_OK;
    size_t total = 0;
    do {
        stream.next_out = buffer;
        stream.avail_out = static_cast<mz_uint>(sizeof(buffer));
        status = mz_inflate(&stream, MZ_NO_FLUSH);
        if (status != MZ_OK && status != MZ_STREAM_END) {
            mz_inflateEnd(&stream);
            if (error) *error = "zlib inflate failed";
            return false;
        }
        size_t produced = sizeof(buffer) - stream.avail_out;
        if (total + produced > 32u * 1024u * 1024u) {
            mz_inflateEnd(&stream);
            if (error) *error = "zlib output too large";
            return false;
        }
        out.append(reinterpret_cast<const char *>(buffer), produced);
        total += produced;
    } while (status != MZ_STREAM_END);
    mz_inflateEnd(&stream);
    return true;
}

bool loadZlibResource(HMODULE module, int resourceId, std::string &out,
                      std::string *error) {
    std::vector<unsigned char> packed;
    if (!loadResourceBytes(module, resourceId, packed)) {
        if (error) {
            char buffer[96];
            std::snprintf(buffer, sizeof(buffer), "resource %d not found",
                          resourceId);
            *error = buffer;
        }
        return false;
    }
    return inflateZlib(packed.data(), packed.size(), out, error);
}

std::string fillTemplate(const std::string &text,
                         const std::map<std::string, std::string> &params) {
    std::string current = text;
    for (int pass = 0; pass < 8; ++pass) {
        std::string next;
        next.reserve(current.size() + 32);
        bool changed = false;
        size_t pos = 0;
        while (pos < current.size()) {
            size_t open = current.find('{', pos);
            if (open == std::string::npos) {
                next.append(current, pos, std::string::npos);
                break;
            }
            next.append(current, pos, open - pos);
            size_t close = current.find('}', open + 1);
            if (close != std::string::npos) {
                const std::string key =
                    current.substr(open + 1, close - open - 1);
                auto it = params.find(key);
                if (it != params.end()) {
                    next += it->second;
                    changed = true;
                    pos = close + 1;
                    continue;
                }
            }
            next.push_back('{');
            pos = open + 1;
        }
        if (!changed || next == current) {
            current = next;
            break;
        }
        current = next;
    }
    return current;
}

std::string imageKeyFor(const std::string &key) {
    static const std::map<std::string, std::string> mapping = {
        {"straight", "straight"},
        {"takbir", "takbir"},
        {"qiyom", "qiyom"},
        {"ruku", "ruku"},
        {"sajda", "sajda"},
        {"jalsa", "jalsa"},
        {"salam", "salam"},
        {"dua", "dua"},
    };
    auto it = mapping.find(key);
    if (it == mapping.end()) return {};
    return "education/" + it->second;
}

std::vector<GuideStep> resolvePrayerSteps(const Json &prayer,
                                          const Json &steps,
                                          const Json &surahs,
                                          const Json &quotes,
                                          const Json &arabic) {
    std::map<std::string, const Json *> templates;
    for (const Json &item : steps.array()) {
        if (!item.isObject()) continue;
        const std::string id = item.get("id").asString();
        if (!id.empty()) templates[id] = &item;
    }

    std::map<std::string, std::string> params;
    if (quotes.isObject()) {
        for (const auto &entry : quotes.object()) {
            if (entry.second.isString()) {
                params[entry.first] = entry.second.asString();
            }
        }
    }
    std::map<std::string, std::string> arabicParams;
    const Json &quoteArabicJson = arabic.get("quotes");
    if (quoteArabicJson.isObject()) {
        for (const auto &entry : quoteArabicJson.object()) {
            if (entry.second.isString()) {
                arabicParams[entry.first] = entry.second.asString();
            }
        }
    }
    const Json &surahArabicJson = arabic.get("surahs");
    if (surahArabicJson.isObject()) {
        for (const auto &entry : surahArabicJson.object()) {
            if (entry.second.isString()) {
                arabicParams["surah_" + entry.first] = entry.second.asString();
            }
        }
    }
    params["prayer_name"] = stringOr(prayer, "name");
    params["rakaats"] = std::to_string(prayer.get("rakaats").asInt());
    params["type_label"] = stringOr(prayer, "type_label");
    params["surah_note"] = stringOr(prayer, "surah_note");
    params["recite_early"] = stringOr(prayer, "recite_early");
    params["recite_late"] = stringOr(prayer, "recite_late");
    std::string fatiha;
    for (const Json &surah : surahs.array()) {
        if (surah.get("id").asString() == "al_fatiha") {
            fatiha = stringOr(surah, "text");
            break;
        }
    }
    params["surah_al_fatiha"] = fatiha;
    if (surahArabicJson.isObject()) {
        arabicParams["surah_al_fatiha"] =
            stringOr(surahArabicJson, "al_fatiha");
    }

    std::vector<GuideStep> result;
    if (!prayer.get("steps").isArray()) return result;
    int rakat = 1;
    for (const Json &ref : prayer.get("steps").array()) {
        std::string id;
        std::string surahKey;
        if (ref.isString()) {
            id = ref.asString();
        } else if (ref.isObject()) {
            id = stringOr(ref, "id");
            surahKey = stringOr(ref, "surah");
        }
        auto it = templates.find(id);
        if (it == templates.end()) continue;
        const Json &tmpl = *it->second;
        if (id == "qiyam_continuation" || id == "qiyam_fard_continuation") {
            ++rakat;
        }
        std::map<std::string, std::string> stepParams = params;
        std::map<std::string, std::string> stepArabic = arabicParams;
        if (!surahKey.empty()) {
            for (const Json &surah : surahs.array()) {
                if (surah.get("id").asString() == surahKey) {
                    stepParams["surah_name"] = stringOr(surah, "name");
                    stepParams["surah_extra"] = stringOr(surah, "text");
                    if (surahArabicJson.isObject()
                        && surahArabicJson.get(surahKey).isString()) {
                        stepArabic["surah_extra"] =
                            surahArabicJson.get(surahKey).asString();
                    }
                    break;
                }
            }
        }

        GuideStep step;
        step.title = stringOr(tmpl, "title");
        step.titleInfo = stringOr(tmpl, "title_info");
        step.label =
            utf8(tr(L"Ракаат ", L"Rakah ")) + std::to_string(rakat);
        const Json &image = tmpl.get("image");
        auto addImageKey = [&step](const std::string &name) {
            const std::string key = imageKeyFor(name);
            if (!key.empty()) step.imageKeys.push_back(key);
        };
        if (image.isString()) {
            addImageKey(image.asString());
        } else if (image.isArray()) {
            for (const Json &entry : image.array()) {
                if (entry.isString()) addImageKey(entry.asString());
            }
        }
        step.vertical = stringOr(tmpl, "image_layout") == "vertical";
        for (const Json &message : tmpl.get("messages").array()) {
            GuideMessage out;
            out.type = message.get("type").asInt(1) == 2 ? 2 : 1;
            const std::string raw = stringOr(message, "text");
            out.text = fillTemplate(raw, stepParams);
            if (out.type == 2) {
                // Build the Arabic original only when the template actually
                // references a recitation placeholder. Literal explanatory
                // texts (such as the Russian intention) stay as they are.
                bool hasPlaceholder = false;
                size_t pos = 0;
                while ((pos = raw.find('{', pos)) != std::string::npos) {
                    const size_t close = raw.find('}', pos + 1);
                    if (close == std::string::npos) break;
                    const std::string k = raw.substr(pos + 1, close - pos - 1);
                    if (stepArabic.find(k) != stepArabic.end()) {
                        hasPlaceholder = true;
                        break;
                    }
                    pos = close + 1;
                }
                if (hasPlaceholder) {
                    out.arabic = fillTemplate(raw, stepArabic);
                }
            }
            step.messages.push_back(std::move(out));
        }
        result.push_back(std::move(step));
    }
    return result;
}

const std::vector<std::string> &GuideData::prayerKeys() {
    static const std::vector<std::string> keys = {
        kPrayerKeys[0], kPrayerKeys[1], kPrayerKeys[2],
        kPrayerKeys[3], kPrayerKeys[4], kPrayerKeys[5],
    };
    return keys;
}

bool GuideData::loadFromResources(HMODULE module) {
    std::string json;
    std::string error;
    if (!loadZlibResource(module, IDR_GUIDE_DATA, json, &error)) {
        return false;
    }
    return loadFromJson(json, &error);
}

bool GuideData::loadFromJson(const std::string &json, std::string *error) {
    std::string parseError;
    Json root = Json::parse(json, &parseError);
    if (!root.isObject()) {
        if (error) {
            *error = parseError.empty() ? "guide JSON is not an object"
                                        : parseError;
        }
        return false;
    }

    m_imageCache.clear();
    m_quoteArabic.clear();
    m_surahArabic.clear();
    m_images.clear();
    m_prayers.clear();
    m_positions.clear();
    m_articles.clear();
    m_formulas.clear();
    m_surahs.clear();
    m_taharat.clear();
    m_root = std::move(root);
    m_contentLanguage = "ru";

    const Json &arabicJson = m_root.get("arabic");
    if (arabicJson.get("quotes").isObject()) {
        for (const auto &entry : arabicJson.get("quotes").object()) {
            if (entry.second.isString()) {
                m_quoteArabic[entry.first] = entry.second.asString();
            }
        }
    }
    if (arabicJson.get("surahs").isObject()) {
        for (const auto &entry : arabicJson.get("surahs").object()) {
            if (entry.second.isString()) {
                m_surahArabic[entry.first] = entry.second.asString();
            }
        }
    }

    for (const Json &item : m_root.get("images").array()) {
        ImageAsset asset;
        asset.key = stringOr(item, "key");
        asset.resource = item.get("resource").asInt();
        asset.width = item.get("width").asInt();
        asset.height = item.get("height").asInt();
        if (!asset.key.empty() && asset.resource != 0 && asset.width > 0
            && asset.height > 0) {
            m_images.push_back(std::move(asset));
        }
    }

    for (const Json &item : m_root.get("surahs").array()) {
        SurahInfo surah;
        surah.id = stringOr(item, "id");
        surah.name = stringOr(item, "name");
        surah.text = stringOr(item, "text");
        const auto arIt = m_surahArabic.find(surah.id);
        if (arIt != m_surahArabic.end()) surah.arabic = arIt->second;
        if (!surah.id.empty()) m_surahs.push_back(std::move(surah));
    }
    for (const Json &item : m_root.get("formulas").array()) {
        FormulaInfo formula;
        formula.code = stringOr(item, "code");
        formula.name = stringOr(item, "name");
        formula.text = stringOr(item, "text");
        if (!formula.code.empty()) m_formulas.push_back(std::move(formula));
    }

    rebuildLocalizedContent();

    if (m_prayers.size() != 6 || m_positions.size() != 8
        || m_articles.size() != 6 || m_formulas.size() != 19
        || m_surahs.size() != 4 || m_taharat.size() != 9) {
        if (error) *error = "unexpected guide data counts";
        return false;
    }
    return true;
}

const Json *GuideData::localeData(const std::string &code) const {
    const Json &locales = m_root.get("locales");
    if (locales.isObject()) {
        const Json &entry = locales.get(code);
        if (entry.isObject()) return &entry;
    }
    if (code == "ru") {
        const Json &legacy = m_root.get("i18n");
        if (legacy.isObject()) return &legacy;
    }
    return nullptr;
}

const Json *GuideData::activeLocale() const {
    const Json *preferred = localeData(m_contentLanguage);
    if (preferred) return preferred;
    return localeData("ru");
}

void GuideData::setContentLanguage(const std::string &code) {
    const std::string next = code.empty() ? "ru" : code;
    if (next == m_contentLanguage) return;
    m_contentLanguage = next;
    if (m_root.isObject()) rebuildLocalizedContent();
}

std::string GuideData::contentLanguage() const {
    const Json &locales = m_root.get("locales");
    if (locales.isObject() && locales.get(m_contentLanguage).isObject()) {
        return m_contentLanguage;
    }
    return "ru";
}

void GuideData::rebuildLocalizedContent() {
    if (!m_root.isObject() || !m_root.get("prayers").isObject()) return;
    m_prayers.clear();
    m_positions.clear();
    m_articles.clear();
    m_taharat.clear();
    parsePrayers();
    parsePositions();
    parseArticles();
    parseTaharat();
}

void GuideData::parsePrayers() {
    const Json &arabicJson = m_root.get("arabic");
    const Json &prayersJson = m_root.get("prayers");
    const Json &stepsJson = m_root.get("steps");
    const Json &surahsJson = m_root.get("surahs");
    const Json &quotesJson = m_root.get("quotes");
    for (const std::string &key : prayerKeys()) {
        const Json &pj = prayersJson.get(key);
        if (!pj.isObject()) continue;
        PrayerInfo info;
        info.key = key;
        info.name = text("namaz." + key + "_name", stringOr(pj, "name", key));
        info.subtitle = text("namaz." + key + "_subtitle");
        info.rakaats = text("namaz." + key + "_rakaats",
                            std::to_string(pj.get("rakaats").asInt()));
        info.duration = text("namaz." + key + "_duration");
        info.instruction = text("namaz." + key + "_instruction");
        info.p1 = text("namaz." + key + "_p1");
        info.p2 = text("namaz." + key + "_p2");
        info.p3 = text("namaz." + key + "_p3");
        info.rakaatsCount = pj.get("rakaats").asInt();
        info.typeLabel = stringOr(pj, "type_label");
        info.surahNote = stringOr(pj, "surah_note");
        info.reciteEarly = stringOr(pj, "recite_early");
        info.reciteLate = stringOr(pj, "recite_late");
        info.steps = resolvePrayerSteps(pj, stepsJson, surahsJson, quotesJson,
                                        arabicJson);
        m_prayers.push_back(std::move(info));
    }
}

void GuideData::parsePositions() {
    struct Entry {
        const char *file;
        const char *descKey;
    };
    static const Entry entries[] = {
        {"takbir", "takbir"},     {"qiyom", "qiyom"},
        {"ruku", "ruku"},         {"sajda", "sajda"},
        {"jalsa", "jalsa"},       {"salam", "salam"},
        {"straight", "straight"}, {"dua", "dua"},
    };
    for (const Entry &entry : entries) {
        PositionInfo info;
        info.imageKey = std::string("education/") + entry.file;
        const std::string key = std::string("education.pos_") + entry.descKey;
        info.name = text(key, entry.file);
        info.description = text(key + "_desc");
        m_positions.push_back(std::move(info));
    }
}

void GuideData::parseArticles() {
    const Json *aboutRoot = activeLocale();
    if (!aboutRoot || !aboutRoot->get("about_namaz").isObject()) {
        const Json *ru = localeData("ru");
        if (ru && ru->get("about_namaz").isObject()) aboutRoot = ru;
    }
    if (!aboutRoot || !aboutRoot->get("about_namaz").isObject()) return;
    const Json &about = aboutRoot->get("about_namaz");
    const Json &list = about.get("list");
    const Json &sections = about.get("sections");
    int index = 0;
    for (const Json &section : sections.array()) {
        if (!section.isObject()) continue;
        ArticleInfo article;
        article.title = stringOr(section, "title");
        if (index < static_cast<int>(list.array().size())) {
            article.subtitle = stringOr(list.array()[static_cast<size_t>(index)],
                                        "subtitle");
        }
        if (article.subtitle.empty()) {
            article.subtitle = stringOr(section, "subtitle");
        }
        parseArticleBlocks(section.get("blocks"), article.blocks);
        m_articles.push_back(std::move(article));
        ++index;
    }
}

void GuideData::parseTaharat() {
    const std::string stepWord = utf8(tr(L"Шаг ", L"Step "));
    GuideStep intention;
    intention.title = text(
        "taharat.title_full_0", utf8(tr(L"Намерение", L"Intention")));
    intention.label = text("taharat.step", stepWord + "1");
    // The i18n string is "Шаг #const из 9"; replace the placeholder.
    if (intention.label.find("#const") != std::string::npos) {
        intention.label = stepWord + "1";
    }
    intention.imageKeys = {"taharat/step_1"};
    for (const char *key : {"niyat_intro", "niyat_p1", "niyat_p2", "niyat_p3",
                            "auzu", "niyat_p4"}) {
        const std::string value = text(std::string("taharat.") + key);
        if (!value.empty()) intention.messages.push_back(GuideMessage{1, value, {}});
    }
    m_taharat.push_back(std::move(intention));

    for (int number = 1; number <= 8; ++number) {
        GuideStep step;
        step.title = text(
            "taharat.title_full_" + std::to_string(number),
            stepWord + std::to_string(number));
        step.label = stepWord + std::to_string(number + 1);
        step.imageKeys = {"taharat/step_" + std::to_string(number)};
        const std::string value =
            text("taharat.step_" + std::to_string(number));
        if (!value.empty()) step.messages.push_back(GuideMessage{1, value, {}});
        m_taharat.push_back(std::move(step));
    }
}

const PrayerInfo *GuideData::prayer(const std::string &key) const {
    const int index = prayerIndex(key);
    if (index < 0) return nullptr;
    return &m_prayers[static_cast<size_t>(index)];
}

int GuideData::prayerIndex(const std::string &key) const {
    for (size_t i = 0; i < m_prayers.size(); ++i) {
        if (m_prayers[i].key == key) return static_cast<int>(i);
    }
    return -1;
}

const ImageAsset *GuideData::image(const std::string &key) const {
    for (const ImageAsset &asset : m_images) {
        if (asset.key == key) return &asset;
    }
    return nullptr;
}

std::string GuideData::quoteArabic(const std::string &key) const {
    const auto it = m_quoteArabic.find(key);
    return it == m_quoteArabic.end() ? std::string() : it->second;
}

const std::vector<unsigned char> *GuideData::loadImageRgbaView(
    const std::string &key, int &width, int &height,
    std::string *error) const {
    auto cached = m_imageCache.find(key);
    if (cached != m_imageCache.end()) {
        width = cached->second.width;
        height = cached->second.height;
        return &cached->second.rgba;
    }
    const ImageAsset *asset = image(key);
    if (!asset) {
        if (error) *error = "image not found: " + key;
        return nullptr;
    }
    std::string raw;
    if (!loadZlibResource(nullptr, asset->resource, raw, error)) {
        return nullptr;
    }
    if (raw.size() < 12 || std::memcmp(raw.data(), "SGIM", 4) != 0) {
        if (error) *error = "bad image header: " + key;
        return nullptr;
    }
    const unsigned char *bytes =
        reinterpret_cast<const unsigned char *>(raw.data());
    const int w = static_cast<int>(readLe32(bytes + 4));
    const int h = static_cast<int>(readLe32(bytes + 8));
    const size_t expected =
        12u + static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
    if (w <= 0 || h <= 0 || raw.size() != expected) {
        if (error) *error = "bad image size: " + key;
        return nullptr;
    }
    CachedImage entry;
    entry.width = w;
    entry.height = h;
    entry.rgba.assign(bytes + 12, bytes + raw.size());
    width = w;
    height = h;
    auto inserted = m_imageCache.emplace(key, std::move(entry));
    return &inserted.first->second.rgba;
}

bool GuideData::loadImageRgba(const std::string &key, int &width, int &height,
                              std::vector<unsigned char> &rgba,
                              std::string *error) const {
    int w = 0, h = 0;
    const std::vector<unsigned char> *view =
        loadImageRgbaView(key, w, h, error);
    if (!view) return false;
    width = w;
    height = h;
    rgba = *view;
    return true;
}

std::string GuideData::text(const std::string &key,
                            const std::string &fallback) const {
    std::string value;
    const Json *active = activeLocale();
    if (lookupLocaleText(active, key, value)) return value;
    if (m_contentLanguage != "ru") {
        const Json *ru = localeData("ru");
        if (ru && ru != active && lookupLocaleText(ru, key, value)) {
            return value;
        }
    }
    return fallback;
}
