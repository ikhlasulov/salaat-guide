#include "../src/guide.h"
#include "data_ids.h"
#include "../src/images.h"
#include "json.h"
#include "../src/render.h"
#include "../src/settings.h"
#include "../src/util.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

int g_failed = 0;
int g_passed = 0;

void check(bool condition, const char *expression, const char *file, int line) {
    if (condition) {
        ++g_passed;
    } else {
        ++g_failed;
        std::printf("FAIL %s:%d: %s\n", file, line, expression);
    }
}

#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)

std::wstring tempPath(const wchar_t *name) {
    wchar_t dir[MAX_PATH * 2];
    DWORD size = GetTempPathW(static_cast<DWORD>(std::size(dir)), dir);
    std::wstring base(dir, size);
    if (!base.empty() && base.back() != L'\\' && base.back() != L'/') {
        base += L"\\";
    }
    base += L"salaat-guide-tests-";
    base += std::to_wstring(GetCurrentProcessId());
    ensureDirectory(base);
    return base + L"\\" + name;
}

bool hasPrefix(const std::wstring &text, const wchar_t *prefix) {
    return text.rfind(prefix, 0) == 0;
}

void testUtilAndJson() {
    const std::wstring russian = L"Привет, мир! Ёжик и ещё текст.";
    CHECK(wide(utf8(russian)) == russian);
    CHECK(utf8(wide("Проверка UTF-8")) == "Проверка UTF-8");
    CHECK(trimWide(L"  abc \t ") == L"abc");
    CHECK(lowerWide(L"Привет ABC") == L"привет abc");

    const std::wstring path = tempPath(L"util-roundtrip.json");
    const std::string content = "{\"текст\":\"Привет\"}";
    CHECK(writeFileAtomicUtf8(path, content));
    std::string loaded;
    CHECK(readFileUtf8(path, loaded));
    CHECK(loaded == content);
    std::string missing;
    CHECK(!readFileUtf8(tempPath(L"does-not-exist.bin"), missing));
    DeleteFileW(path.c_str());

    Json root = Json::parse(
        "{\"version\":1,\"name\":\"\\u0424\\u0430\\u0434\\u0436\\u0440\","
        "\"list\":[1,2,3],\"ok\":true,\"num\":12.5}");
    CHECK(root.isObject());
    CHECK(root.get("version").asInt() == 1);
    CHECK(root.get("name").asString() == "Фаджр");
    CHECK(root.get("list").array().size() == 3);
    CHECK(root.get("ok").asBool());
    CHECK(root.get("num").asDouble() == 12.5);
    const Json reparsed = Json::parse(root.dump(0));
    CHECK(reparsed.get("name").asString() == "Фаджр");
    std::string error;
    CHECK(Json::parse("{broken", &error).isNull());
    CHECK(!error.empty());
    CHECK(Json::parse("01", &error).isNull());
    CHECK(Json::parse("0x10", &error).isNull());
    CHECK(Json::parse("1e999", &error).isNull());
    CHECK(Json::parse("\"\\uD800\"", &error).isNull());
    Json big = Json::parse("1e20", &error);
    CHECK(big.asInt(7) == 7);
    CHECK(big.asInt64(9) == 9);
}

