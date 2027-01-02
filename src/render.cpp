#include "render.h"

#include "localize.h"
#include "util.h"

#include <richedit.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace {

HMODULE g_richEditModule = nullptr;
const wchar_t *g_richEditClass = nullptr;

std::wstring stripGuillemets(std::wstring text) {
    if (text.size() >= 2 && text.front() == L'\u00AB' && text.back() == L'\u00BB') {
        text = text.substr(1, text.size() - 2);
    }
    return text;
}

void addAboutBlocks(DocumentBuilder &builder, const std::vector<ArticleBlock> &blocks,
                    int depth) {
    const int baseIndent = depth * 16;
    for (const ArticleBlock &block : blocks) {
        if (block.type == "p") {
            if (block.text.empty()) continue;
            ParagraphStyle style;
            style.pt = 10;
            style.leftIndent = baseIndent;
            style.spaceAfter = 6;
            builder.addParagraph(block.text, style);
        } else if (block.type == "bullets") {
            for (const std::string &item : block.items) {
                ParagraphStyle style;
                style.pt = 10;
                style.leftIndent = baseIndent + 14;
                style.spaceAfter = 3;
                builder.addParagraph(wide("\xE2\x80\xA2 " + item), style);
            }
        } else if (block.type == "quote") {
            if (block.text.empty()) continue;
            ParagraphStyle style;
            style.pt = 10;
            style.italic = true;
            style.leftIndent = baseIndent + 16;
            style.rightIndent = 16;
            style.spaceBefore = 4;
            style.spaceAfter = 8;
            builder.addParagraph(block.text, style);
        } else if (block.type == "box") {
            if (!block.title.empty()) {
                ParagraphStyle style;
                style.pt = 11;
                style.bold = true;
                style.leftIndent = baseIndent;
                style.spaceBefore = 10;
                style.spaceAfter = 2;
                builder.addParagraph(block.title, style);
            }
            if (!block.subtitle.empty()) {
                ParagraphStyle style;
                style.pt = 9;
                style.italic = true;
                style.color = 1;
                style.leftIndent = baseIndent;
                style.spaceAfter = 3;
                builder.addParagraph(block.subtitle, style);
            }
            addAboutBlocks(builder, block.blocks, depth + 1);
        }
    }
}

}  // namespace

bool loadRichEditLibrary() {
    if (g_richEditModule && g_richEditClass) return true;
    g_richEditModule = LoadLibraryW(L"Msftedit.dll");
    if (g_richEditModule) {
        g_richEditClass = L"RICHEDIT50W";
        return true;
    }
    g_richEditModule = LoadLibraryW(L"Riched20.dll");
    if (g_richEditModule) {
        g_richEditClass = L"RichEdit20W";
        return true;
    }
    return false;
}

const wchar_t *richEditClassName() {
    return g_richEditClass && g_richEditClass[0] ? g_richEditClass : L"RichEdit20W";
}

void DocumentBuilder::addParagraph(const std::string &utf8,
                                   const ParagraphStyle &style) {
    addParagraph(wide(utf8), style);
}

void DocumentBuilder::addParagraph(const std::wstring &text,
                                   const ParagraphStyle &style) {
    // Split embedded newlines into separate paragraphs with the same style.
    size_t start = 0;
    do {
        size_t end = text.find('\n', start);
        std::wstring line = text.substr(
            start, end == std::wstring::npos ? std::wstring::npos : end - start);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        const int paraStart = static_cast<int>(m_doc.text.size());
        if (!line.empty()) {
            const int runStart = static_cast<int>(m_doc.text.size());
            m_doc.text += line;
            DocRun run;
            run.start = runStart;
            run.end = static_cast<int>(m_doc.text.size());
            run.pt = style.pt;
            run.bold = style.bold;
            run.italic = style.italic;
            run.color = style.color;
            run.face = style.arabic ? 1 : 0;
            m_doc.runs.push_back(run);
        }
        m_doc.text.push_back(L'\r');
        DocPara para;
        para.start = paraStart;
        para.end = static_cast<int>(m_doc.text.size());
        para.align = style.align;
        para.leftIndent = style.leftIndent;
        para.rightIndent = style.rightIndent;
        para.spaceBefore = style.spaceBefore;
        para.spaceAfter = style.spaceAfter;
        para.rtl = style.rtl;
        m_doc.paras.push_back(para);
        if (end == std::wstring::npos) break;
        start = end + 1;
    } while (start <= text.size());
}

