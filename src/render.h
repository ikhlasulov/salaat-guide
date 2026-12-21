#pragma once

#include "guide.h"

#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

struct DocRun {
    int start = 0;
    int end = 0;
    int pt = 10;
    bool bold = false;
    bool italic = false;
    int color = 0;  // 0 = window text, 1 = gray text
};

struct DocPara {
    int start = 0;
    int end = 0;  // includes the paragraph break
    int align = 0;  // 0 = left, 1 = center
    int leftIndent = 0;   // logical pixels at 96 dpi
    int rightIndent = 0;
    int spaceBefore = 0;
    int spaceAfter = 0;
};

struct TextDocument {
    std::wstring text;
    std::vector<DocRun> runs;
    std::vector<DocPara> paras;
};

struct ParagraphStyle {
    int pt = 10;
    bool bold = false;
    bool italic = false;
    int color = 0;
    int align = 0;
    int leftIndent = 0;
    int rightIndent = 0;
    int spaceBefore = 0;
    int spaceAfter = 5;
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
                       const std::wstring &systemFace);

// Document builders for every view of the guide.
TextDocument buildPrayerDetailDocument(const PrayerInfo &prayer);
TextDocument buildStepDocument(const GuideStep &step);
TextDocument buildFinishDocument(const std::string &finishText);
TextDocument buildPositionDocument(const PositionInfo &position);
TextDocument buildArticleDocument(const ArticleInfo &article);
TextDocument buildFormulasDocument(const std::vector<FormulaInfo> &formulas);
TextDocument buildSurahsDocument(const std::vector<SurahInfo> &surahs);