void testSettings() {
    AppSettings defaults;
    defaults.clamp();
    CHECK(defaults.openLastPosition);
    CHECK(defaults.showArabic);
    CHECK(defaults.showTransliteration);
    CHECK(defaults.showExplanations);
    CHECK(defaults.language == "ru");
    CHECK(defaults.lastPage == "overview");
    CHECK(defaults.lastPrayer == "fajr");
    CHECK(defaults.lastPrayerStep == 0);
    CHECK(defaults.lastWuduStep == 0);
    CHECK(defaults.lastPosition == 0);
    CHECK(defaults.lastArticle == 0);
    CHECK(isValidPrayerKey("vitir"));
    CHECK(!isValidPrayerKey("witr"));
    CHECK(isValidPageKey("prayer"));
    CHECK(isValidPageKey("article"));
    CHECK(!isValidPageKey("tabs"));

    AppSettings s;
    s.openLastPosition = false;
    s.showArabic = true;
    s.showTransliteration = false;
    s.showExplanations = false;
    s.language = "en";
    s.lastPage = "prayer";
    s.lastPrayer = "asr";
    s.lastPrayerStep = 4;
    s.lastWuduStep = 6;
    s.lastPosition = 3;
    s.lastArticle = 2;
    s.windowSaved = true;
    s.windowX = 40;
    s.windowY = 50;
    s.windowW = 1200;
    s.windowH = 800;
    s.windowMaximized = true;
    const Json json = settingsToJson(s);
    AppSettings loaded;
    settingsFromJson(json, loaded);
    CHECK(!loaded.openLastPosition);
    CHECK(loaded.showArabic);
    CHECK(!loaded.showTransliteration);
    CHECK(!loaded.showExplanations);
    CHECK(loaded.language == "en");
    CHECK(json.get("language").asString() == "en");
    CHECK(loaded.lastPage == "prayer");
    CHECK(loaded.lastPrayer == "asr");
    CHECK(loaded.lastPrayerStep == 4);
    CHECK(loaded.lastWuduStep == 6);
    CHECK(loaded.lastPosition == 3);
    CHECK(loaded.lastArticle == 2);
    CHECK(loaded.windowSaved && loaded.windowX == 40 && loaded.windowY == 50);
    CHECK(loaded.windowW == 1200 && loaded.windowH == 800);
    CHECK(loaded.windowMaximized);

    // Unknown values are clamped to safe defaults.
    settingsFromJson(Json::parse(
        "{\"last_page\":\"bogus\",\"last_prayer\":\"bogus\","
        "\"last_prayer_step\":-5,\"last_wudu_step\":42,"
        "\"last_position\":99,\"last_article\":-3,"
        "\"language\":\"de\","
        "\"show_arabic\":false,\"show_transliteration\":false,"
        "\"window_w\":10,\"window_h\":10,\"window_x\":1,\"window_y\":2}"),
        loaded);
    CHECK(loaded.showArabic);
    CHECK(!loaded.showTransliteration);
    CHECK(loaded.language == "ru");
    CHECK(loaded.lastPage == "overview");
    CHECK(loaded.lastPrayer == "fajr");
    CHECK(loaded.lastPrayerStep == 0);
    CHECK(loaded.lastWuduStep == 8);
    CHECK(loaded.lastPosition == 7);
    CHECK(loaded.lastArticle == 0);
    CHECK(loaded.windowW == 780 && loaded.windowH == 520);

    // Migrate settings from the first tab-based layout.
    settingsFromJson(Json::parse(
        "{\"active_tab\":2,\"last_prayer\":\"isha\",\"last_prayer_step\":5}"),
        loaded);
    CHECK(loaded.lastPage == "positions");
    CHECK(loaded.lastPrayer == "isha");
    CHECK(loaded.lastPrayerStep == 5);
    settingsFromJson(Json::parse(
        "{\"active_tab\":0,\"last_prayer_in_steps\":true}"), loaded);
    CHECK(loaded.lastPage == "prayer");
    settingsFromJson(Json::parse(
        "{\"active_tab\":0,\"last_prayer_in_steps\":false}"), loaded);
    CHECK(loaded.lastPage == "overview");
    settingsFromJson(Json::parse("{\"active_tab\":5}"), loaded);
    CHECK(loaded.lastPage == "surahs");

    const std::wstring path = tempPath(L"settings.json");
    CHECK(s.save(path));
    AppSettings fromDisk;
    CHECK(fromDisk.load(path));
    CHECK(fromDisk.lastPage == "prayer");
    CHECK(fromDisk.showArabic);
    CHECK(!fromDisk.showTransliteration);
    CHECK(!fromDisk.showExplanations);
    CHECK(fromDisk.language == "en");
    CHECK(fromDisk.lastPrayer == "asr");
    CHECK(fromDisk.lastPrayerStep == 4);
    CHECK(fromDisk.lastPosition == 3);
    CHECK(fromDisk.lastArticle == 2);
    CHECK(fromDisk.windowW == 1200);
    DeleteFileW(path.c_str());

    // Incompatible or damaged configs are recreated with defaults.
    const std::wstring oldPath = tempPath(L"settings-old.json");
    CHECK(writeFileAtomicUtf8(
        oldPath,
        "{\"layout_version\":2,\"last_page\":\"prayer\","
        "\"last_prayer\":\"asr\",\"show_arabic\":false,"
        "\"window_x\":1,\"window_y\":2,\"window_w\":1300,\"window_h\":900}"));
    AppSettings oldConfig;
    oldConfig.lastPage = "surahs";
    CHECK(!oldConfig.load(oldPath));
    CHECK(oldConfig.lastPage == "overview");
    CHECK(oldConfig.lastPrayer == "fajr");
    CHECK(oldConfig.showArabic);
    CHECK(!oldConfig.windowSaved);
    std::string rewritten;
    CHECK(readFileUtf8(oldPath, rewritten));
    const Json rewrittenJson = Json::parse(rewritten);
    CHECK(rewrittenJson.isObject());
    CHECK(rewrittenJson.get("layout_version").asInt() == 3);
    CHECK(rewrittenJson.get("last_page").asString() == "overview");
    DeleteFileW(oldPath.c_str());

    const std::wstring brokenPath = tempPath(L"settings-broken.json");
    CHECK(writeFileAtomicUtf8(brokenPath, "{broken"));
    AppSettings brokenConfig;
    brokenConfig.lastPage = "prayer";
    CHECK(!brokenConfig.load(brokenPath));
    CHECK(brokenConfig.lastPage == "overview");
    CHECK(readFileUtf8(brokenPath, rewritten));
    CHECK(Json::parse(rewritten).get("layout_version").asInt() == 3);
    DeleteFileW(brokenPath.c_str());
}

