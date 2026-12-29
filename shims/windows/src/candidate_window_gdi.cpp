// candidate_window_gdi.cpp：Windows 候选窗 GDI 回退绘制（D2D 初始化/运行失败时使用）。
//
// 从 candidate_window.cpp 按职责拆出：原生 HWND 编排/命中/DPI 仍在 candidate_window.cpp，
// Direct2D 分层主路径在 candidate_d2d.cpp；本模块只负责 GDI onPaint 完整重绘（圆角面板、
// 键帽与学习星、分页胶囊与双滑杆）以及圆头几何笔辅助。不创建窗口、不接管焦点。

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <string>

#include "candidate_window.hpp"
#include "config.hpp"
#include "theme.hpp"
#include "winutil.hpp"

namespace chaoset::win {

// 圆头几何笔（齿轮辐条用）。ExtCreatePen 的 plbrush 是必填的
// LOGBRUSH*：gdi32 在用户态先读 lbStyle/lbColor 再进内核
// （ReactOS win32ss/gdi/gdi32/objects/brush.c 同构），传 nullptr 就是
// 空指针解引用。TSF DLL 在宿主进程内，这里崩 = 宿主程序直接退出。
// 2026-10-29 Windows 候选窗每次打字只画出空框后进程崩溃的根因。
// 笔创建失败时退回普通实心笔：样式可以差一点，空句柄绝不能 SelectObject。
HPEN createRoundCapPen(int width, COLORREF color) {
    LOGBRUSH lb{};
    lb.lbStyle = BS_SOLID;
    lb.lbColor = color;
    lb.lbHatch = 0;
    const DWORD w = static_cast<DWORD>(width > 0 ? width : 1);
    HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_ENDCAP_ROUND | PS_JOIN_ROUND, w, &lb, 0, nullptr);
    if (pen == nullptr) {
        pen = CreatePen(PS_SOLID, static_cast<int>(w), color);
    }
    return pen;
}