void applyTextDocument(HWND richEdit, const TextDocument &doc,
                       const std::wstring &systemFace, bool redraw) {
    if (!richEdit) return;
    SendMessageW(richEdit, WM_SETREDRAW, FALSE, 0);
    const LRESULT oldMask = SendMessageW(richEdit, EM_SETEVENTMASK, 0, 0);
    SendMessageW(richEdit, EM_SETREADONLY, FALSE, 0);
    SendMessageW(richEdit, EM_SETUNDOLIMIT, 0, 0);
    SendMessageW(richEdit, EM_SETBKGNDCOLOR, 0, GetSysColor(COLOR_WINDOW));

    const std::wstring face = systemFace.empty() ? std::wstring(L"Segoe UI")
                                                 : systemFace;
    CHARFORMAT2W base{};
    base.cbSize = sizeof(base);
    base.dwMask = CFM_FACE | CFM_SIZE | CFM_BOLD | CFM_ITALIC | CFM_COLOR
        | CFM_BACKCOLOR;
    base.dwEffects = 0;
    base.yHeight = 10 * 20;
    base.crTextColor = GetSysColor(COLOR_WINDOWTEXT);
    base.crBackColor = GetSysColor(COLOR_WINDOW);
    wcsncpy(base.szFaceName, face.c_str(), LF_FACESIZE - 1);
    base.szFaceName[LF_FACESIZE - 1] = L'\0';
    SendMessageW(richEdit, EM_SETCHARFORMAT, SCF_DEFAULT,
                 reinterpret_cast<LPARAM>(&base));
    SendMessageW(richEdit, WM_SETTEXT, 0,
                 reinterpret_cast<LPARAM>(doc.text.c_str()));

    for (const DocRun &run : doc.runs) {
        if (run.end <= run.start) continue;
        CHARFORMAT2W cf = base;
        cf.dwMask = CFM_FACE | CFM_SIZE | CFM_BOLD | CFM_ITALIC | CFM_COLOR
            | CFM_BACKCOLOR;
        cf.dwEffects = 0;
        if (run.bold) cf.dwEffects |= CFE_BOLD;
        if (run.italic) cf.dwEffects |= CFE_ITALIC;
        cf.yHeight = static_cast<LONG>(
            std::lround(std::clamp(run.pt, 5.0, 48.0) * 20.0));
        cf.crTextColor = GetSysColor(run.color == 1 ? COLOR_GRAYTEXT
                                                    : COLOR_WINDOWTEXT);
        cf.crBackColor = GetSysColor(COLOR_WINDOW);
        const std::wstring runFace = run.face == 1 ? std::wstring(L"Tahoma") : face;
        wcsncpy(cf.szFaceName, runFace.c_str(), LF_FACESIZE - 1);
        cf.szFaceName[LF_FACESIZE - 1] = L'\0';
        CHARRANGE range{run.start, run.end};
        SendMessageW(richEdit, EM_EXSETSEL, 0,
                     reinterpret_cast<LPARAM>(&range));
        SendMessageW(richEdit, EM_SETCHARFORMAT, SCF_SELECTION,
                     reinterpret_cast<LPARAM>(&cf));
    }

    for (const DocPara &para : doc.paras) {
        PARAFORMAT2 pf{};
        pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_ALIGNMENT | PFM_STARTINDENT | PFM_RIGHTINDENT
            | PFM_SPACEBEFORE | PFM_SPACEAFTER;
        pf.wAlignment = para.rtl ? PFA_RIGHT
            : (para.align == 1 ? PFA_CENTER : PFA_LEFT);
        if (para.rtl) {
            pf.dwMask |= PFM_RTLPARA;
            pf.wEffects |= PFE_RTLPARA;
        }
        constexpr int kSidePadding = 10;
        pf.dxStartIndent = (para.leftIndent + kSidePadding) * 15;
        pf.dxRightIndent = (para.rightIndent + kSidePadding) * 15;
        pf.dySpaceBefore = para.spaceBefore * 15;
        pf.dySpaceAfter = para.spaceAfter * 15;
        CHARRANGE range{para.start, para.end};
        SendMessageW(richEdit, EM_EXSETSEL, 0,
                     reinterpret_cast<LPARAM>(&range));
        SendMessageW(richEdit, EM_SETPARAFORMAT, 0,
                     reinterpret_cast<LPARAM>(&pf));
    }

    SendMessageW(richEdit, EM_SETREADONLY, TRUE, 0);
    SendMessageW(richEdit, EM_EMPTYUNDOBUFFER, 0, 0);
    SendMessageW(richEdit, EM_SETMODIFY, FALSE, 0);
    CHARRANGE zero{0, 0};
    SendMessageW(richEdit, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&zero));
    SendMessageW(richEdit, EM_SETEVENTMASK, 0, oldMask);
    if (redraw) {
        SendMessageW(richEdit, WM_SETREDRAW, TRUE, 0);
        SendMessageW(richEdit, EM_SCROLLCARET, 0, 0);
        InvalidateRect(richEdit, nullptr, TRUE);
    }
}