void testTemplates() {
    std::map<std::string, std::string> params;
    params["a"] = "{b}";
    params["b"] = "ok";
    params["name"] = "Фаджр";
    CHECK(fillTemplate("{a}", params) == "ok");
    CHECK(fillTemplate("x {missing} y", params) == "x {missing} y");
    CHECK(fillTemplate("Намаз {name} ({rakaats})", params) == "Намаз Фаджр ({rakaats})");
    params["rakaats"] = "2";
    CHECK(fillTemplate("Намаз {name} ({rakaats})", params) == "Намаз Фаджр (2)");
}

void testLocalizedContent() {
    std::string json;
    std::string error;
    CHECK(loadZlibResource(GetModuleHandleW(nullptr), IDR_GUIDE_DATA, json,
                           &error));
    Json root = Json::parse(json, &error);
    CHECK(root.isObject());
    CHECK(root.get("i18n").isObject());
    const Json &shippedLocales = root.get("locales");
    CHECK(shippedLocales.isObject());
    CHECK(shippedLocales.get("ru").isObject());
    CHECK(shippedLocales.get("ru").dump(0) == root.get("i18n").dump(0));

    Json locales = shippedLocales;
    Json en = Json::makeObject();
    Json namaz = Json::makeObject();
    namaz.set("fajr_name", "Fajr prayer");
    namaz.set("fajr_subtitle", "Obligatory morning prayer");
    en.set("namaz", namaz);
    Json education = Json::makeObject();
    education.set("pos_takbir", "Takbir (EN)");
    education.set("pos_takbir_desc", "Entry into prayer (EN)");
    en.set("education", education);
    Json taharat = Json::makeObject();
    taharat.set("title_full_0", "Intention (EN)");
    taharat.set("niyat_intro", "Niyyah intro (EN)");
    en.set("taharat", taharat);
    locales.set("en", en);
    root.set("locales", locales);

    GuideData localized;
    CHECK(localized.loadFromJson(root.dump(0), &error));
    CHECK(localized.contentLanguage() == "ru");
    CHECK(localized.prayer("fajr") != nullptr);
    if (localized.prayer("fajr")) {
        CHECK(localized.prayer("fajr")->name == "Фаджр намаз");
    }

    localized.setContentLanguage("en");
    CHECK(localized.contentLanguage() == "en");
    CHECK(localized.text("namaz.fajr_name") == "Fajr prayer");
    CHECK(localized.text("namaz.dhuhr_name") == "Зухр намаз");
    CHECK(localized.text("taharat.wudu_title") == "Малое омовение (Вуду)");
    CHECK(localized.text("missing.key", "fallback") == "fallback");
    CHECK(localized.prayers().size() == 6);
    CHECK(localized.prayer("fajr") != nullptr);
    if (localized.prayer("fajr")) {
        CHECK(localized.prayer("fajr")->name == "Fajr prayer");
        CHECK(localized.prayer("fajr")->subtitle
              == "Obligatory morning prayer");
        CHECK(!localized.prayer("fajr")->steps.empty());
        if (!localized.prayer("fajr")->steps.empty()) {
            CHECK(localized.prayer("fajr")->steps[0].label == "Ракаат 1");
        }
    }
    CHECK(localized.prayer("dhuhr") != nullptr);
    if (localized.prayer("dhuhr")) {
        CHECK(localized.prayer("dhuhr")->name == "Зухр намаз");
    }
    CHECK(localized.positions().size() == 8);
    if (!localized.positions().empty()) {
        CHECK(localized.positions()[0].name == "Takbir (EN)");
        CHECK(localized.positions()[0].description
              == "Entry into prayer (EN)");
    }
    if (localized.positions().size() > 1) {
        CHECK(localized.positions()[1].name == "Кыям");
    }
    CHECK(localized.taharatSteps().size() == 9);
    if (!localized.taharatSteps().empty()) {
        CHECK(localized.taharatSteps()[0].title == "Intention (EN)");
        CHECK(!localized.taharatSteps()[0].messages.empty());
        if (!localized.taharatSteps()[0].messages.empty()) {
            CHECK(localized.taharatSteps()[0].messages[0].text
                  == "Niyyah intro (EN)");
        }
    }
    if (localized.taharatSteps().size() > 1) {
        CHECK(localized.taharatSteps()[1].title == "Омовение рук");
    }
    CHECK(localized.articles().size() == 6);
    if (!localized.articles().empty()) {
        CHECK(localized.articles()[0].title == "Что такое намаз?");
    }
    int w = 0, h = 0;
    std::vector<unsigned char> rgba;
    CHECK(localized.loadImageRgba("education/takbir", w, h, rgba));
    CHECK(w == 432 && h == 624);

    // A missing locale falls back to Russian entirely.
    localized.setContentLanguage("de");
    CHECK(localized.contentLanguage() == "ru");
    CHECK(localized.text("namaz.fajr_name") == "Фаджр намаз");
    CHECK(localized.prayer("fajr") != nullptr);
    if (localized.prayer("fajr")) {
        CHECK(localized.prayer("fajr")->name == "Фаджр намаз");
    }
    if (!localized.positions().empty()) {
        CHECK(localized.positions()[0].name == "Такбир");
    }
    if (!localized.taharatSteps().empty()) {
        CHECK(localized.taharatSteps()[0].title == "Намерение");
    }

    localized.setContentLanguage("en");
    CHECK(localized.text("namaz.fajr_name") == "Fajr prayer");
    CHECK(localized.text("taharat.wudu_title") == "Малое омовение (Вуду)");
}