void CandidateWindow::onPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    ScopedPerMonitorDpi dpiGuard(physicalDpi_);
    RECT clientRc;
    GetClientRect(hwnd, &clientRc);
    int w = clientRc.right - clientRc.left;
    int h = clientRc.bottom - clientRc.top;
    if (w <= 0 || h <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }
    if (d2d_ && paintD2D()) {
        EndPaint(hwnd, &ps);
        return;
    }
    // D2D 未初始化或 paintD2D() 失败（失败路径已调用 disableD2D() 收回阴影留白并重排），
    // 直接落入 GDI 绘制主体；重新读客户端尺寸，避免用重排前的旧 w/h 创建拉伸的位图。
    GetClientRect(hwnd, &clientRc);
    w = clientRc.right - clientRc.left;
    h = clientRc.bottom - clientRc.top;
    if (w <= 0 || h <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }
    ++g_gdiPaintCount;

    int dpi = getDpi();
    const bool dark = cachedDarkTheme();  // TTL 缓存：不再每帧 RegOpenKey（审计 T10）
    CandidateColors theme = CandidateColors::get(dark);

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    // 面板背景圆角与 1pt 细边框（pt 化，见 strokePx）
    HBRUSH bgBrush = CreateSolidBrush(theme.panelBg);
    HPEN borderPen = CreatePen(PS_SOLID, strokePx(dpi), theme.panelBorder);
    HGDIOBJ oldBrush = SelectObject(memDC, bgBrush);
    HGDIOBJ oldPen = SelectObject(memDC, borderPen);
    RoundRect(memDC, 0, 0, w, h, pt(20, dpi), pt(20, dpi));

    SetBkMode(memDC, TRANSPARENT);

    int fontH = -MulDiv(15, dpi, 72);
    int idxFontH = -MulDiv(11, dpi, 72);
    HFONT fontNormal = CreateFontW(fontH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    HFONT fontIndex = CreateFontW(idxFontH, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    HGDIOBJ oldFont = SelectObject(memDC, fontNormal);
    HFONT fontMark = CreateFontW(-MulDiv(11, dpi, 72), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

    if (loading_) {
        SetTextColor(memDC, theme.pageColor);
        SelectObject(memDC, fontNormal);
        DrawTextW(memDC, L"...", 3, const_cast<RECT*>(&loadingDotRect_),
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        // 未选中悬停候选：极淡品牌蓝/白软底（与 D2D、macOS 同 alpha 0.08 的预混色）。
        if (hoverItemIndex_ >= 0 && hoverItemIndex_ != selectedIndex_) {
            for (const auto& item : items_) {
                if (item.index != hoverItemIndex_) continue;
                HBRUSH hoverBrush = CreateSolidBrush(theme.hoverBg());
                HGDIOBJ prevHoverBrush = SelectObject(memDC, hoverBrush);
                HGDIOBJ prevHoverPen = SelectObject(memDC, GetStockObject(NULL_PEN));
                RoundRect(memDC, item.pillRect.left, item.pillRect.top,
                          item.pillRect.right, item.pillRect.bottom, pt(16, dpi), pt(16, dpi));
                SelectObject(memDC, prevHoverBrush);
                SelectObject(memDC, prevHoverPen);
                DeleteObject(hoverBrush);
                break;
            }
        }
        // 先画页内预选蓝胶囊，再统一画每项键帽/文本/学习标记（避免重复代码块）。
        for (const auto& item : items_) {
            if (item.index != selectedIndex_) continue;
            HBRUSH pillBrush = CreateSolidBrush(theme.highlightBg);
            HGDIOBJ prevBrush = SelectObject(memDC, pillBrush);
            HGDIOBJ prevPen = SelectObject(memDC, GetStockObject(NULL_PEN));
            RoundRect(memDC, item.pillRect.left, item.pillRect.top,
                      item.pillRect.right, item.pillRect.bottom, pt(16, dpi), pt(16, dpi));
            SelectObject(memDC, prevBrush);
            SelectObject(memDC, prevPen);
            DeleteObject(pillBrush);
        }
        for (const auto& item : items_) {
            const bool sel = (item.index == selectedIndex_);
            HBRUSH chipBrush = CreateSolidBrush(sel ? theme.highlightChipBg : theme.chipBg);
            HPEN chipPen = sel ? nullptr : CreatePen(PS_SOLID, strokePx(dpi), theme.chipBorder);
            HGDIOBJ prevBrush = SelectObject(memDC, chipBrush);
            HGDIOBJ prevPen = SelectObject(memDC, chipPen != nullptr ? static_cast<HGDIOBJ>(chipPen)
                                                                     : GetStockObject(NULL_PEN));
            RoundRect(memDC, item.chipRect.left, item.chipRect.top,
                      item.chipRect.right, item.chipRect.bottom, pt(8, dpi), pt(8, dpi));
            SelectObject(memDC, prevBrush);
            SelectObject(memDC, prevPen);
            DeleteObject(chipBrush);
            if (chipPen != nullptr) DeleteObject(chipPen);

            // 选中项：白键帽 + 品牌蓝数字（蓝底上对比度 5.1:1）；未选中：chipDigit。
            SetTextColor(memDC, sel ? theme.highlightBg : theme.chipDigit);
            SelectObject(memDC, fontIndex);
            DrawTextW(memDC, item.indexStr.c_str(), -1, const_cast<RECT*>(&item.chipRect),
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SetTextColor(memDC, sel ? theme.highlightText : theme.text);
            SelectObject(memDC, fontNormal);
            DrawTextW(memDC, item.textStr.c_str(), -1, const_cast<RECT*>(&item.textRect),
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            if (item.fromUser) {
                // 学习标记：用 11pt 中字重画在文字右上侧（贴近 mac SF 上标星号的观感，不抢正文）；
                // 未选中用学习绿；选中项在蓝底上改用白色保证对比度。
                SetTextColor(memDC, sel ? theme.highlightText : theme.userMark);
                SelectObject(memDC, fontMark);
                const int markTop = item.textRect.top + pt(1, dpi);
                RECT markRc{item.textRect.right, markTop,
                            item.textRect.right + item.markW, markTop + pt(13, dpi)};
                DrawTextW(memDC, L"*", 1, &markRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(memDC, fontNormal);
            }
        }
    }

    // 右侧控制区（与 mac CandidatePanelView、Slint 预览同一几何契约）：
    // 细分割线 + 横向分页胶囊（多页时 ‹ 3/12 ›）+ 固定最右的双滑杆设置图标。
    // 单页只画分割线与设置图标，不再显示 1/1 和置灰箭头。
    const int textH = pt(21, dpi);
    const int divH = textH * 55 / 100;
    const int divY = (h - divH) / 2;
    HPEN divPen = CreatePen(PS_SOLID, strokePx(dpi), theme.divider);
    HGDIOBJ prevPen = divPen != nullptr ? SelectObject(memDC, divPen) : nullptr;
    MoveToEx(memDC, dividerX_, divY, nullptr);
    LineTo(memDC, dividerX_, divY + divH);
    if (prevPen != nullptr) SelectObject(memDC, prevPen);
    if (divPen != nullptr) DeleteObject(divPen);

    const bool hasNext = comp_.page + 1 < comp_.pageCount;
    const bool hasPrev = comp_.page > 0;
    if (!loading_ && comp_.pageCount > 1 && pagerCapRect_.right > pagerCapRect_.left) {
        const COLORREF capBg = theme.pagerCapBg();
        HBRUSH capBrush = CreateSolidBrush(capBg);
        HPEN capPen = CreatePen(PS_SOLID, strokePx(dpi), theme.capBorder());
        HGDIOBJ oldB = SelectObject(memDC, capBrush);
        HGDIOBJ oldP = SelectObject(memDC, capPen);
        const int rad = pt(16, dpi);  // 8pt 圆角半径 → RoundRect 直径 16pt
        RoundRect(memDC, pagerCapRect_.left, pagerCapRect_.top,
                  pagerCapRect_.right, pagerCapRect_.bottom, rad, rad);
        SelectObject(memDC, oldB);
        SelectObject(memDC, oldP);
        DeleteObject(capBrush);
        DeleteObject(capPen);

        // 可用翻页方向 hover：对应半胶囊铺淡色软底（同 D2D/macOS）。
        if (hoverChevron_ != 0) {
            const int midX = (pagerCapRect_.left + pagerCapRect_.right) / 2;
            RECT hr = pagerCapRect_;
            if (hoverChevron_ < 0) {
                hr.right = midX - pt(1, dpi);
            } else {
                hr.left = midX + pt(1, dpi);
            }
            InflateRect(&hr, -pt(2, dpi), -pt(2, dpi));
            HBRUSH hoverBrush = CreateSolidBrush(theme.hoverBg());
            HGDIOBJ oldHB = SelectObject(memDC, hoverBrush);
            HGDIOBJ oldHP = SelectObject(memDC, GetStockObject(NULL_PEN));
            RoundRect(memDC, hr.left, hr.top, hr.right, hr.bottom, pt(12, dpi), pt(12, dpi));
            SelectObject(memDC, oldHB);
            SelectObject(memDC, oldHP);
            DeleteObject(hoverBrush);
        }

        const int capCy = (pagerCapRect_.top + pagerCapRect_.bottom) / 2;
        const int leftX = pagerCapRect_.left + pt(13, dpi);
        const int rightX = pagerCapRect_.right - pt(13, dpi);
        const COLORREF dimColor = CandidateColors::fadeToward(theme.chevron, capBg, 64);
        const int arm = pt(3, dpi);
        const int chevDx = pt(2, dpi);
        int chevPenW = (pt(3, dpi) + 1) / 2;
        if (chevPenW < 1) chevPenW = 1;
        auto drawHorizontalChevron = [&](int cx, bool rightDir, COLORREF color) {
            HPEN pen = createRoundCapPen(chevPenW, color);
            if (pen == nullptr) return;
            HGDIOBJ saved = SelectObject(memDC, pen);
            POINT pts[3];
            if (rightDir) {
                pts[0] = POINT{cx - chevDx, capCy - arm};
                pts[1] = POINT{cx + chevDx, capCy};
                pts[2] = POINT{cx - chevDx, capCy + arm};
            } else {
                pts[0] = POINT{cx + chevDx, capCy - arm};
                pts[1] = POINT{cx - chevDx, capCy};
                pts[2] = POINT{cx + chevDx, capCy + arm};
            }
            Polyline(memDC, pts, 3);  // 一次画折线，圆角连接处无接缝
            SelectObject(memDC, saved);
            DeleteObject(pen);
        };
        drawHorizontalChevron(leftX, false, hasPrev ? theme.chevron : dimColor);
        drawHorizontalChevron(rightX, true, hasNext ? theme.chevron : dimColor);

        const std::wstring pageStr = std::to_wstring(comp_.page + 1) + L"/" + std::to_wstring(comp_.pageCount);
        RECT pageRc{pagerCapRect_.left + pt(22, dpi), pagerCapRect_.top,
                    pagerCapRect_.right - pt(22, dpi), pagerCapRect_.bottom};
        SetTextColor(memDC, theme.text);
        HFONT pageFont = CreateFontW(-MulDiv(21, dpi, 144), 0, 0, 0, 600, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        HGDIOBJ prevFontObj = pageFont != nullptr ? SelectObject(memDC, pageFont) : nullptr;
        DrawTextW(memDC, pageStr.c_str(), -1, &pageRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (prevFontObj != nullptr) SelectObject(memDC, prevFontObj);
        if (pageFont != nullptr) DeleteObject(pageFont);
    }

    // 设置入口：双滑杆矢量（settingsRect_ 槽位内居中，始终位于面板最右）。
    {
        const COLORREF gearColor = theme.pageColor;
        if (hoverGear_) {
            RECT gr = settingsRect_;
            InflateRect(&gr, -pt(2, dpi), -pt(6, dpi));
            HBRUSH hoverBrush = CreateSolidBrush(theme.hoverBg());
            HGDIOBJ oldHB = SelectObject(memDC, hoverBrush);
            HGDIOBJ oldHP = SelectObject(memDC, GetStockObject(NULL_PEN));
            RoundRect(memDC, gr.left, gr.top, gr.right, gr.bottom, pt(12, dpi), pt(12, dpi));
            SelectObject(memDC, oldHB);
            SelectObject(memDC, oldHP);
            DeleteObject(hoverBrush);
        }
        const double u = dpi / 72.0;
        const double cx = settingsRect_.left + (settingsRect_.right - settingsRect_.left) / 2.0;
        const double cy = h / 2.0;
        const double halfW = 6.0 * u;
        const double railY = 3.0 * u;
        const double knobR = 2.2 * u;
        const double knobShift = 1.5 * u;
        HPEN railPen = createRoundCapPen(static_cast<int>(1.6 * u + 0.5), gearColor);
        if (railPen != nullptr) {
            HGDIOBJ savedBrush = SelectObject(memDC, static_cast<HBRUSH>(GetStockObject(NULL_BRUSH)));
            HGDIOBJ savedPen = SelectObject(memDC, railPen);
            auto sx = [](double v) { return static_cast<int>(v + 0.5); };
            MoveToEx(memDC, sx(cx - halfW), sx(cy - railY), nullptr);
            LineTo(memDC, sx(cx + knobShift - knobR), sx(cy - railY));
            MoveToEx(memDC, sx(cx + knobShift + knobR), sx(cy - railY), nullptr);
            LineTo(memDC, sx(cx + halfW), sx(cy - railY));
            MoveToEx(memDC, sx(cx - halfW), sx(cy + railY), nullptr);
            LineTo(memDC, sx(cx - knobShift - knobR), sx(cy + railY));
            MoveToEx(memDC, sx(cx - knobShift + knobR), sx(cy + railY), nullptr);
            LineTo(memDC, sx(cx + halfW), sx(cy + railY));
            for (int i = 0; i < 2; ++i) {
                const double kcy = i == 0 ? cy - railY : cy + railY;
                const double kcx = i == 0 ? cx + knobShift : cx - knobShift;
                Ellipse(memDC, sx(kcx - knobR), sx(kcy - knobR),
                        sx(kcx + knobR), sx(kcy + knobR));
            }
            SelectObject(memDC, savedBrush);
            SelectObject(memDC, savedPen);
            DeleteObject(railPen);
        }
    }

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldFont);
    DeleteObject(fontNormal);
    DeleteObject(fontIndex);
    DeleteObject(fontMark);
    SelectObject(memDC, oldBrush);
    DeleteObject(bgBrush);
    SelectObject(memDC, oldPen);
    DeleteObject(borderPen);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);

    EndPaint(hwnd, &ps);
}

}  // namespace chaoset::win