TextDocument scaleDocument(const TextDocument &doc, double factor) {
    TextDocument out = doc;
    for (DocRun &run : out.runs) {
        run.pt = std::max(6.0, run.pt * factor);
    }
    for (DocPara &para : out.paras) {
        para.leftIndent = static_cast<int>(std::lround(para.leftIndent * factor));
        para.rightIndent = static_cast<int>(std::lround(para.rightIndent * factor));
        para.spaceBefore = static_cast<int>(std::lround(para.spaceBefore * factor));
        para.spaceAfter = static_cast<int>(std::lround(para.spaceAfter * factor));
    }
    return out;
}

bool fitDocumentToWindow(HWND richEdit, const TextDocument &doc,
                         const std::wstring &systemFace,
                         TextDocument &fitted, double minScale) {
    fitted = doc;
    if (!richEdit) return false;
    auto fits = [richEdit]() {
        const int length =
            static_cast<int>(SendMessageW(richEdit, WM_GETTEXTLENGTH, 0, 0));
        if (length <= 0) return true;
        CHARRANGE end{length, length};
        SendMessageW(richEdit, EM_EXSETSEL, 0,
                     reinterpret_cast<LPARAM>(&end));
        SendMessageW(richEdit, EM_SCROLLCARET, 0, 0);
        const int firstLine = static_cast<int>(
            SendMessageW(richEdit, EM_GETFIRSTVISIBLELINE, 0, 0));
        CHARRANGE top{0, 0};
        SendMessageW(richEdit, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&top));
        SendMessageW(richEdit, EM_SCROLLCARET, 0, 0);
        return firstLine == 0;
    };
    if (minScale > 1.0) minScale = 1.0;
    if (minScale < 0.25) minScale = 0.25;
    double lastApplied = -1.0;
    TextDocument lastDoc = doc;
    SendMessageW(richEdit, WM_SETREDRAW, FALSE, 0);
    auto tryFactor = [&](double factor) {
        lastDoc = scaleDocument(doc, factor);
        applyTextDocument(richEdit, lastDoc, systemFace, false);
        lastApplied = factor;
        return fits();
    };
    bool result = false;
    if (tryFactor(1.0)) {
        result = true;
    } else {
        double lo = minScale;
        double hi = 1.0;
        double best = -1.0;
        for (int iteration = 0; iteration < 6; ++iteration) {
            const double mid = (lo + hi) * 0.5;
            if (tryFactor(mid)) {
                best = mid;
                lo = mid;
            } else {
                hi = mid;
            }
        }
        if (best > 0.0) {
            if (lastApplied != best) tryFactor(best);
            result = true;
        } else {
            if (lastApplied != minScale) tryFactor(minScale);
            result = fits();
        }
    }
    fitted = std::move(lastDoc);
    SendMessageW(richEdit, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(richEdit, nullptr, TRUE);
    return result;
}