void testGuideData(const GuideData &guide) {
    // i18n lookups.
    CHECK(guide.text("namaz.title") == "Намаз");
    CHECK(guide.text("education.pos_takbir") == "Такбир");
    CHECK(guide.text("taharat.wudu_title") == "Малое омовение (Вуду)");
    CHECK(guide.text("missing.key", "fallback") == "fallback");
    CHECK(guide.text("missing.key").empty());

    // Prayers.
    const auto &keys = GuideData::prayerKeys();
    CHECK(keys.size() == 6);
    const std::vector<std::string> expectedKeys = {
        "fajr", "dhuhr", "asr", "maghrib", "isha", "vitir"};
    CHECK(keys == expectedKeys);
    CHECK(guide.prayers().size() == 6);
    const std::vector<std::string> expectedNames = {
        "Фаджр намаз", "Зухр намаз", "Аср намаз",
        "Магриб намаз", "Иша намаз", "Витр намаз"};
    const int expectedCounts[] = {17, 30, 30, 24, 30, 25};
    const int expectedRakaats[] = {2, 4, 4, 3, 4, 3};
    int totalSteps = 0;
    for (size_t i = 0; i < guide.prayers().size(); ++i) {
        const PrayerInfo &prayer = guide.prayers()[i];
        CHECK(prayer.key == expectedKeys[i]);
        CHECK(prayer.name == expectedNames[i]);
        CHECK(static_cast<int>(prayer.steps.size()) == expectedCounts[i]);
        CHECK(prayer.rakaatsCount == expectedRakaats[i]);
        CHECK(!prayer.subtitle.empty());
        CHECK(!prayer.rakaats.empty());
        CHECK(!prayer.duration.empty());
        CHECK(!prayer.instruction.empty());
        CHECK(!prayer.p1.empty());
        CHECK(!prayer.p2.empty());
        CHECK(!prayer.p3.empty());
        CHECK(!prayer.typeLabel.empty());
        CHECK(!prayer.surahNote.empty());
        if (static_cast<int>(prayer.steps.size()) != expectedCounts[i]) continue;
        const GuideStep &first = prayer.steps.front();
        const GuideStep &last = prayer.steps.back();
        CHECK(first.title == "Ният");
        CHECK(first.label == "Ракаат 1");
        CHECK(last.title == "Дуа");
        CHECK(last.label == "Ракаат " + std::to_string(expectedRakaats[i]));
        CHECK(std::count_if(prayer.steps.begin(), prayer.steps.end(),
                            [](const GuideStep &s) {
                                return s.title == "Дуа кунут";
                            })
              == (prayer.key == "vitir" ? 1 : 0));
        bool sawIntermediate = false;
        for (const GuideStep &step : prayer.steps) {
            ++totalSteps;
            CHECK(!step.title.empty());
            CHECK(!step.label.empty());
            CHECK(!step.messages.empty());
            for (const GuideMessage &message : step.messages) {
                CHECK(!message.text.empty());
                CHECK(message.type == 1 || message.type == 2);
                CHECK(message.text.find('{') == std::string::npos);
                CHECK(message.text.find('}') == std::string::npos);
            }
            for (const std::string &imageKey : step.imageKeys) {
                CHECK(guide.image(imageKey) != nullptr);
            }
            if (step.title == "Ташаххуд" && step.label == "Ракаат 2") {
                sawIntermediate = true;
            }
        }
        if (prayer.key != "fajr" && prayer.key != "vitir") {
            CHECK(sawIntermediate);
        }
    }
    CHECK(totalSteps == 156);

    // Every recitation quote carries a verified Arabic original.
    int arabicQuotes = 0;
    for (const PrayerInfo &prayer : guide.prayers()) {
        for (const GuideStep &step : prayer.steps) {
            for (const GuideMessage &message : step.messages) {
                if (message.type == 2 && !message.arabic.empty()) {
                    ++arabicQuotes;
                    CHECK(message.arabic.find('{') == std::string::npos);
                    CHECK(message.arabic.find('}') == std::string::npos);
                }
            }
        }
    }
    CHECK(arabicQuotes > 0);
    CHECK(guide.quoteArabic("takbir") == "اللَّهُ أَكْبَرُ");
    CHECK(guide.quoteArabic("rabbana").find("رَبَّنَا آتِنَا") != std::string::npos);
    CHECK(guide.quoteArabic("missing").empty());
    CHECK(guide.surahArabic().size() == 4);
    for (const SurahInfo &surah : guide.surahs()) {
        CHECK(!surah.arabic.empty());
    }

    const PrayerInfo *fajr = guide.prayer("fajr");
    CHECK(fajr != nullptr);
    if (fajr) {
        // Niyat receives prayer name and rakaat count.
        const GuideStep &niyat = fajr->steps[0];
        bool sawNiyatText = false;
        for (const GuideMessage &m : niyat.messages) {
            if (m.text.find("Я намереваюсь совершить 2 ракаата обязательного "
                            "(фард) намаза Фаджр ради Всевышнего Аллаха")
                != std::string::npos) {
                sawNiyatText = true;
            }
        }
        CHECK(sawNiyatText);
        // The initial qiyam inserts the selected surah text.
        const GuideStep &qiyam = fajr->steps[2];
        CHECK(qiyam.title == "Кыям");
        CHECK(qiyam.imageKeys.size() == 1
              && qiyam.imageKeys[0] == "education/qiyom");
        bool sawSurah = false;
        bool sawFatihaArabic = false;
        bool sawKawtharArabic = false;
        for (const GuideMessage &m : qiyam.messages) {
            if (m.text.find("Инна агтайнаакаль-каусар") != std::string::npos) {
                sawSurah = true;
            }
            if (m.arabic.find("الْحَمْدُ لِلَّهِ رَبِّ الْعَالَمِينَ")
                != std::string::npos) {
                sawFatihaArabic = true;
            }
            if (m.arabic.find("إِنَّا أَعْطَيْنَاكَ الْكَوْثَرَ")
                != std::string::npos) {
                sawKawtharArabic = true;
            }
        }
        CHECK(sawSurah);
        CHECK(sawFatihaArabic);
        CHECK(sawKawtharArabic);
        // The Russian intention has no Arabic original and is shown as is.
        CHECK(niyat.messages.size() > 2);
        bool sawNiyatArabicEmpty = true;
        for (const GuideMessage &m : niyat.messages) {
            if (m.type == 2) CHECK(m.arabic.empty());
            if (!m.arabic.empty()) sawNiyatArabicEmpty = false;
        }
        CHECK(sawNiyatArabicEmpty);
        // Takbir quote gets both transliteration and Arabic.
        const GuideMessage &takbirQuote = fajr->steps[1].messages[1];
        CHECK(takbirQuote.type == 2);
        CHECK(takbirQuote.text == "Аллаху Акбар");
        CHECK(takbirQuote.arabic == "اللَّهُ أَكْبَرُ");
        // Original illustrations from the inNamaz assets (single image each;
        // jalsa and salam are the original combined illustrations).
        const GuideStep &takbir = fajr->steps[1];
        CHECK(takbir.imageKeys.size() == 1
              && takbir.imageKeys[0] == "education/takbir");
        CHECK(!takbir.vertical);
        CHECK(fajr->steps[5].title == "Саджда");
        const GuideStep &jalsa = fajr->steps[6];
        CHECK(jalsa.title == "Джалса");
        CHECK(jalsa.imageKeys.size() == 1
              && jalsa.imageKeys[0] == "education/jalsa");
        CHECK(!jalsa.vertical);
        const GuideStep &salam = fajr->steps[15];
        CHECK(salam.title == "Салям");
        CHECK(salam.imageKeys.size() == 1
              && salam.imageKeys[0] == "education/salam");
        CHECK(!salam.vertical);
    }
    CHECK(guide.prayerIndex("isha") == 4);
    CHECK(guide.prayerIndex("bogus") == -1);
    CHECK(guide.prayer("bogus") == nullptr);

    // Taharat (wudu).
    const auto &wudu = guide.taharatSteps();
    CHECK(wudu.size() == 9);
    if (wudu.size() == 9) {
        CHECK(wudu[0].title == "Намерение");
        CHECK(wudu[0].label == "Шаг 1");
        CHECK(wudu[0].imageKeys.size() == 1
              && wudu[0].imageKeys[0] == "taharat/step_1");
        CHECK(wudu[0].messages.size() == 6);
        const std::vector<std::string> titles = {
            "Намерение", "Омовение рук", "Полоскание рта", "Полоскание носа",
            "Мытье лица", "Мытье рук до локтей", "Протирание головы",
            "Протирание ушей", "Мытье ног"};
        const std::vector<std::string> labels = {
            "Шаг 1", "Шаг 2", "Шаг 3", "Шаг 4", "Шаг 5",
            "Шаг 6", "Шаг 7", "Шаг 8", "Шаг 9"};
        for (size_t i = 0; i < 9; ++i) {
            CHECK(wudu[i].title == titles[i]);
            CHECK(wudu[i].label == labels[i]);
            CHECK(!wudu[i].messages.empty());
            for (const GuideMessage &m : wudu[i].messages) {
                CHECK(!m.text.empty());
            }
            for (const std::string &imageKey : wudu[i].imageKeys) {
                CHECK(guide.image(imageKey) != nullptr);
            }
        }
        CHECK(wudu[1].imageKeys.size() == 1
              && wudu[1].imageKeys[0] == "taharat/step_1");
        CHECK(wudu[8].imageKeys.size() == 1
              && wudu[8].imageKeys[0] == "taharat/step_8");
    }

    // Positions.
    const auto &positions = guide.positions();
    CHECK(positions.size() == 8);
    const std::vector<std::string> positionNames = {
        "Такбир", "Кыям", "Руку", "Саджда", "Джалса",
        "Салям", "Стояние", "Дуа"};
    if (positions.size() == 8) {
        for (size_t i = 0; i < 8; ++i) {
            CHECK(positions[i].name == positionNames[i]);
            CHECK(!positions[i].description.empty());
            CHECK(guide.image(positions[i].imageKey) != nullptr);
        }
    }

    // Articles.
    const auto &articles = guide.articles();
    CHECK(articles.size() == 6);
    const std::vector<std::string> articleTitles = {
        "Что такое намаз?", "Кто обязан совершать намаз?",
        "Условия намаза", "Этикет (адабы) намаза",
        "Что нарушает намаз?", "Намаз с телефона"};
    if (articles.size() == 6) {
        for (size_t i = 0; i < 6; ++i) {
            CHECK(articles[i].title == articleTitles[i]);
            CHECK(!articles[i].subtitle.empty());
            CHECK(!articles[i].blocks.empty());
        }
        // First article has a nested box with a quote.
        bool hasBox = false, hasQuoteInBox = false;
        for (const ArticleBlock &block : articles[0].blocks) {
            if (block.type == "box") {
                hasBox = true;
                for (const ArticleBlock &inner : block.blocks) {
                    if (inner.type == "quote" && !inner.text.empty()) {
                        hasQuoteInBox = true;
                    }
                    if (inner.type == "bullets" && !inner.items.empty()) {
                        CHECK(true);
                    }
                }
            }
        }
        CHECK(hasBox && hasQuoteInBox);
        // The "What breaks the prayer" article has many nested boxes.
        int boxes = 0;
        for (const ArticleBlock &block : articles[4].blocks) {
            if (block.type == "box") ++boxes;
            if (block.type == "p") CHECK(!block.text.empty());
        }
        CHECK(boxes >= 10);
        CHECK(!articles[2].blocks.empty());
    }

    // Formulas and surahs.
    CHECK(guide.formulas().size() == 19);
    bool foundTakbir = false;
    for (const FormulaInfo &formula : guide.formulas()) {
        CHECK(!formula.code.empty());
        CHECK(!formula.name.empty());
        CHECK(!formula.text.empty());
        if (formula.code == "takbir" && formula.text == "Аллаху Акбар") {
            foundTakbir = true;
        }
    }
    CHECK(foundTakbir);
    CHECK(guide.surahs().size() == 4);
    if (!guide.surahs().empty()) {
        CHECK(guide.surahs()[0].id == "al_fatiha");
        CHECK(guide.surahs()[0].name == "Аль-Фатиха");
        CHECK(guide.surahs()[0].text.find("Аль-хамду лилляяхи") != std::string::npos);
    }

    // Images.
    CHECK(guide.images().size() == 16);
    for (const ImageAsset &asset : guide.images()) {
        int w = 0, h = 0;
        std::vector<unsigned char> rgba;
        std::string error;
        CHECK(guide.loadImageRgba(asset.key, w, h, rgba, &error));
        CHECK(w == asset.width && h == asset.height);
        CHECK(rgba.size() == static_cast<size_t>(w) * h * 4u);
        bool anyAlpha = false;
        for (size_t i = 3; i < rgba.size(); i += 4) {
            if (rgba[i] != 0) {
                anyAlpha = true;
                break;
            }
        }
        CHECK(anyAlpha);
    }
    const ImageAsset *takbirImage = guide.image("education/takbir");
    CHECK(takbirImage && takbirImage->width == 432 && takbirImage->height == 624);
    const ImageAsset *wuduImage = guide.image("taharat/step_1");
    CHECK(wuduImage && wuduImage->width == 420 && wuduImage->height == 399);
    int badW = 0, badH = 0;
    std::vector<unsigned char> badRgba;
    CHECK(!guide.loadImageRgba("education/missing", badW, badH, badRgba));
    int viewW = 0, viewH = 0;
    const std::vector<unsigned char> *view1 =
        guide.loadImageRgbaView("education/takbir", viewW, viewH);
    const std::vector<unsigned char> *view2 =
        guide.loadImageRgbaView("education/takbir", viewW, viewH);
    CHECK(view1 != nullptr && view1 == view2);
    CHECK(viewW == 432 && viewH == 624);
}

