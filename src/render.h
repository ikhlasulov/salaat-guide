#pragma once

#include "guide.h"

#include <map>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

struct DocRun {
    int start = 0;
    int end = 0;
    double pt = 10.0;
    bool bold = false;
    bool italic = false;
    int color = 0;   // 0 = window text, 1 = gray text
    int face = 0;    // 0 = system font, 1 = Tahoma (Arabic)
};

struct DocPara {
    int start = 0;
    int end = 0;  // includes the paragraph break
    int align = 0;  // 0 = left, 1 = center, 2 = right
    int leftIndent = 0;   // logical pixels at 96 dpi
    int rightIndent = 0;
    int spaceBefore = 0;
    int spaceAfter = 0;
    bool rtl = false;
};

struct TextDocument {
    std::wstring text;
    std::vector<DocRun> runs;
    std::vector<DocPara> paras;
};

struct ParagraphStyle {
    double pt = 10.0;
    bool bold = false;
    bool italic = false;
    int color = 0;
    int align = 0;
    int leftIndent = 0;
    int rightIndent = 0;
    int spaceBefore = 0;
    int spaceAfter = 5;
    bool rtl = false;
    bool arabic = false;
};

class DocumentBuilder {
public:
    void addParagraph(const std::wstring &text, const ParagraphStyle &style);
    void addParagraph(const std::string &utf8, const ParagraphStyle &style);
    const TextDocument &document() const { return m_doc; }
    TextDocument take() { return std::move(m_doc); }

private:
    TextDocument m_doc;
};

// Loads Msftedit.dll (RICHEDIT50W) with fallback to Riched20.dll
// (RichEdit20W).  The returned class name stays valid for the process.
bool loadRichEditLibrary();
const wchar_t *richEditClassName();

void applyTextDocument(HWND richEdit, const TextDocument &doc,
                       const std::wstring &systemFace, bool redraw = true);
TextDocument scaleDocument(const TextDocument &doc, double factor);
// Applies the document, shrinking fonts/spacing until all text fits into the
// visible client area without a scrollbar, and returns the fitted document.
bool fitDocumentToWindow(HWND richEdit, const TextDocument &doc,
                         const std::wstring &systemFace,
                         TextDocument &fitted, double minScale = 0.25);
bool applyFittedDocument(HWND richEdit, const TextDocument &doc,
                         const std::wstring &systemFace,
                         double minScale = 0.25);

// Document builders for every view of the guide.
TextDocument buildPrayerDetailDocument(const PrayerInfo &prayer);
TextDocument buildStepDocument(const GuideStep &step, bool showArabic,
                               bool showTranslit,
                               bool showExplanations = true);
TextDocument buildFinishDocument(const std::string &finishText);
TextDocument buildPositionDocument(const PositionInfo &position);
TextDocument buildArticleDocument(const ArticleInfo &article);
TextDocument buildFormulasDocument(const std::vector<FormulaInfo> &formulas,
                                   const std::map<std::string, std::string> &arabic,
                                   bool showArabic, bool showTranslit);
TextDocument buildSurahsDocument(const std::vector<SurahInfo> &surahs,
                                 bool showArabic, bool showTranslit);