bool applyFittedDocument(HWND richEdit, const TextDocument &doc,
                         const std::wstring &systemFace, double minScale) {
    TextDocument fitted;
    return fitDocumentToWindow(richEdit, doc, systemFace, fitted, minScale);
}

TextDocument buildPrayerDetailDocument(const PrayerInfo &prayer) {
    DocumentBuilder b;
    ParagraphStyle title;
    title.pt = 15;
    title.bold = true;
    title.spaceAfter = 2;
    b.addParagraph(prayer.name, title);
    if (!prayer.subtitle.empty()) {
        ParagraphStyle sub;
        sub.pt = 10;
        sub.color = 1;
        sub.spaceAfter = 10;
        b.addParagraph(prayer.subtitle, sub);
    }
    ParagraphStyle fact;
    fact.pt = 10;
    fact.spaceAfter = 3;
    if (!prayer.rakaats.empty()) {
        b.addParagraph(tr(L"Ракааты: ", L"Rakaats: ") + wide(prayer.rakaats),
                       fact);
    }
    if (!prayer.duration.empty()) {
        b.addParagraph(tr(L"Время: ", L"Time: ") + wide(prayer.duration), fact);
    }
    if (!prayer.instruction.empty()) {
        b.addParagraph(tr(L"Структура: ", L"Structure: ")
                           + wide(prayer.instruction),
                       fact);
    }
    ParagraphStyle body;
    body.pt = 10;
    body.spaceBefore = 6;
    body.spaceAfter = 6;
    if (!prayer.p1.empty()) b.addParagraph(prayer.p1, body);
    if (!prayer.p2.empty()) b.addParagraph(prayer.p2, body);
    if (!prayer.p3.empty()) b.addParagraph(prayer.p3, body);
    return b.take();
}

TextDocument buildStepDocument(const GuideStep &step, bool showArabic,
                               bool showTranslit, bool showExplanations) {
    DocumentBuilder b;
    if (!step.label.empty()) {
        ParagraphStyle label;
        label.pt = 9;
        label.bold = true;
        label.color = 1;
        label.spaceAfter = 2;
        b.addParagraph(wide(step.label), label);
    }
    ParagraphStyle title;
    title.pt = 14;
    title.bold = true;
    title.spaceAfter = 2;
    b.addParagraph(wide(step.title), title);
    if (!step.titleInfo.empty()) {
        ParagraphStyle info;
        info.pt = 10;
        info.color = 1;
        info.spaceAfter = 8;
        b.addParagraph(wide(step.titleInfo), info);
    }
    for (const GuideMessage &message : step.messages) {
        if (!showExplanations && message.type != 2) continue;
        if (message.type == 2 && !message.arabic.empty()) {
            if (showArabic) {
                ParagraphStyle arabicStyle;
                arabicStyle.pt = 15;
                arabicStyle.arabic = true;
                arabicStyle.rtl = true;
                arabicStyle.align = 2;
                arabicStyle.leftIndent = 14;
                arabicStyle.rightIndent = 14;
                arabicStyle.spaceBefore = 4;
                arabicStyle.spaceAfter = showTranslit ? 3 : 8;
                b.addParagraph(stripGuillemets(wide(message.arabic)),
                               arabicStyle);
            }
            if (showTranslit) {
                ParagraphStyle translitStyle;
                translitStyle.pt = 10;
                translitStyle.bold = true;
                translitStyle.leftIndent = 16;
                translitStyle.rightIndent = 16;
                translitStyle.spaceBefore = showArabic ? 0 : 2;
                translitStyle.spaceAfter = 8;
                b.addParagraph(wide(message.text), translitStyle);
            }
            continue;
        }
        ParagraphStyle style;
        style.pt = 10;
        style.spaceAfter = 6;
        if (message.type == 2) {
            style.bold = true;
            style.leftIndent = 16;
            style.rightIndent = 16;
            style.spaceBefore = 2;
            style.spaceAfter = 8;
        }
        b.addParagraph(wide(message.text), style);
    }
    return b.take();
}