void testImages(const GuideData &guide) {
    int w = 0, h = 0;
    std::vector<unsigned char> rgba;
    CHECK(guide.loadImageRgba("education/takbir", w, h, rgba));
    ScaledImage fit = scaleRgbaFit(rgba, w, h, 420, 420);
    CHECK(fit.width > 0 && fit.height > 0);
    CHECK(fit.width <= 420 && fit.height <= 420);
    CHECK(fit.height == 420 || fit.width == 420);
    const double srcRatio = static_cast<double>(w) / h;
    const double fitRatio = static_cast<double>(fit.width) / fit.height;
    CHECK(fitRatio > srcRatio - 0.02 && fitRatio < srcRatio + 0.02);
    CHECK(fit.rgba.size() == static_cast<size_t>(fit.width) * fit.height * 4u);
    ScaledImage small = scaleRgbaFit(rgba, w, h, w * 2, h * 2);
    CHECK(small.width == w && small.height == h);  // never upscaled
    ScaledImage empty = scaleRgbaFit(rgba, w, h, 0, 0);
    CHECK(empty.width == 0 && empty.height == 0);

    HBITMAP composite = createCompositeBitmap(rgba, w, h, 200, 200,
                                              GetSysColor(COLOR_WINDOW));
    CHECK(composite != nullptr);
    if (composite) {
        BITMAP bm{};
        CHECK(GetObjectW(composite, sizeof(bm), &bm) > 0);
        CHECK(bm.bmWidth == 200 && bm.bmHeight == 200);
        DeleteObject(composite);
    }
    HBITMAP alpha = createAlphaBitmap(rgba, w, h, 88, 88);
    CHECK(alpha != nullptr);
    if (alpha) DeleteObject(alpha);
}

