//
//    Copyright (C) 2026
//

#include "MoqiCandidateWindow.h"
#include "MoqiTextService.h"

#include <LibIME2/src/DebugLogConfig.h>
#include <LibIME2/src/DebugLogFile.h>
#include <LibIME2/src/EditSession.h>
#include <LibIME2/src/TextService.h>
#include <windowsx.h>

#include <algorithm>
#include <cassert>
#include <fstream>
#include <sstream>

#include "TingYuBrand.h"

namespace {

std::wstring currentProcessPath() {
    std::wstring buffer(MAX_PATH, L'\0');
    DWORD len = ::GetModuleFileNameW(nullptr, &buffer[0], static_cast<DWORD>(buffer.size()));
    if (len == 0) {
        return L"";
    }
    while (len >= buffer.size() - 1) {
        buffer.resize(buffer.size() * 2);
        len = ::GetModuleFileNameW(nullptr, &buffer[0], static_cast<DWORD>(buffer.size()));
        if (len == 0) {
            return L"";
        }
    }
    buffer.resize(len);
    return buffer;
}

std::wstring processBaseName(const std::wstring& imagePath) {
    const size_t pos = imagePath.find_last_of(L"\\/");
    return pos == std::wstring::npos ? imagePath : imagePath.substr(pos + 1);
}

std::wstring timestampNow() {
    SYSTEMTIME st{};
    ::GetLocalTime(&st);
    wchar_t buffer[64] = {0};
    _snwprintf_s(buffer, _countof(buffer), _TRUNCATE,
        L"%04u-%02u-%02u %02u:%02u:%02u.%03u",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return buffer;
}

std::wstring formatCandidateWindowLogLine(const std::wstring& message) {
    const std::wstring exeName = processBaseName(currentProcessPath());
    std::wostringstream line;
    line << L"[" << timestampNow() << L"]"
         << L"[pid=" << ::GetCurrentProcessId() << L"]"
         << L"[tid=" << ::GetCurrentThreadId() << L"]"
         << L"[exe=" << (exeName.empty() ? L"<unknown>" : exeName) << L"] "
         << message;
    return line.str();
}

void appendCandidateWindowLog(const std::wstring& message) {
    if (!Ime::isTraceLoggingEnabled()) {
        return;
    }

    const wchar_t* localAppData = _wgetenv(L"LOCALAPPDATA");
    if (!localAppData || !*localAppData) {
        return;
    }

    std::wstring logDir = std::wstring(localAppData) + L"\\MoqiIM\\Log";
    std::wstring logPath = Ime::DebugLogFile::prepareDailyLogFilePath(
        logDir, L"candidate-window.log");
    if (logPath.empty()) {
        return;
    }

    std::wofstream stream(logPath, std::ios::app);
    if (!stream.is_open()) {
        return;
    }
    stream << formatCandidateWindowLogLine(message) << L"\n";
}

std::wstring hwndToString(HWND hwnd) {
    std::wostringstream stream;
    stream << L"0x" << std::hex << reinterpret_cast<UINT_PTR>(hwnd) << std::dec;
    return stream.str();
}

void logCandidateWindowState(const std::wstring& tag, HWND hwnd) {
    if (!hwnd) {
        appendCandidateWindowLog(tag + L" hwnd=<null>");
        return;
    }

    RECT rect{};
    ::GetWindowRect(hwnd, &rect);
    const DWORD style = static_cast<DWORD>(::GetWindowLongPtr(hwnd, GWL_STYLE));
    const DWORD exStyle = static_cast<DWORD>(::GetWindowLongPtr(hwnd, GWL_EXSTYLE));
    const HWND owner = reinterpret_cast<HWND>(::GetWindowLongPtr(hwnd, GWLP_HWNDPARENT));
    const HWND gwOwner = ::GetWindow(hwnd, GW_OWNER);
    const HWND parent = ::GetParent(hwnd);
    const HWND root = ::GetAncestor(hwnd, GA_ROOT);
    const HWND rootOwner = ::GetAncestor(hwnd, GA_ROOTOWNER);

    std::wostringstream log;
    log << tag
        << L" hwnd=" << hwndToString(hwnd)
        << L" visible=" << (::IsWindowVisible(hwnd) ? L"true" : L"false")
        << L" owner=" << hwndToString(owner)
        << L" gw_owner=" << hwndToString(gwOwner)
        << L" parent=" << hwndToString(parent)
        << L" root=" << hwndToString(root)
        << L" root_owner=" << hwndToString(rootOwner)
        << L" style=0x" << std::hex << style
        << L" exstyle=0x" << exStyle << std::dec
        << L" rect=(" << rect.left << L"," << rect.top << L"," << rect.right << L"," << rect.bottom << L")";
    appendCandidateWindowLog(log.str());
}

HWND normalizeCandidateOwnerWindow(HWND hwnd, bool immersive, const wchar_t* reason) {
    if (hwnd == nullptr) {
        return nullptr;
    }

    const HWND root = ::GetAncestor(hwnd, GA_ROOT);
    const HWND rootOwner = ::GetAncestor(hwnd, GA_ROOTOWNER);
    const HWND normalized = immersive ? hwnd : (root != nullptr ? root : hwnd);

    std::wostringstream log;
    log << L"[normalizeCandidateOwnerWindow] reason=" << reason
        << L" immersive=" << (immersive ? L"true" : L"false")
        << L" raw=" << hwndToString(hwnd)
        << L" root=" << hwndToString(root)
        << L" root_owner=" << hwndToString(rootOwner)
        << L" normalized=" << hwndToString(normalized);
    appendCandidateWindowLog(log.str());
    return normalized;
}

void enforceCandidateWindowTopmost(HWND hwnd, bool showWindow, const wchar_t* reason) {
    if (!hwnd) {
        return;
    }

    UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
    if (showWindow) {
        flags |= SWP_SHOWWINDOW;
    }

    ::SetLastError(0);
    const BOOL ok = ::SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, flags);
    const DWORD error = ok ? 0 : ::GetLastError();

    std::wostringstream log;
    log << L"[enforceCandidateWindowTopmost] reason=" << reason
        << L" hwnd=" << hwndToString(hwnd)
        << L" show=" << (showWindow ? L"true" : L"false")
        << L" ok=" << (ok ? L"true" : L"false");
    if (!ok) {
        log << L" last_error=" << error;
    }
    appendCandidateWindowLog(log.str());
    logCandidateWindowState(L"[CandidateWindow::state]", hwnd);
}

HWND resolveCandidateOwnerWindow(Ime::EditSession* session) {
    HWND hwnd = nullptr;
    const wchar_t* source = L"none";
    if (session != nullptr) {
        if (ITfContext* context = session->context()) {
            ITfContextView* view = nullptr;
            if (SUCCEEDED(context->GetActiveView(&view)) && view != nullptr) {
                view->GetWnd(&hwnd);
                if (hwnd != nullptr) {
                    source = L"context-view";
                }
                view->Release();
            }
        }
    }
    if (hwnd == nullptr) {
        hwnd = ::GetFocus();
        if (hwnd != nullptr) {
            source = L"GetFocus";
        }
    }
    if (hwnd == nullptr) {
        hwnd = ::GetForegroundWindow();
        if (hwnd != nullptr) {
            source = L"GetForegroundWindow";
        }
    }
    std::wostringstream log;
    log << L"[resolveCandidateOwnerWindow] session=" << session
        << L" source=" << source << L" hwnd=" << hwnd;
    appendCandidateWindowLog(log.str());
    return hwnd;
}

} // namespace