TextDocument buildFinishDocument(const std::string &finishText) {
    DocumentBuilder b;
    const std::wstring text = wide(finishText);
    size_t start = 0;
    bool first = true;
    do {
        size_t end = text.find('\n', start);
        std::wstring line = text.substr(
            start, end == std::wstring::npos ? std::wstring::npos : end - start);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (!line.empty()) {
            ParagraphStyle style;
            style.align = 1;
            style.pt = first ? 15 : 11;
            style.bold = first;
            style.spaceBefore = first ? 40 : 8;
            style.spaceAfter = 8;
            b.addParagraph(line, style);
            first = false;
        }
        if (end == std::wstring::npos) break;
        start = end + 1;
    } while (start <= text.size());
    return b.take();
}

TextDocument buildPositionDocument(const PositionInfo &position) {
    DocumentBuilder b;
    ParagraphStyle sub;
    sub.pt = 9;
    sub.color = 1;
    sub.spaceAfter = 8;
    b.addParagraph(tr(L"Положение молящегося", L"Prayer position"), sub);
    ParagraphStyle body;
    body.pt = 10;
    body.spaceAfter = 6;
    b.addParagraph(wide(position.description), body);
    return b.take();
}

TextDocument buildArticleDocument(const ArticleInfo &article) {
    DocumentBuilder b;
    addAboutBlocks(b, article.blocks, 0);
    return b.take();
}

TextDocument buildFormulasDocument(const std::vector<FormulaInfo> &formulas,
                                   const std::map<std::string, std::string> &arabic,
                                   bool showArabic, bool showTranslit) {
    DocumentBuilder b;
    bool first = true;
    for (const FormulaInfo &formula : formulas) {
        ParagraphStyle name;
        name.pt = 11;
        name.bold = true;
        name.spaceBefore = first ? 0 : 10;
        name.spaceAfter = 2;
        b.addParagraph(wide(formula.name.empty() ? formula.code : formula.name), name);
        const auto it = arabic.find(formula.code);
        if (showArabic && it != arabic.end() && !it->second.empty()) {
            ParagraphStyle arabicStyle;
            arabicStyle.pt = 14;
            arabicStyle.arabic = true;
            arabicStyle.rtl = true;
            arabicStyle.align = 2;
            arabicStyle.leftIndent = 14;
            arabicStyle.rightIndent = 14;
            arabicStyle.spaceBefore = 4;
            arabicStyle.spaceAfter = 4;
            b.addParagraph(wide(it->second), arabicStyle);
        }
        if (showTranslit) {
            ParagraphStyle text;
            text.pt = 10;
            text.leftIndent = 12;
            text.spaceAfter = 4;
            b.addParagraph(wide(formula.text), text);
        }
        first = false;
    }
    return b.take();
}

TextDocument buildSurahsDocument(const std::vector<SurahInfo> &surahs,
                                 bool showArabic, bool showTranslit) {
    DocumentBuilder b;
    bool first = true;
    for (const SurahInfo &surah : surahs) {
        ParagraphStyle name;
        name.pt = 12;
        name.bold = true;
        name.spaceBefore = first ? 0 : 12;
        name.spaceAfter = 3;
        std::wstring displayName = wide(surah.name);
        if (!displayName.empty() && displayName[0] >= L'а'
            && displayName[0] <= L'я') {
            displayName[0] = static_cast<wchar_t>(displayName[0] - 0x20);
        }
        b.addParagraph(displayName, name);
        if (showArabic && !surah.arabic.empty()) {
            ParagraphStyle arabicStyle;
            arabicStyle.pt = 15;
            arabicStyle.arabic = true;
            arabicStyle.rtl = true;
            arabicStyle.align = 2;
            arabicStyle.leftIndent = 14;
            arabicStyle.rightIndent = 14;
            arabicStyle.spaceBefore = 4;
            arabicStyle.spaceAfter = 4;
            b.addParagraph(wide(surah.arabic), arabicStyle);
        }
        if (showTranslit) {
            ParagraphStyle text;
            text.pt = 10;
            text.leftIndent = 12;
            text.spaceAfter = 6;
            b.addParagraph(wide(surah.text), text);
        }
        first = false;
    }
    return b.take();
}