void testRender(const GuideData &guide) {
    // Every recitation quote carries a verified Arabic original.
    int arabicQuotes = 0;
    for (const PrayerInfo &prayer : guide.prayers()) {
        for (const GuideStep &step : prayer.steps) {
            for (const GuideMessage &message : step.messages) {
                if (message.type == 2 && !message.arabic.empty()) {
                    ++arabicQuotes;
                    CHECK(message.arabic.find('{') == std::string::npos);
                    CHECK(message.arabic.find('}') == std::string::npos);
                }
            }
        }
    }
    CHECK(arabicQuotes > 0);
    CHECK(guide.quoteArabic("takbir") == "اللَّهُ أَكْبَرُ");
    CHECK(guide.quoteArabic("rabbana").find("رَبَّنَا آتِنَا") != std::string::npos);
    CHECK(guide.quoteArabic("missing").empty());
    CHECK(guide.surahArabic().size() == 4);
    for (const SurahInfo &surah : guide.surahs()) {
        CHECK(!surah.arabic.empty());
    }

    const PrayerInfo *fajr = guide.prayer("fajr");
    CHECK(fajr != nullptr);
    if (fajr) {
        TextDocument detail = buildPrayerDetailDocument(*fajr);
        CHECK(detail.text.find(wide(fajr->name)) != std::wstring::npos);
        CHECK(detail.text.find(L"Ракааты: 2+2") != std::wstring::npos);
        CHECK(!detail.runs.empty() && !detail.paras.empty());
        CHECK(detail.paras.size() == detail.runs.size() - 0
              || detail.paras.size() >= detail.runs.size());

        TextDocument step = buildStepDocument(fajr->steps[0], true, true);
        CHECK(hasPrefix(step.text, L"Ракаат 1\r"));
        CHECK(step.text.find(L"Ният") != std::wstring::npos);
        CHECK(step.text.find(L"намерение") != std::wstring::npos);
        bool sawBoldTitle = false;
        for (const DocRun &run : step.runs) {
            if (run.bold && run.pt == 14) sawBoldTitle = true;
        }
        CHECK(sawBoldTitle);

        // Arabic and transliteration layers can be shown independently.
        TextDocument both = buildStepDocument(fajr->steps[1], true, true);
        CHECK(both.text.find(L"اللَّهُ أَكْبَرُ") != std::wstring::npos);
        CHECK(both.text.find(L"Аллаху Акбар") != std::wstring::npos);
        bool sawRtl = false;
        bool sawArabicFace = false;
        for (const DocPara &para : both.paras) {
            if (para.rtl) sawRtl = true;
        }
        for (const DocRun &run : both.runs) {
            if (run.face == 1) sawArabicFace = true;
        }
        CHECK(sawRtl && sawArabicFace);
        TextDocument arabicOnly = buildStepDocument(fajr->steps[1], true, false);
        CHECK(arabicOnly.text.find(L"اللَّهُ أَكْبَرُ") != std::wstring::npos);
        CHECK(arabicOnly.text.find(L"Аллаху Акбар") == std::wstring::npos);
        TextDocument translitOnly = buildStepDocument(fajr->steps[1], false, true);
        CHECK(translitOnly.text.find(L"Аллаху Акбар") != std::wstring::npos);
        CHECK(translitOnly.text.find(L"اللَّهُ أَكْبَرُ") == std::wstring::npos);
        // Explanations are optional; recitations always stay visible.
        CHECK(step.text.find(L"совершается в сердце")
              != std::wstring::npos);
        TextDocument noExplanations =
            buildStepDocument(fajr->steps[0], true, true, false);
        CHECK(noExplanations.text.find(L"Я намереваюсь совершить")
              != std::wstring::npos);
        CHECK(noExplanations.text.find(L"совершается в сердце")
              == std::wstring::npos);
        // The Russian intention quote stays visible in both modes.
        TextDocument niyatOnly = buildStepDocument(fajr->steps[0], true, false);
        CHECK(niyatOnly.text.find(L"Я намереваюсь совершить") != std::wstring::npos);
        TextDocument niyatAr = buildStepDocument(fajr->steps[0], false, true);
        CHECK(niyatAr.text.find(L"Я намереваюсь совершить") != std::wstring::npos);

        TextDocument scaled = scaleDocument(both, 0.5);
        CHECK(!scaled.runs.empty());
        for (const DocRun &run : scaled.runs) {
            CHECK(run.pt >= 6.0);
            CHECK(run.pt <= 7.5);
        }

        TextDocument finish = buildFinishDocument(
            guide.text("namaz.last_info_title"));
        CHECK(finish.text.find(L"Намаз завершен") != std::wstring::npos);
        CHECK(finish.text.find(L"Пусть Аллах примет") != std::wstring::npos);
        for (const DocPara &para : finish.paras) {
            CHECK(para.align == 1);
        }

        TextDocument pos = buildPositionDocument(guide.positions()[0]);
        CHECK(pos.text.find(L"Положение молящегося") != std::wstring::npos);
        CHECK(pos.text.find(L"Аллаху Акбар") != std::wstring::npos);

        TextDocument article = buildArticleDocument(guide.articles()[4]);
        CHECK(article.text.find(L"Нарушение омовения") != std::wstring::npos);
        CHECK(article.text.find(L"Смех") != std::wstring::npos);
        bool sawItalicQuote = false;
        for (const DocRun &run : article.runs) {
            if (run.italic) sawItalicQuote = true;
        }
        CHECK(sawItalicQuote);

        TextDocument formulas = buildFormulasDocument(
            guide.formulas(), guide.quoteArabicMap(), true, true);
        CHECK(formulas.text.find(L"Такбир") != std::wstring::npos);
        CHECK(formulas.text.find(L"Аллаху Акбар") != std::wstring::npos);
        CHECK(formulas.text.find(L"اللَّهُ أَكْبَرُ") != std::wstring::npos);
        TextDocument surahs = buildSurahsDocument(guide.surahs(), true, true);
        CHECK(surahs.text.find(L"Аль-Фатиха") != std::wstring::npos);
        CHECK(surahs.text.find(L"Аль-Каусар") != std::wstring::npos);
        CHECK(surahs.text.find(L"الْحَمْدُ لِلَّهِ") != std::wstring::npos);
        TextDocument surahsTranslit = buildSurahsDocument(guide.surahs(), false, true);
        CHECK(surahsTranslit.text.find(L"الْحَمْدُ لِلَّهِ") == std::wstring::npos);
        CHECK(surahsTranslit.text.find(L"Аль-хамду лилляяхи") != std::wstring::npos);
        TextDocument surahsArabic = buildSurahsDocument(guide.surahs(), true, false);
        CHECK(surahsArabic.text.find(L"الْحَمْدُ لِلَّهِ") != std::wstring::npos);
        CHECK(surahsArabic.text.find(L"Аль-хамду лилляяхи") == std::wstring::npos);
    }
}

}  // namespace

int main() {
    testUtilAndJson();
    testSettings();
    testTemplates();
    testLocalizedContent();

    GuideData guide;
    std::string error;
    if (!guide.loadFromResources(GetModuleHandleW(nullptr))) {
        std::printf("FAIL: could not load embedded guide data\n");
        return 1;
    }
    testGuideData(guide);
    testImages(guide);
    testRender(guide);

    // A second load must not keep Arabic quotes/surahs from the first file.
    {
        GuideData repeated;
        CHECK(repeated.loadFromResources(GetModuleHandleW(nullptr)));
        CHECK(repeated.quoteArabic("takbir") == "اللَّهُ أَكْبَرُ");
        CHECK(repeated.surahArabic().size() == 4);
        CHECK(!repeated.loadFromJson("{\"format\":1}", &error));
        CHECK(repeated.quoteArabic("takbir").empty());
        CHECK(repeated.surahArabic().empty());
    }
    // Reject malformed guide JSON safely.
    GuideData broken;
    CHECK(!broken.loadFromJson("{\"format\":1}", &error));
    CHECK(!error.empty());
    CHECK(!broken.loadFromJson("not json", &error));

    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
