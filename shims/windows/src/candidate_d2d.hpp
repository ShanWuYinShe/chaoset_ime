// candidate_d2d.hpp：Windows 候选窗 Direct2D + DirectWrite 绘制后端。
//
// 原生 HWND、owner/z 序、焦点、鼠标命中与 UIA 契约仍由 CandidateWindow 持有；
// 本模块只负责把一帧画面画到 32 位预乘 ARGB 位图并以 UpdateLayeredWindow
// 呈现，消除旧 GDI 几何/圆角锯齿。D2D/DWrite 动态加载且失败时返回 false，
// 由 CandidateWindow 回退现有 GDI 路径（不留下空窗）。

#ifndef CHAOSET_WIN_CANDIDATE_D2D_HPP_
#define CHAOSET_WIN_CANDIDATE_D2D_HPP_

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

namespace chaoset::win {

struct CandidateD2DItem {
    std::wstring indexStr;
    std::wstring textStr;
    RECT pillRect{};
    RECT chipRect{};
    RECT textRect{};
    int markW = 0;
    bool fromUser = false;
    bool selected = false;
};

struct CandidateD2DFrame {
    int width = 0;       // 分层窗口位图总宽（含柔和阴影留白）
    int height = 0;      // 分层窗口位图总高（含柔和阴影留白）
    int panelWidth = 0;  // 视觉面板宽（不含阴影留白）；<=0 时退回 width
    int panelHeight = 0; // 视觉面板高（不含阴影留白）；<=0 时退回 height
    int originX = 0;     // 视觉面板在分层位图中的 X 偏移（等于左侧阴影留白）
    int originY = 0;     // 视觉面板在分层位图中的 Y 偏移（等于上侧阴影留白）
    int dpi = 96;
    bool dark = false;
    bool loading = false;
    int page = 0;
    int pageCount = 0;
    int dividerX = 0;
    // 鼠标 hover 状态（仅窗口内 WM_MOUSEMOVE/TrackMouseEvent 跟踪，无全局钩子）。
    int hoverItemIndex = -1;  // 悬停候选（当前页切片内序号；-1 = 无）
    int hoverChevron = 0;     // -1 上一页 / +1 下一页 / 0 = 无
    bool hoverGear = false;   // 悬停设置滑杆
    RECT pagerCapRect{};
    RECT settingsRect{};  // 设置滑杆槽位（钉在视觉面板最右；绘制与鼠标命中共用）
    RECT loadingDotRect{};
    std::vector<CandidateD2DItem> items;
};

class CandidateD2DPainter {
public:
    CandidateD2DPainter();
    ~CandidateD2DPainter();

    CandidateD2DPainter(const CandidateD2DPainter&) = delete;
    CandidateD2DPainter& operator=(const CandidateD2DPainter&) = delete;

    // 动态加载 d2d1/dwrite 并建立 Factory / RenderTarget / 文本格式。
    bool initialize();

    // 画一帧并 UpdateLayeredWindow；失败返回 false（调用方回退 GDI）。
    bool paint(HWND hwnd, const CandidateD2DFrame& frame);

    void release();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace chaoset::win

#endif  // CHAOSET_WIN_CANDIDATE_D2D_HPP_
