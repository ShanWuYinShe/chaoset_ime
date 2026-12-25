// candidate_window_d2d.cpp：CandidateWindow 的 Direct2D 分层绘制接入（帧组装/刷新/回退）。
//
// 原生 HWND 编排与 GDI 回退在 candidate_window.cpp；纯 Direct2D/DirectWrite
// 绘制在叶子模块 candidate_d2d.cpp。本 TU 只定义 CandidateWindow 的三个成员
// 函数（可直接读私有布局结果），不 include/引用 TIP 类型。

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "candidate_d2d.hpp"
#include "candidate_window.hpp"
#include "config.hpp"
#include "winutil.hpp"

namespace chaoset::win {

void CandidateWindow::refreshWindow() {
    if (hwnd_ == nullptr || !IsWindow(hwnd_)) return;
    if (d2d_ && IsWindowVisible(hwnd_) && paintD2D()) return;
    InvalidateRect(hwnd_, nullptr, FALSE);
}

bool CandidateWindow::paintD2D() {
    if (!d2d_ || hwnd_ == nullptr || !IsWindow(hwnd_)) return false;
    ScopedPerMonitorDpi dpiGuard(physicalDpi_);
    RECT rc{};
    if (!GetClientRect(hwnd_, &rc) || rc.right <= rc.left || rc.bottom <= rc.top) return false;
    CandidateD2DFrame frame{};
    frame.width = rc.right;
    frame.height = rc.bottom;
    frame.dpi = getDpi();
    frame.dark = cachedDarkTheme();
    frame.loading = loading_;
    frame.page = comp_.page;
    frame.pageCount = comp_.pageCount;
    frame.dividerX = dividerX_;
    frame.pagerCapRect = pagerCapRect_;
    frame.loadingDotRect = loadingDotRect_;
    frame.items.reserve(items_.size());
    for (const auto& it : items_) {
        frame.items.push_back(CandidateD2DItem{it.indexStr, it.textStr, it.pillRect, it.chipRect,
                                               it.textRect, it.markW, it.fromUser,
                                               it.index == selectedIndex_});
    }
    if (d2d_->paint(hwnd_, frame)) return true;
    disableD2D();
    return false;
}

void CandidateWindow::disableD2D() {
    d2d_.reset();
    if (hwnd_ == nullptr || !IsWindow(hwnd_)) return;
    const LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if ((ex & WS_EX_LAYERED) != 0) {
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex & ~static_cast<LONG_PTR>(WS_EX_LAYERED));
        SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    if (!dwmRounded_) {
        RECT rc{};
        if (GetClientRect(hwnd_, &rc) && rc.right > 0 && rc.bottom > 0) {
            const int dpi = getDpi();
            SetWindowRgn(hwnd_, CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1,
                                                   pt(20, dpi), pt(20, dpi)), TRUE);
        }
    }
}

}  // namespace chaoset::win
