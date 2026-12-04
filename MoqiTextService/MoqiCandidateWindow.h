//
//    Copyright (C) 2026
//

#pragma once

#include <LibIME2/src/ComObject.h>
#include <LibIME2/src/ImeWindow.h>

#include <string>
#include <vector>

#include "TingYuCandidateView.h"
#include "TingYuStyle.h"

namespace Ime {
class EditSession;
}

namespace Moqi {

struct CandidateUiItem {
    std::wstring text;
    std::wstring comment;

    bool operator==(const CandidateUiItem& other) const {
        return text == other.text && comment == other.comment;
    }

    bool operator!=(const CandidateUiItem& other) const {
        return !(*this == other);
    }

    std::wstring combinedText() const {
        if (comment.empty()) {
            return text;
        }
        return text + L" " + comment;
    }
};

// TSF-facing adapter around the shared 听雨 renderer. The window is a
// per-pixel-alpha layered popup: rounded corners and the soft shadow live in
// the alpha channel, so no window region is needed.
class CandidateWindow
    : public Ime::ImeWindow,
      public Ime::ComObject<Ime::ComInterface<ITfCandidateListUIElement>> {
public:
    CandidateWindow(Ime::TextService* service, Ime::EditSession* session);

    STDMETHODIMP GetDescription(BSTR* pbstrDescription);
    STDMETHODIMP GetGUID(GUID* pguid);
    STDMETHODIMP Show(BOOL bShow);
    STDMETHODIMP IsShown(BOOL* pbShow);

    STDMETHODIMP GetUpdatedFlags(DWORD* pdwFlags);
    STDMETHODIMP GetDocumentMgr(ITfDocumentMgr** ppdim);
    STDMETHODIMP GetCount(UINT* puCount);
    STDMETHODIMP GetSelection(UINT* puIndex);
    STDMETHODIMP GetString(UINT uIndex, BSTR* pbstr);
    STDMETHODIMP GetPageIndex(UINT* puIndex, UINT uSize, UINT* puPageCnt);
    STDMETHODIMP SetPageIndex(UINT* puIndex, UINT uPageCnt);
    STDMETHODIMP GetCurrentPage(UINT* puPage);

    void add(CandidateUiItem item, wchar_t selKey);
    void clear();
    void setCandPerRow(int n);
    void setCandSpacing(int spacing);
    void setCurrentSel(int sel);
    void setUseCursor(bool use);
    void setPreeditText(std::wstring text);
    void setPreeditCursor(int cursor);
    void setCommentFont(HFONT font);
    void setBackgroundColor(COLORREF color);
    void setHighlightColor(COLORREF color);
    void setTextColor(COLORREF color);
    void setHighlightTextColor(COLORREF color);
    void setCommentColor(COLORREF color);
    void setCommentHighlightColor(COLORREF color);
    void syncOwner(Ime::EditSession* session);
    void recalculateSize() override;

    // 听雨 appearance surface. TextService pushes a full style; the six legacy
    // colour setters above additionally mark the palette as user-configured.
    void setStyle(const TingYu::CandidateStyle& style);
    TingYu::CandidateStyle& style() { return style_; }
    void setConfiguredColors(COLORREF background, COLORREF highlight, COLORREF text,
                             COLORREF highlightText, COLORREF comment, COLORREF commentHighlight);
    void setPageInfo(bool visible, int current, int total);
    void setFont(HFONT font);
    void move(int x, int y);
    void moveToInputRect(const RECT& caretRect);

protected:
    ~CandidateWindow(void) override;

    LRESULT wndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    void syncModel();
    void present();
    void invalidate();
    void resizeToSurface();
    void onLButtonDown(WPARAM wp, LPARAM lp);
    void onLButtonUp(WPARAM wp, LPARAM lp);
    void onMouseMove(WPARAM wp, LPARAM lp);
    void onMouseLeave();
    void onMouseWheel(WPARAM wp, LPARAM lp);
    void updateHover(int x, int y);

private:
    BOOL shown_;
    TingYu::CandidateStyle style_;
    TingYu::CandidateView view_;
    bool colorsConfigured_;
    COLORREF configuredBackground_;
    COLORREF configuredHighlight_;
    COLORREF configuredText_;
    COLORREF configuredHighlightText_;
    COLORREF configuredComment_;
    COLORREF configuredCommentHighlight_;
    std::wstring preedit_;
    int preeditCursor_;
    std::vector<wchar_t> selKeys_;
    std::vector<CandidateUiItem> items_;
    int currentSel_;
    int hoverSel_;
    int pressedSel_;
    TingYu::PageButton hoverPage_;
    TingYu::PageButton pressedPage_;
    bool draggingWindow_;
    bool trackingMouse_;
    bool useCursor_;
    bool dirty_;
    bool presenting_;
};

} // namespace Moqi