namespace Moqi {

CandidateWindow::CandidateWindow(Ime::TextService* service, Ime::EditSession* session)
    : Ime::ImeWindow(service),
      shown_(false),
      style_(TingYu::lightStyle()),
      colorsConfigured_(false),
      configuredBackground_(style_.background),
      configuredHighlight_(style_.accent),
      configuredText_(style_.text),
      configuredHighlightText_(style_.accentText),
      configuredComment_(style_.comment),
      configuredCommentHighlight_(style_.commentSelected),
      preeditCursor_(0),
      currentSel_(0),
      hoverSel_(-1),
      pressedSel_(-1),
      hoverPage_(TingYu::PageButton::None),
      pressedPage_(TingYu::PageButton::None),
      draggingWindow_(false),
      trackingMouse_(false),
      useCursor_(true),
      dirty_(true),
      presenting_(false) {
    margin_ = 0;

    const HWND rawOwner = resolveCandidateOwnerWindow(session);
    const HWND owner = normalizeCandidateOwnerWindow(rawOwner, service->isImmersive(), L"ctor");
    create(owner, WS_POPUP | WS_CLIPCHILDREN,
           WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED);

    view_.setStyle(style_);

    std::wostringstream log;
    log << L"[CandidateWindow::ctor] hwnd=" << hwnd_
        << L" raw_owner=" << rawOwner
        << L" owner=" << owner;
    appendCandidateWindowLog(log.str());
    logCandidateWindowState(L"[CandidateWindow::ctor.state]", hwnd_);
}

CandidateWindow::~CandidateWindow(void) {
}

STDMETHODIMP CandidateWindow::GetDescription(BSTR* pbstrDescription) {
    if (!pbstrDescription) {
        return E_INVALIDARG;
    }
    *pbstrDescription = SysAllocString(TingYu::kCandidateUiDescription);
    return S_OK;
}

STDMETHODIMP CandidateWindow::GetGUID(GUID* pguid) {
    if (!pguid) {
        return E_INVALIDARG;
    }
    *pguid = {0x89671502, 0x43ab, 0x4939, {0x84, 0x6f, 0xe8, 0x30, 0x2b, 0x73, 0x7d, 0x3c}};
    return S_OK;
}

STDMETHODIMP CandidateWindow::Show(BOOL bShow) {
    shown_ = bShow;
    {
        std::wostringstream log;
        log << L"[CandidateWindow::Show] bShow=" << bShow
            << L" hwnd=" << hwnd_
            << L" owner=" << reinterpret_cast<HWND>(::GetWindowLongPtr(hwnd_, GWLP_HWNDPARENT))
            << L" gw_owner=" << ::GetWindow(hwnd_, GW_OWNER);
        appendCandidateWindowLog(log.str());
    }
    if (shown_) {
        syncModel();
        present();
        show();
        enforceCandidateWindowTopmost(hwnd_, true, L"Show(TRUE)");
    } else {
        hide();
        logCandidateWindowState(L"[CandidateWindow::hide.state]", hwnd_);
    }
    return S_OK;
}

STDMETHODIMP CandidateWindow::IsShown(BOOL* pbShow) {
    if (!pbShow) {
        return E_INVALIDARG;
    }
    *pbShow = shown_;
    return S_OK;
}

STDMETHODIMP CandidateWindow::GetUpdatedFlags(DWORD* pdwFlags) {
    if (!pdwFlags) {
        return E_INVALIDARG;
    }
    *pdwFlags = TF_CLUIE_DOCUMENTMGR | TF_CLUIE_COUNT | TF_CLUIE_SELECTION |
                TF_CLUIE_STRING | TF_CLUIE_PAGEINDEX | TF_CLUIE_CURRENTPAGE;
    return S_OK;
}

STDMETHODIMP CandidateWindow::GetDocumentMgr(ITfDocumentMgr** ppdim) {
    if (!textService_ || !textService_->currentContext()) {
        return E_FAIL;
    }
    return textService_->currentContext()->GetDocumentMgr(ppdim);
}

STDMETHODIMP CandidateWindow::GetCount(UINT* puCount) {
    if (!puCount) {
        return E_INVALIDARG;
    }
    *puCount = (std::min<UINT>)(10, static_cast<UINT>(items_.size()));
    return S_OK;
}

STDMETHODIMP CandidateWindow::GetSelection(UINT* puIndex) {
    if (!puIndex) {
        return E_INVALIDARG;
    }
    assert(currentSel_ >= 0);
    *puIndex = static_cast<UINT>(currentSel_);
    return S_OK;
}

STDMETHODIMP CandidateWindow::GetString(UINT uIndex, BSTR* pbstr) {
    if (!pbstr) {
        return E_INVALIDARG;
    }
    if (uIndex >= items_.size()) {
        return E_INVALIDARG;
    }
    *pbstr = SysAllocString(items_[uIndex].combinedText().c_str());
    return S_OK;
}

STDMETHODIMP CandidateWindow::GetPageIndex(UINT* puIndex, UINT uSize, UINT* puPageCnt) {
    if (!puPageCnt) {
        return E_INVALIDARG;
    }
    *puPageCnt = 1;
    if (puIndex) {
        if (uSize < *puPageCnt) {
            return E_INVALIDARG;
        }
        puIndex[0] = 0;
    }
    return S_OK;
}

STDMETHODIMP CandidateWindow::SetPageIndex(UINT* puIndex, UINT uPageCnt) {
    (void)uPageCnt;
    if (!puIndex) {
        return E_INVALIDARG;
    }
    return S_OK;
}

STDMETHODIMP CandidateWindow::GetCurrentPage(UINT* puPage) {
    if (!puPage) {
        return E_INVALIDARG;
    }
    *puPage = 0;
    return S_OK;
}

void CandidateWindow::add(CandidateUiItem item, wchar_t selKey) {
    items_.push_back(std::move(item));
    selKeys_.push_back(selKey);
    dirty_ = true;
}

void CandidateWindow::clear() {
    items_.clear();
    selKeys_.clear();
    hoverSel_ = -1;
    hoverPage_ = TingYu::PageButton::None;
    if (::GetCapture() != hwnd_) {
        pressedSel_ = -1;
        pressedPage_ = TingYu::PageButton::None;
    }
    dirty_ = true;
}

void CandidateWindow::setCandPerRow(int n) {
    n = (std::max)(1, n);
    if (style_.columns != n) {
        style_.columns = n;
        recalculateSize();
    }
}

void CandidateWindow::setCandSpacing(int spacing) {
    spacing = (std::max)(0, spacing);
    if (style_.columnGap != spacing) {
        style_.columnGap = spacing;
        recalculateSize();
        invalidate();
    }
}

void CandidateWindow::setCurrentSel(int sel) {
    if (items_.empty()) {
        currentSel_ = 0;
        return;
    }
    if (sel < 0 || sel >= static_cast<int>(items_.size())) {
        sel = 0;
    }
    if (currentSel_ != sel) {
        currentSel_ = sel;
        invalidate();
    }
}

void CandidateWindow::setUseCursor(bool use) {
    if (useCursor_ != use) {
        useCursor_ = use;
        invalidate();
    }
}

void CandidateWindow::setPreeditText(std::wstring text) {
    if (preedit_ != text) {
        preedit_ = std::move(text);
        if (preeditCursor_ > static_cast<int>(preedit_.length())) {
            preeditCursor_ = static_cast<int>(preedit_.length());
        }
        recalculateSize();
        invalidate();
    }
}

void CandidateWindow::setPreeditCursor(int cursor) {
    cursor = (std::max)(0, (std::min)(cursor, static_cast<int>(preedit_.length())));
    if (preeditCursor_ != cursor) {
        preeditCursor_ = cursor;
        if (!preedit_.empty()) {
            invalidate();
        }
    }
}

void CandidateWindow::setCommentFont(HFONT font) {
    // Type is driven by the 听雨 style (GDI+), not by GDI HFONTs.
    (void)font;
}

void CandidateWindow::setFont(HFONT font) {
    // Overridden so the base class does not take ownership of a font the
    // TextService also deletes; rendering uses the style's font faces.
    (void)font;
}

void CandidateWindow::setBackgroundColor(COLORREF color) {
    configuredBackground_ = color;
    setConfiguredColors(configuredBackground_, configuredHighlight_, configuredText_,
                        configuredHighlightText_, configuredComment_, configuredCommentHighlight_);
}

void CandidateWindow::setHighlightColor(COLORREF color) {
    configuredHighlight_ = color;
    setConfiguredColors(configuredBackground_, configuredHighlight_, configuredText_,
                        configuredHighlightText_, configuredComment_, configuredCommentHighlight_);
}

void CandidateWindow::setTextColor(COLORREF color) {
    configuredText_ = color;
    setConfiguredColors(configuredBackground_, configuredHighlight_, configuredText_,
                        configuredHighlightText_, configuredComment_, configuredCommentHighlight_);
}

void CandidateWindow::setHighlightTextColor(COLORREF color) {
    configuredHighlightText_ = color;
    setConfiguredColors(configuredBackground_, configuredHighlight_, configuredText_,
                        configuredHighlightText_, configuredComment_, configuredCommentHighlight_);
}

void CandidateWindow::setCommentColor(COLORREF color) {
    configuredComment_ = color;
    setConfiguredColors(configuredBackground_, configuredHighlight_, configuredText_,
                        configuredHighlightText_, configuredComment_, configuredCommentHighlight_);
}

void CandidateWindow::setCommentHighlightColor(COLORREF color) {
    configuredCommentHighlight_ = color;
    setConfiguredColors(configuredBackground_, configuredHighlight_, configuredText_,
                        configuredHighlightText_, configuredComment_, configuredCommentHighlight_);
}

void CandidateWindow::setStyle(const TingYu::CandidateStyle& style) {
    style_ = style;
    if (colorsConfigured_) {
        setConfiguredColors(configuredBackground_, configuredHighlight_, configuredText_,
                            configuredHighlightText_, configuredComment_, configuredCommentHighlight_);
    } else {
        dirty_ = true;
        invalidate();
    }
}

void CandidateWindow::setConfiguredColors(COLORREF background, COLORREF highlight, COLORREF text,
                                          COLORREF highlightText, COLORREF comment,
                                          COLORREF commentHighlight) {
    colorsConfigured_ = true;
    configuredBackground_ = background;
    configuredHighlight_ = highlight;
    configuredText_ = text;
    configuredHighlightText_ = highlightText;
    configuredComment_ = comment;
    configuredCommentHighlight_ = commentHighlight;

    // Derive every dependent token from the six configured colours so a custom
    // skin stays coherent instead of leaving default-grey badges and borders.
    const bool dark = TingYu::luminance(background) < 0.35f;
    style_.dark = dark;
    style_.background = background;
    style_.backgroundEnd = dark ? TingYu::lighten(background, 0.05f)
                                : TingYu::darken(background, 0.03f);
    style_.border = dark ? TingYu::lighten(background, 0.16f) : TingYu::darken(background, 0.16f);
    style_.divider = dark ? TingYu::lighten(background, 0.12f) : TingYu::darken(background, 0.10f);
    style_.text = text;
    style_.comment = comment;
    style_.accent = highlight;
    style_.accentEnd = dark ? TingYu::lighten(highlight, 0.22f) : TingYu::lighten(highlight, 0.14f);
    style_.accentText = highlightText;
    style_.commentSelected = commentHighlight;
    style_.badgeBackground = dark ? TingYu::lighten(background, 0.10f)
                                  : TingYu::darken(background, 0.07f);
    style_.badgeText = dark ? TingYu::lighten(comment, 0.20f) : TingYu::darken(comment, 0.25f);
    style_.hoverBackground = dark ? TingYu::lighten(background, 0.08f)
                                  : TingYu::darken(background, 0.045f);
    style_.hoverBorder = dark ? TingYu::lighten(background, 0.20f)
                              : TingYu::darken(background, 0.18f);
    style_.pageText = comment;
    style_.preeditText = highlight;
    style_.caret = style_.accentEnd;
    style_.shadowColor = dark ? RGB(0, 6, 10) : TingYu::darken(background, 0.62f);
    dirty_ = true;
    invalidate();
}

void CandidateWindow::setPageInfo(bool visible, int current, int total) {
    TingYu::PageInfo& page = view_.model().page;
    if (page.visible != visible || page.current != current || page.total != total) {
        page.visible = visible;
        page.current = current;
        page.total = total;
        recalculateSize();
        invalidate();
    }
}

void CandidateWindow::syncOwner(Ime::EditSession* session) {
    if (!hwnd_) {
        return;
    }

    const HWND rawOwner = resolveCandidateOwnerWindow(session);
    const HWND owner = normalizeCandidateOwnerWindow(rawOwner, textService_->isImmersive(), L"syncOwner");
    if (owner == nullptr) {
        std::wostringstream log;
        log << L"[CandidateWindow::syncOwner] owner unavailable hwnd=" << hwnd_
            << L" current_owner="
            << reinterpret_cast<HWND>(::GetWindowLongPtr(hwnd_, GWLP_HWNDPARENT))
            << L" current_gw_owner=" << ::GetWindow(hwnd_, GW_OWNER)
            << L" raw_owner=" << rawOwner
            << L" shown=" << shown_;
        appendCandidateWindowLog(log.str());
        logCandidateWindowState(L"[CandidateWindow::syncOwner.owner_unavailable.state]", hwnd_);
        return;
    }

    const HWND currentOwner =
        reinterpret_cast<HWND>(::GetWindowLongPtr(hwnd_, GWLP_HWNDPARENT));
    const HWND currentGwOwner = ::GetWindow(hwnd_, GW_OWNER);
    bool ownerUpdated = false;
    DWORD ownerError = 0;
    if (currentOwner != owner) {
        ::SetLastError(0);
        ::SetWindowLongPtr(hwnd_, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
        ownerError = ::GetLastError();
        ownerUpdated = ownerError == 0;
    }

    if (shown_) {
        enforceCandidateWindowTopmost(hwnd_, true, L"syncOwner");
    }

    std::wostringstream log;
    log << L"[CandidateWindow::syncOwner] hwnd=" << hwnd_
        << L" old_owner=" << currentOwner
        << L" old_gw_owner=" << currentGwOwner
        << L" raw_owner=" << rawOwner
        << L" new_owner=" << owner
        << L" shown=" << shown_
        << L" owner_updated=" << (ownerUpdated ? L"true" : L"false");
    if (ownerError != 0) {
        log << L" last_error=" << ownerError;
    }
    appendCandidateWindowLog(log.str());
    logCandidateWindowState(L"[CandidateWindow::syncOwner.state]", hwnd_);
}

void CandidateWindow::syncModel() {
    TingYu::CandidateModel model;
    model.preedit = preedit_;
    model.preeditCursor = preeditCursor_;
    model.selection = currentSel_;
    model.hover = hoverSel_;
    model.pressed = pressedSel_;
    model.useCursor = useCursor_;
    model.hoverPage = hoverPage_;
    model.pressedPage = pressedPage_;
    model.page = view_.model().page;
    model.items.reserve(items_.size());
    for (size_t i = 0; i < items_.size(); ++i) {
        TingYu::CandidateItem item;
        item.text = items_[i].text;
        item.comment = items_[i].comment;
        item.selKey = i < selKeys_.size() ? selKeys_[i] : L'1';
        model.items.push_back(std::move(item));
    }
    view_.setStyle(style_);
    view_.setModel(model);
}

void CandidateWindow::present() {
    if (!hwnd_ || presenting_) {
        return;
    }
    presenting_ = true;
    if (dirty_) {
        syncModel();
        view_.render();
        dirty_ = false;
    }
    TingYu::Surface& surface = view_.surface();
    if (surface.valid()) {
        RECT wr{};
        ::GetWindowRect(hwnd_, &wr);
        POINT pos{wr.left, wr.top};
        SIZE size{surface.width(), surface.height()};
        POINT src{0, 0};
        BLENDFUNCTION blend{};
        blend.BlendOp = AC_SRC_OVER;
        blend.BlendFlags = 0;
        blend.SourceConstantAlpha = 255;
        blend.AlphaFormat = AC_SRC_ALPHA;
        HDC screen = ::GetDC(nullptr);
        ::UpdateLayeredWindow(hwnd_, screen, &pos, &size, surface.dc(), &src, 0, &blend, ULW_ALPHA);
        ::ReleaseDC(nullptr, screen);
    }
    presenting_ = false;
}

void CandidateWindow::invalidate() {
    dirty_ = true;
    if (isVisible()) {
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void CandidateWindow::resizeToSurface() {
    syncModel();
    view_.render();
    dirty_ = false;
    if (!hwnd_) {
        return;
    }
    ::SetWindowPos(hwnd_, nullptr, 0, 0, view_.width(), view_.height(),
                   SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
    present();
}

void CandidateWindow::recalculateSize() {
    resizeToSurface();
    std::wostringstream log;
    log << L"[CandidateWindow::recalculateSize] items=" << items_.size()
        << L" width=" << view_.width() << L" height=" << view_.height()
        << L" perRow=" << style_.columns;
    appendCandidateWindowLog(log.str());
}

void CandidateWindow::move(int x, int y) {
    Ime::ImeWindow::move(x, y);
    present();
}

void CandidateWindow::moveToInputRect(const RECT& caretRect) {
    if (!hwnd_) {
        return;
    }
    if (dirty_) {
        syncModel();
        view_.render();
        dirty_ = false;
    }
    const int w = view_.width();
    const int h = view_.height();
    const int insetX = static_cast<int>(view_.marginLeft());
    const int insetY = static_cast<int>(view_.marginTop());

    int x = caretRect.left - insetX;
    int y = caretRect.bottom - insetY;

    RECT probe{x, y, x + w, y + h};
    HMONITOR monitor = ::MonitorFromRect(&probe, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT work{0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN)};
    if (::GetMonitorInfoW(monitor, &mi)) {
        work = mi.rcWork;
    }

    // Prefer flipping above the caret over covering the line being typed.
    if (y + h > work.bottom) {
        const int above = caretRect.top - insetY - h;
        y = above >= work.top ? above : work.bottom - h;
    }
    const int workLeft = work.left;
    const int workTop = work.top;
    const int workRight = work.right;
    const int workBottom = work.bottom;
    x = (std::max)(workLeft, (std::min)(x, workRight - w));
    y = (std::max)(workTop, (std::min)(y, workBottom - h));

    ::SetWindowPos(hwnd_, nullptr, x, y, w, h, SWP_NOACTIVATE | SWP_NOZORDER);
    present();
}

LRESULT CandidateWindow::wndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        ::BeginPaint(hwnd_, &ps);
        ::EndPaint(hwnd_, &ps);
        present();
        return 0;
    }
    case WM_ERASEBKGND:
        return TRUE;
    case WM_LBUTTONDOWN:
        onLButtonDown(wp, lp);
        return 0;
    case WM_MOUSEMOVE:
        onMouseMove(wp, lp);
        return 0;
    case WM_LBUTTONUP:
        onLButtonUp(wp, lp);
        return 0;
    case WM_MOUSELEAVE:
        onMouseLeave();
        return 0;
    case WM_MOUSEWHEEL:
        onMouseWheel(wp, lp);
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_SETCURSOR: {
        POINT pt{};
        ::GetCursorPos(&pt);
        ::ScreenToClient(hwnd_, &pt);
        const bool interactive = view_.hitTest(static_cast<float>(pt.x), static_cast<float>(pt.y)) >= 0 ||
                                 view_.hitTestPage(static_cast<float>(pt.x), static_cast<float>(pt.y)) !=
                                     TingYu::PageButton::None;
        ::SetCursor(::LoadCursorW(nullptr, interactive ? IDC_HAND : IDC_ARROW));
        return TRUE;
    }
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_DPICHANGED:
        if (auto* service = static_cast<Moqi::TextService*>(textService_)) {
            service->refreshCandidateAppearance();
        }
        invalidate();
        return 0;
    default:
        return Window::wndProc(msg, wp, lp);
    }
}

void CandidateWindow::updateHover(int x, int y) {
    const int idx = view_.hitTest(static_cast<float>(x), static_cast<float>(y));
    const TingYu::PageButton page = view_.hitTestPage(static_cast<float>(x), static_cast<float>(y));
    if (idx != hoverSel_ || page != hoverPage_) {
        hoverSel_ = idx;
        hoverPage_ = page;
        invalidate();
    }
}

void CandidateWindow::onLButtonDown(WPARAM wp, LPARAM lp) {
    POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    const TingYu::PageButton page = view_.hitTestPage(static_cast<float>(pt.x), static_cast<float>(pt.y));
    if (page != TingYu::PageButton::None) {
        pressedPage_ = page;
        pressedSel_ = -1;
        draggingWindow_ = false;
        ::SetCapture(hwnd_);
        invalidate();
        return;
    }
    const int hitIndex = view_.hitTest(static_cast<float>(pt.x), static_cast<float>(pt.y));
    if (hitIndex >= 0) {
        pressedSel_ = hitIndex;
        pressedPage_ = TingYu::PageButton::None;
        draggingWindow_ = false;
        ::SetCapture(hwnd_);
        invalidate();
        return;
    }

    pressedSel_ = -1;
    pressedPage_ = TingYu::PageButton::None;
    if (view_.insidePanel(static_cast<float>(pt.x), static_cast<float>(pt.y))) {
        draggingWindow_ = true;
        Ime::ImeWindow::onLButtonDown(wp, lp);
    }
}

void CandidateWindow::onLButtonUp(WPARAM wp, LPARAM lp) {
    const bool hadCapture = ::GetCapture() == hwnd_;
    if (hadCapture) {
        ::ReleaseCapture();
    }

    POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};

    if (draggingWindow_) {
        draggingWindow_ = false;
        Ime::ImeWindow::onLButtonUp(wp, lp);
        return;
    }

    if (pressedPage_ != TingYu::PageButton::None) {
        const TingYu::PageButton released =
            view_.hitTestPage(static_cast<float>(pt.x), static_cast<float>(pt.y));
        if (released == pressedPage_) {
            if (auto* service = static_cast<Moqi::TextService*>(textService_)) {
                service->changeCandidatePage(pressedPage_ == TingYu::PageButton::Prev);
            }
        }
        pressedPage_ = TingYu::PageButton::None;
        invalidate();
        return;
    }

    const int hitIndex = view_.hitTest(static_cast<float>(pt.x), static_cast<float>(pt.y));
    if (pressedSel_ >= 0 && hitIndex >= 0 &&
        (hitIndex == currentSel_ || hitIndex == pressedSel_)) {
        if (auto* service = static_cast<Moqi::TextService*>(textService_)) {
            service->selectCandidate(hitIndex);
        }
    }
    pressedSel_ = -1;
    invalidate();
}

void CandidateWindow::onMouseMove(WPARAM wp, LPARAM lp) {
    if (!trackingMouse_) {
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd_;
        if (::TrackMouseEvent(&tme)) {
            trackingMouse_ = true;
        }
    }

    if (draggingWindow_) {
        Ime::ImeWindow::onMouseMove(wp, lp);
        return;
    }
    updateHover(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
}

void CandidateWindow::onMouseLeave() {
    trackingMouse_ = false;
    if (hoverSel_ != -1 || hoverPage_ != TingYu::PageButton::None) {
        hoverSel_ = -1;
        hoverPage_ = TingYu::PageButton::None;
        invalidate();
    }
}

void CandidateWindow::onMouseWheel(WPARAM wp, LPARAM) {
    const short delta = GET_WHEEL_DELTA_WPARAM(wp);
    if (delta == 0) {
        return;
    }
    if (auto* service = static_cast<Moqi::TextService*>(textService_)) {
        service->changeCandidatePage(delta > 0);
    }
}

} // namespace Moqi