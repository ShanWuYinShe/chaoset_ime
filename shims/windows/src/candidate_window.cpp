// 候选词悬浮窗（Windows 宿主 + Slint 视觉）实现；声明与职责见 candidate_window.hpp。
//
// 视觉（键帽、蓝色预选胶囊、学习标记、双滑杆 SVG 齿轮、上下双箭头、页码、
// 浅/深配色）全部来自 shims/settings/ui/candidate.slint 生成的 C++ 组件
// CandidateWindow（shims/settings/generated/candidate.h）；Win32 侧只负责
// 弹窗生命周期、DPI/锚点定位、owner/z 序、WM_GETOBJECT/UIA、
// 鼠标命中与右键删除菜单，不再有任何 GDI 文本/图标手绘代码。

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <uiautomationcore.h>
#include <uiautomationcoreapi.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifdef CHAOSET_WIN_SLINT_CANDIDATE
#include <slint.h>
#include <slint-platform.h>
#include <candidate.h>
#endif

#include "candidate_window.hpp"
#include "candidate_layout.hpp"
#include "config.hpp"
#include "diagnostics.hpp"
#include "theme.hpp"
#include "winutil.hpp"

namespace chaoset::win {

namespace {

using UiaHostProviderFromHwndFn = HRESULT(WINAPI*)(HWND, IRawElementProviderSimple**);
using UiaReturnRawElementProviderFn = LRESULT(WINAPI*)(HWND, WPARAM, LPARAM, IRawElementProviderSimple*);
static UiaHostProviderFromHwndFn g_uiaHostProviderFromHwnd = nullptr;
static UiaReturnRawElementProviderFn g_uiaReturnRawElementProvider = nullptr;

template <typename Fn>
static Fn loadProcAddress(HMODULE mod, const char* name) {
    void* proc = reinterpret_cast<void*>(GetProcAddress(mod, name));
    return reinterpret_cast<Fn>(proc);
}

static void ensureUiaLoaded() {
    static bool tried = false;
    if (tried) return;
    tried = true;
    HMODULE mod = LoadLibraryW(L"uiautomationcore.dll");
    if (mod == nullptr) return;
    g_uiaHostProviderFromHwnd = loadProcAddress<UiaHostProviderFromHwndFn>(
        mod, "UiaHostProviderFromHwnd");
    g_uiaReturnRawElementProvider = loadProcAddress<UiaReturnRawElementProviderFn>(
        mod, "UiaReturnRawElementProvider");
}

bool sameCandidateSet(const chaoset::Comp& a, const chaoset::Comp& b) {
    if (a.page != b.page || a.pageCount != b.pageCount || a.input != b.input) return false;
    if (a.candidates.size() != b.candidates.size()) return false;
    for (std::size_t i = 0; i < a.candidates.size(); ++i) {
        if (a.candidates[i].text != b.candidates[i].text ||
            a.candidates[i].fromUser != b.candidates[i].fromUser) {
            return false;
        }
    }
    return true;
}

// Windows 候选窗使用 Slint 自带 winit 平台后端的矢量抗锯齿渲染（不覆盖平台）。
// 视觉由 candidate.slint 单一真源提供；Win32 侧保留弹出窗口/焦点/右键菜单契约。
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
void ensureSlintPlatform() {
    static bool registered = []() {
        ::slint::cbindgen_private::slint_ensure_backend();
        return true;
    }();
    (void)registered;
}

#endif
}  // namespace

volatile LONG g_liveCandidateWindows = 0;

CandidateWindow::CandidateWindow() = default;
CandidateWindow::~CandidateWindow() { destroy(); }
HWND CandidateWindow::hwnd() const { return hwnd_; }

void CandidateWindow::setOwner(HWND owner) {
    if (owner == ownerHwnd_) return;
    ownerHwnd_ = owner;
    if (hwnd_ != nullptr && IsWindow(hwnd_)) {
        SetLastError(0);
        const LONG_PTR prev = SetWindowLongPtrW(hwnd_, GWLP_HWNDPARENT,
                                                reinterpret_cast<LONG_PTR>(owner));
        if (prev == 0 && GetLastError() != 0 && diagBudget()) {
            diagPrintf(L"tsf.log", "candidate setOwner FAILED err=%lu owner=%p\n",
                       static_cast<unsigned long>(GetLastError()),
                       reinterpret_cast<void*>(owner));
        }
    }
}

void CandidateWindow::setActiveGate(bool active) { activeGate_ = active; if (!active) hide(); }

bool CandidateWindow::beginShow(HINSTANCE hinst, POINT pt, int lineH,
                                CandidateWindowHost* host, bool dark) {
    if (cachedFullscreenSuppress() && cachedFullscreenActive()) {
        hide();
        if (diagBudget()) {
            diagPrintf(L"tsf.log", "candidate suppressed (fullscreen) anchor=%ld,%ld\n",
                       static_cast<long>(pt.x), static_cast<long>(pt.y));
        }
        return false;
    }
    tip_ = host;
    targetPos_ = pt;
    targetLineHeight_ = lineH;
    lastDark_ = dark;
    ensureWindow(hinst);
    if (hwnd_ == nullptr) {
        if (diagBudget()) {
            diagPrintf(L"tsf.log", "candidate window create FAILED err=%lu anchor=%ld,%ld\n",
                       static_cast<unsigned long>(GetLastError()),
                       static_cast<long>(pt.x), static_cast<long>(pt.y));
        }
        return false;
    }
    return true;
}

void CandidateWindow::show(HINSTANCE hinst, POINT pt, int lineH, const chaoset::Comp& comp, CandidateWindowHost* host) {
    if (!activeGate_ || comp.candidates.empty()) { hide(); return; }
    const bool keepSelection = sameCandidateSet(comp_, comp);
    const bool dark = cachedDarkTheme();
    if (!loading_ && keepSelection && hwnd_ != nullptr && IsWindow(hwnd_) &&
        IsWindowVisible(hwnd_) && tip_ == host && targetPos_.x == pt.x &&
        targetPos_.y == pt.y && targetLineHeight_ == lineH && lastDark_ == dark &&
        !items_.empty()) {
        return;
    }
    loading_ = false;
    comp_ = comp;
    if (!keepSelection) selectedIndex_ = 0;
    if (!beginShow(hinst, pt, lineH, host, dark)) return;
    layoutAndPosition();
    InvalidateRect(hwnd_, nullptr, FALSE);
    if (!IsWindowVisible(hwnd_)) ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
}

void CandidateWindow::showLoading(HINSTANCE hinst, POINT pt, int lineH, CandidateWindowHost* host) {
    if (!activeGate_) { hide(); return; }
    const bool dark = cachedDarkTheme();
    if (loading_ && hwnd_ != nullptr && IsWindow(hwnd_) && IsWindowVisible(hwnd_) &&
        tip_ == host && targetPos_.x == pt.x && targetPos_.y == pt.y &&
        targetLineHeight_ == lineH && lastDark_ == dark) {
        return;
    }
    loading_ = true;
    comp_ = chaoset::Comp();
    selectedIndex_ = 0;
    if (!beginShow(hinst, pt, lineH, host, dark)) return;
    layoutAndPosition();
    InvalidateRect(hwnd_, nullptr, FALSE);
    if (!IsWindowVisible(hwnd_)) ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
}

void CandidateWindow::hide() {
    if (contextMenuTracking_) return;
    gearPressed_ = false;
    pressedItemIndex_ = -1;
    chevronPressed_ = 0;
    selectedIndex_ = 0;
    loading_ = false;
    lastRealWinW_ = 0;
    loadingDotRect_ = {};
    lastWindowRect_ = {};
    items_.clear();
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
    if (slintWindow_.has_value()) { slintWindow_.value()->set_loading(false); slintWindow_.value()->hide(); }
#endif
    if (hwnd_ != nullptr && IsWindow(hwnd_)) ShowWindow(hwnd_, SW_HIDE);
}

int CandidateWindow::selectedIndex() const {
    if (items_.empty()) return 0;
    if (selectedIndex_ < 0) return 0;
    const int last = static_cast<int>(items_.size()) - 1;
    return selectedIndex_ > last ? last : selectedIndex_;
}

int CandidateWindow::itemCount() const { return static_cast<int>(items_.size()); }

bool CandidateWindow::moveSelection(int delta) {
    if (delta == 0 || items_.empty()) return false;
    const int next = selectedIndex_ + delta;
    if (next < 0 || next >= static_cast<int>(items_.size())) return false;
    selectedIndex_ = next;
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
    if (slintWindow_.has_value()) slintWindow_.value()->set_selected_index(selectedIndex_);
#endif
    if (hwnd_ != nullptr && IsWindow(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
    return true;
}

void CandidateWindow::setSelectedIndex(int index) {
    if (items_.empty()) { selectedIndex_ = 0; return; }
    int clamped = index < 0 ? 0 : index;
    const int last = static_cast<int>(items_.size()) - 1;
    if (clamped > last) clamped = last;
    if (clamped == selectedIndex_) return;
    selectedIndex_ = clamped;
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
    if (slintWindow_.has_value()) slintWindow_.value()->set_selected_index(selectedIndex_);
#endif
    if (hwnd_ != nullptr && IsWindow(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
}

void CandidateWindow::destroy() {
    if (contextMenuTracking_) return;
    if (hwnd_ != nullptr) {
        if (!IsWindow(hwnd_) || !DestroyWindow(hwnd_)) onWindowDestroyed();
    }
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
    slintWindow_.reset();
#endif
    tip_ = nullptr;
}

void CandidateWindow::onWindowDestroyed() {
    if (hwnd_ != nullptr) {
        hwnd_ = nullptr;
        InterlockedDecrement(&g_liveCandidateWindows);
    }
    tip_ = nullptr;
}

int CandidateWindow::getDpi() const { return layoutDpi_ > 0 ? layoutDpi_ : systemDpi(); }
int CandidateWindow::pt(int v, int dpi) { return MulDiv(v, dpi, 72); }

bool CandidateWindow::isInteractiveArea() const {
    POINT pt;
    if (GetCursorPos(&pt) && hwnd_ != nullptr && IsWindow(hwnd_)) {
        ScreenToClient(hwnd_, &pt);
        for (const auto& it : items_) {
            if (PtInRect(&it.itemRect, pt)) return true;
        }
        if (PtInRect(&chevronUpRect_, pt) || PtInRect(&chevronDownRect_, pt)) return true;
        if (PtInRect(&settingsRect_, pt)) return true;
    }
    return false;
}

void CandidateWindow::ensureWindow(HINSTANCE hinst) {
    if (hwnd_ != nullptr) {
        if (IsWindow(hwnd_)) return;
        onWindowDestroyed();
    }
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
    ensureSlintPlatform();
    if (!slintWindow_.has_value()) {
        slintWindow_.emplace(SlintCandidateUi::create());
        auto* self = this;
        slintWindow_.value()->on_select_candidate([self](int i) {
            if (self->tip_ != nullptr && i >= 0 && i < self->itemCount()) {
                self->pressedItemIndex_ = i;
                self->tip_->selectCandidateByIndex(i);
            }
        });
        slintWindow_.value()->on_settings_clicked([self]() {
            if (self->tip_ != nullptr) self->tip_->showSettingsWindow();
        });
        slintWindow_.value()->on_page_up_clicked([self]() { self->flipFromSlint(false); });
        slintWindow_.value()->on_page_down_clicked([self]() { self->flipFromSlint(true); });
        slintWindow_.value()->on_dismiss([self]() { self->hide(); });
    }
#endif

    const std::wstring cls = windowClassName(L"ChaosetCandidateWndClass", hinst);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = CandidateWndProc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = cls.c_str();
    if (RegisterClassExW(&wc) == 0 && diagBudget()) {
        const DWORD err = GetLastError();
        if (err != ERROR_CLASS_ALREADY_EXISTS) {
            diagPrintf(L"tsf.log", "RegisterClassEx failed err=%lu\n",
                       static_cast<unsigned long>(err));
        }
    }
    HWND owner = ownerHwnd_;
    if (owner == nullptr || !IsWindow(owner)) owner = popupOwner();
    hwnd_ = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        cls.c_str(), L"Chaoset 候选", WS_POPUP,
        0, 0, 0, 0, owner, nullptr, hinst, nullptr
    );
    if (hwnd_ != nullptr) {
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        InterlockedIncrement(&g_liveCandidateWindows);
        dwmRounded_ = setDwmRoundedCorners(hwnd_);
    }
}

#ifdef CHAOSET_WIN_SLINT_CANDIDATE
void CandidateWindow::flipFromSlint(bool next) {
    if (tip_ == nullptr) return;
    if (tip_->isAssociatePanel()) tip_->flipAssociateFromPanel(next);
    else tip_->flipPage(next);
}

static void applySlintTheme(const slint::ComponentHandle<SlintCandidateUi>& ui, bool dark) {
    ui->global<CandidateTheme>().set_is_dark(dark);
    ui->set_dark(dark);
}
#else
void CandidateWindow::flipFromSlint(bool next) {
    if (tip_ == nullptr) return;
    if (tip_->isAssociatePanel()) tip_->flipAssociateFromPanel(next);
    else tip_->flipPage(next);
}
#endif

LRESULT CALLBACK CandidateWindow::CandidateWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    CandidateWindow* self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == associateChangedMessage()) {
        if (self != nullptr) self->onAssociateChanged();
        return 0;
    }
    switch (msg) {
        case WM_GETOBJECT:
            if (static_cast<LONG>(lParam) == UiaRootObjectId) {
                ensureUiaLoaded();
                IRawElementProviderSimple* provider = nullptr;
                if (g_uiaHostProviderFromHwnd != nullptr &&
                    g_uiaReturnRawElementProvider != nullptr &&
                    SUCCEEDED(g_uiaHostProviderFromHwnd(hwnd, &provider)) &&
                    provider != nullptr) {
                    LRESULT result = g_uiaReturnRawElementProvider(hwnd, wParam, lParam, provider);
                    provider->Release();
                    return result;
                }
            }
            break;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT:
            if (self != nullptr) { self->onPaint(hwnd); return 0; }
            break;
        case WM_LBUTTONDOWN:
            if (self != nullptr) {
                self->onLButtonDown(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (self != nullptr) {
                self->onLButtonUp(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
                return 0;
            }
            break;
        case WM_RBUTTONUP:
            if (self != nullptr) {
                self->onRButtonUp(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
                return 0;
            }
            break;
        case WM_SETCURSOR:
            if (self != nullptr && self->isInteractiveArea()) {
                SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32649)));
                return TRUE;
            }
            break;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            invalidateThemeCache();
            if (self != nullptr) InvalidateRect(hwnd, nullptr, TRUE);
            break;
        case WM_DPICHANGED:
            if (self != nullptr) {
                self->layoutAndPosition();
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            break;
        case WM_NCDESTROY:
            if (self != nullptr) self->onWindowDestroyed();
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void CandidateWindow::flipBlockMetrics(int dpi, int h, int* blockTop, int* blockH,
                                       int* upCy, int* downCy, int* pageTop) const {
    const int arrowH = pt(9, dpi);
    *blockH = arrowH * 2 + flipPageH_;
    *blockTop = (h - *blockH) / 2;
    *upCy = *blockTop + arrowH / 2;
    *pageTop = *blockTop + arrowH;
    *downCy = *blockTop + arrowH + flipPageH_ + arrowH / 2;
}

void CandidateWindow::layoutAndPosition() {
    const int dpi = dpiForPoint(targetPos_);
    layoutDpi_ = dpi;
    const bool dark = cachedDarkTheme();

    // 由 candidate.slint 计算自然尺寸（Slint 逻辑像素 → Win32 物理像素）。
    items_.clear();
    std::vector<bool> learned;
    if (!loading_) {
        learned.reserve(comp_.candidates.size());
        for (std::size_t i = 0; i < comp_.candidates.size(); ++i) {
            learned.push_back(comp_.candidates[i].fromUser);
            ItemPos pos;
            pos.index = static_cast<int>(i);
            items_.push_back(std::move(pos));
        }
    }
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
    std::vector<slint::SharedString> texts;
    if (!loading_) {
        texts.reserve(comp_.candidates.size());
        for (std::size_t i = 0; i < comp_.candidates.size(); ++i) {
            texts.emplace_back(comp_.candidates[i].text);
        }
    }
    if (slintWindow_.has_value()) {
        applySlintTheme(slintWindow_.value(), dark);
        slintWindow_.value()->set_candidates(
            std::make_shared<slint::VectorModel<slint::SharedString>>(std::move(texts)));
        slintWindow_.value()->set_learned(std::make_shared<slint::VectorModel<bool>>(std::move(learned)));
        slintWindow_.value()->set_page(loading_ ? 0 : comp_.page);
        slintWindow_.value()->set_page_count(loading_ ? 0 : comp_.pageCount);
        slintWindow_.value()->set_selected_index(loading_ ? 0 : selectedIndex_);
        slintWindow_.value()->set_loading(loading_);
    }
    const float naturalW = slintWindow_.has_value() ? slintWindow_.value()->get_natural_width() : 0.0f;
    const float naturalH = slintWindow_.has_value() ? slintWindow_.value()->get_natural_height() : 0.0f;
#else
    (void)dark; (void)learned;
    const float naturalW = 0.0f;
    const float naturalH = 0.0f;
#endif
    // Slint 1pt = 96/72 逻辑像素；再按当前 DPI 换算为物理像素。
    const int logicalToPhys = MulDiv(72, dpi, 96);
    int winW = (std::max)(pt(92, dpi), static_cast<int>(naturalW * logicalToPhys + 0.5f));
    int winH = (std::max)(pt(20, dpi), static_cast<int>(naturalH * logicalToPhys + 0.5f));
    winW = (std::min)(winW, pt(720, dpi));

    const int pad = pt(8, dpi);
    constexpr int kMaxWidthPt = 720;
    constexpr int kMaxContentPt = kMaxWidthPt - 8 * 2 - 40 - 28 - 2 * 2 - 2;  // 630pt
    constexpr int kMaxRows = 3;
    const int chevronBoxW = pt(40, dpi);
    const int gearBoxW = pt(28, dpi);
    HDC measureDC = GetDC(hwnd_);
    HFONT fontNormal = CreateFontW(-MulDiv(15, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    HGDIOBJ oldMeasureFont = SelectObject(measureDC, fontNormal);
    TEXTMETRICW tmText{};
    GetTextMetricsW(measureDC, &tmText);
    SelectObject(measureDC, oldMeasureFont);
    DeleteObject(fontNormal);
    ReleaseDC(hwnd_, measureDC);
    const int textH = std::max(static_cast<int>(tmText.tmHeight), pt(21, dpi));
    settingsRect_ = RECT{winW - chevronBoxW - gearBoxW, 0, winW - chevronBoxW, winH};
    dividerX_ = settingsRect_.left + pt(2, dpi);
    loadingDotRect_ = RECT{pad + pt(10, dpi), pad, pad + pt(10, dpi) + pt(24, dpi), pad + textH};

    int pageH = 0;
    if (comp_.pageCount > 0) pageH = pt(16, dpi);
    if (loading_) pageH = 0;
    flipPageH_ = pageH;
    int blockTop = 0, blockH = 0, upCy = 0, downCy = 0, pageTop = 0;
    flipBlockMetrics(dpi, winH, &blockTop, &blockH, &upCy, &downCy, &pageTop);
    chevronUpRect_ = {};
    chevronDownRect_ = {};
    if (!loading_ && comp_.pageCount > 1) {
        const int flipZoneX = dividerX_ + gearBoxW;
        const int halfH = blockH / 2;
        if (comp_.page > 0) chevronUpRect_ = RECT{flipZoneX, blockTop, winW, blockTop + halfH};
        if (comp_.page + 1 < comp_.pageCount) {
            chevronDownRect_ = RECT{flipZoneX, blockTop + halfH, winW, blockTop + blockH};
        }
    }

    // 鼠标命中矩形（与 candidate.slint 的 HorizontalLayout 同口径）。
    if (!loading_) {
        const int firstPadLeft = pt(10, dpi);
        const int itemPadX = pt(8, dpi);
        const int gap = pt(12, dpi);
        const int lineSpacing = pt(4, dpi);
        const int maxContent = pt(kMaxContentPt, dpi);
        int x = pad;
        int y = pad;
        int rowW = 0;
        int row = 0;
        for (std::size_t i = 0; i < items_.size(); ++i) {
            const auto& cand = comp_.candidates[i];
            const int padX = (i == 0) ? firstPadLeft : itemPadX;
            const std::wstring idxStr = std::to_wstring(i + 1);
            HFONT idxFont = CreateFontW(-MulDiv(11, dpi, 72), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
            HFONT textFont = CreateFontW(-MulDiv(15, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
            HDC dc = GetDC(hwnd_);
            HGDIOBJ old = SelectObject(dc, idxFont);
            SIZE idxSz{};
            GetTextExtentPoint32W(dc, idxStr.c_str(), static_cast<int>(idxStr.size()), &idxSz);
            SelectObject(dc, textFont);
            const std::wstring wtext = toWide(cand.text);
            SIZE txtSz{};
            GetTextExtentPoint32W(dc, wtext.c_str(), static_cast<int>(wtext.size()), &txtSz);
            SelectObject(dc, old);
            ReleaseDC(hwnd_, dc);
            DeleteObject(idxFont);
            DeleteObject(textFont);
            const int chipW = idxSz.cx + pt(8, dpi);
            const int chipTextGap = (std::max)(pt(3, dpi), static_cast<int>(idxSz.cx * 45 / 100));
            const int markW = cand.fromUser ? pt(8, dpi) : 0;
            const int boxW = padX * 2 + chipW + chipTextGap + txtSz.cx + markW;
            const int add = (rowW == 0 ? 0 : gap) + boxW;
            if (rowW > 0 && rowW + add > maxContent) {
                y += textH + lineSpacing;
                rowW = 0;
                ++row;
            }
            const int startX = pad + rowW + (rowW == 0 ? 0 : gap);
            items_[i].itemRect = RECT{startX, y, startX + boxW, y + textH};
            items_[i].pillRect = RECT{startX - pt(2, dpi), y - pt(2, dpi),
                                      startX + boxW + pt(2, dpi), y + textH + pt(2, dpi)};
            rowW += add;
            if (row >= kMaxRows - 1) break;  // candidate.slint 最多展示 3 行
        }
    }

    // 定位：与 macOS candidateOrigin 同语义（光标行下方 6pt，放不下则上方，最后工作区钳制）。
    POINT anchor = targetPos_;
    int lineH = targetLineHeight_ > 0 ? targetLineHeight_ : pt(20, dpi);
    const int caretGap = pt(6, dpi);
    const int edgeGap = pt(4, dpi);
    int winX = anchor.x;
    int winY = anchor.y + caretGap;
    HMONITOR hMon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        RECT work = mi.rcWork;
        if (winX + winW > work.right) winX = work.right - winW - edgeGap;
        if (winX < work.left) winX = work.left + edgeGap;
        const int spaceBelow = work.bottom - (anchor.y + caretGap);
        const int spaceAbove = anchor.y - work.top;
        if (winH > spaceBelow && spaceAbove > spaceBelow) {
            winY = anchor.y - lineH - winH - caretGap;
        }
        if (winY + winH > work.bottom) winY = work.bottom - winH - edgeGap;
        if (winY < work.top) winY = work.top + edgeGap;
    }

    const RECT nextRc{winX, winY, winX + winW, winY + winH};
    const bool wasVisible = IsWindowVisible(hwnd_) != FALSE;
    const bool sizeChanged = (nextRc.right - nextRc.left) != (lastWindowRect_.right - lastWindowRect_.left) ||
                             (nextRc.bottom - nextRc.top) != (lastWindowRect_.bottom - lastWindowRect_.top);
    const bool posChanged = !wasVisible || nextRc.left != lastWindowRect_.left ||
                            nextRc.top != lastWindowRect_.top || sizeChanged;
    if (!dwmRounded_ && (!wasVisible || sizeChanged)) {
        SetWindowRgn(hwnd_, CreateRoundRectRgn(0, 0, winW + 1, winH + 1, pt(20, dpi), pt(20, dpi)), TRUE);
    }
    if (posChanged) {
        SetWindowPos(hwnd_, HWND_TOPMOST, winX, winY, winW, winH,
                     SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    }
    // 同步 Slint 原生层内容尺寸与锚点位置；Win32 弹窗仍承载 TOPMOST/owner/z 序。
#ifdef CHAOSET_WIN_SLINT_CANDIDATE
    if (slintWindow_.has_value()) {
        slintWindow_.value()->set_panel_width(winW * 72.0f / dpi);
        slintWindow_.value()->set_panel_height(winH * 72.0f / dpi);
        slintWindow_.value()->window().set_position(slint::LogicalPosition({winX * 72.0f / dpi, winY * 72.0f / dpi}));
        slintWindow_.value()->show();
    }
#endif
    lastWindowRect_ = nextRc;
}

void CandidateWindow::onPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    BeginPaint(hwnd, &ps);
    EndPaint(hwnd, &ps);
}

void CandidateWindow::onLButtonDown(int x, int y) {
    const POINT pt{x, y};
    gearPressed_ = false;
    pressedItemIndex_ = -1;
    chevronPressed_ = 0;
    if (PtInRect(&settingsRect_, pt)) { gearPressed_ = true; return; }
    if (loading_) return;
    for (const auto& it : items_) {
        if (PtInRect(&it.itemRect, pt)) { pressedItemIndex_ = it.index; return; }
    }
    if (PtInRect(&chevronUpRect_, pt)) chevronPressed_ = -1;
    else if (PtInRect(&chevronDownRect_, pt)) chevronPressed_ = 1;
}

void CandidateWindow::onLButtonUp(int x, int y) {
    const POINT pt{x, y};
    const bool wasGear = gearPressed_;
    const int wasItem = pressedItemIndex_;
    const int wasChevron = chevronPressed_;
    gearPressed_ = false;
    pressedItemIndex_ = -1;
    chevronPressed_ = 0;
    if (tip_ == nullptr) { hide(); return; }
    if (wasGear) {
        if (PtInRect(&settingsRect_, pt)) tip_->showSettingsWindow();
        return;
    }
    if (loading_) return;
    if (wasItem >= 0) {
        for (const auto& it : items_) {
            if (it.index == wasItem && it.index == selectedIndex_ && PtInRect(&it.itemRect, pt)) {
                tip_->selectCandidateByIndex(it.index);
                break;
            }
        }
        return;
    }
    if (wasChevron != 0) {
        const RECT& rc = wasChevron > 0 ? chevronDownRect_ : chevronUpRect_;
        if (PtInRect(&rc, pt)) {
            // 联想与组词共用候选窗，按当前数据源翻页（与旧 onLButtonUp 同语义）。
            if (tip_->isAssociatePanel()) {
                tip_->flipAssociateFromPanel(wasChevron > 0);
            } else {
                tip_->flipPage(wasChevron > 0);
            }
        }
        return;  // 翻页命中后不得落到空白区 hide()（否则刚翻出的候选窗被收起）。
    }
    hide();
}

void CandidateWindow::onRButtonUp(int x, int y) {
    CandidateWindowHost* host = tip_;
    if (host == nullptr) return;
    POINT pt{x, y};
    const int index = [&]() {
        for (const auto& it : items_) {
            if (PtInRect(&it.itemRect, pt)) return it.index;
        }
        return -1;
    }();
    if (index < 0) return;
    POINT screen{pt.x, pt.y};
    ClientToScreen(hwnd_, &screen);
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) return;
    AppendMenuW(menu, MF_STRING, 1, L"删除该词");
    HWND owner = host->menuOwnerWindow();
    if (owner == nullptr) {
        DestroyMenu(menu);
        if (diagBudget()) diagPrintf(L"tsf.log", "candidate menu skipped: no host owner\n");
        return;
    }
    contextMenuTracking_ = true;
    host->setContextMenuTracking(true);
    SetForegroundWindow(owner);
    const UINT cmd = TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN,
        screen.x, screen.y, 0, owner, nullptr);
    DestroyMenu(menu);
    PostMessageW(owner, WM_NULL, 0, 0);
    contextMenuTracking_ = false;
    host->setContextMenuTracking(false);
    if (cmd != 1) return;
    if (host != tip_ || !IsWindow(hwnd_) || index < 0 ||
        index >= static_cast<int>(items_.size())) {
        if (diagBudget()) diagPrintf(L"tsf.log", "candidate menu stale after close: skip delete\n");
        return;
    }
    host->deleteCandidateByIndex(index);
}

void CandidateWindow::onAssociateChanged() {
    invalidateAssociateCache();
    if (cachedAssociate()) return;
    if (tip_ != nullptr) tip_->clearAssociateFromSettings();
}

}  // namespace chaoset::win
