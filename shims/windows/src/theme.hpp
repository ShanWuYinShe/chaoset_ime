// 候选窗配色/主题判定（与 macOS CandidateTheme.swift 视觉契约）。
//
// 叶子模块（docs/architecture.md §3.1）：不得 include/引用 TIP TU（tip.hpp /
// tip_*.cpp）的类型。CandidateColors 的字段/色值由
// tools/checkuiparity「候选窗几何 / 候选窗配色」静态断言锁定。实现见 theme.cpp。

#ifndef CHAOSET_WIN_THEME_HPP_
#define CHAOSET_WIN_THEME_HPP_

#include <windows.h>

namespace chaoset::win {

// ---- 候选窗主题配色：与 macOS CandidateTheme.swift 逐值对齐（2026-12 视觉升级） ----

struct CandidateColors {
    COLORREF panelBg;
    COLORREF panelBorder;
    COLORREF text;
    COLORREF highlightBg;
    COLORREF highlightText;
    COLORREF chipBg;
    COLORREF chipBorder;
    COLORREF chipDigit;
    COLORREF highlightChipBg;
    COLORREF pageColor;
    COLORREF divider;
    COLORREF chevron;
    COLORREF userMark;  // 学习标记 *（用户数据加权候选）

    // 半透明色在 GDI 里必须预先混合成不透明 RGB（GDI 没有逐字形 alpha）。
    // macOS CandidateTheme 用带 alpha 的 NSColor 实时混合，Windows 侧把
    // 「有效色」固化成常量——公式与最终值必须与 mac 一致：
    //   有效色 = round(bg*(1-a) + fg*a)，bg 为该色实际叠加的面板/键帽底色。
    // 浅色 = 设置中心 cardBg 白 #FFFFFF（mac alpha FA）；深色 = 深海军蓝 #1A2740。
    // 品牌蓝两版统一 #0066EB（白字对比 5.1:1）；选中键帽为不透明白 + 品牌蓝数字。
    static CandidateColors get(bool dark) {
        if (dark) {
            return {
                RGB(26, 39, 64),       // panelBg #1A2740（mac 为 F5 alpha）
                RGB(58, 69, 91),       // panelBorder：白 #24 alpha 叠加 panelBg → #3A455B
                RGB(242, 246, 252),    // text #F2F6FC
                RGB(0, 102, 235),      // highlightBg #0066EB
                RGB(255, 255, 255),    // highlightText #FFFFFF
                RGB(34, 51, 83),       // chipBg #223353
                RGB(76, 86, 106),      // chipBorder：白 #38 alpha 叠加 panelBg #1A2740 → #4C566A
                RGB(182, 199, 226),    // chipDigit #B6C7E2（比正文弱一档的键帽数字）
                RGB(255, 255, 255),    // highlightChipBg #FFFFFF（不透明白键帽）
                RGB(147, 169, 199),    // pageColor：#9AB0CE alpha F0 叠加 chipBg → #93A9C7
                RGB(53, 64, 86),       // divider：白 #1E alpha 叠加 panelBg → #354056
                RGB(121, 139, 168),    // chevron：#8EA2C0 alpha D0 叠加 panelBg → #798BA8
                RGB(48, 209, 88)       // userMark #30D158（学习标记绿）
            };
        }
        return {
            RGB(255, 255, 255),        // panelBg #FFFFFF（mac 为 FA alpha）
            RGB(229, 229, 229),        // panelBorder：黑 #1A alpha 叠加白底 → #E5E5E5
            RGB(29, 29, 31),           // text #1D1D1F
            RGB(0, 102, 235),          // highlightBg #0066EB（白字对比 5.1:1）
            RGB(255, 255, 255),        // highlightText #FFFFFF
            RGB(242, 245, 250),        // chipBg #F2F5FA（清透冷白键帽底，与纯白面板拉开层次）
            RGB(209, 209, 209),        // chipBorder：黑 #2E alpha 叠加白面板 → #D1D1D1
            RGB(58, 74, 99),           // chipDigit #3A4A63（比正文柔和一档）
            RGB(255, 255, 255),        // highlightChipBg #FFFFFF（不透明白键帽）
            RGB(108, 108, 111),        // pageColor：#636366 alpha F0 叠加白 → #6C6C6F
            RGB(237, 237, 237),        // divider：黑 #12 alpha 叠加白底 → #EDEDED
            RGB(132, 132, 137),        // chevron：#7C7C82 alpha F0 叠加白 → #848489
            RGB(36, 138, 61)           // userMark #248A3D（白底 4.4:1 学习绿）
        };
    }

    // 分页胶囊描边（macOS/D2D/Slint 用 alpha 原色：浅黑 0F / 深白 1A；GDI 预混成不透明）。
    COLORREF capBorder() const {
        return isDarkBg() ? RGB(57, 72, 101) : RGB(227, 231, 235);
    }

    // 鼠标 hover 淡色底（未选中候选 / 可用翻页半区 / 设置滑杆）：品牌蓝 8% 叠白 / 白 8% 叠深海军蓝。
    COLORREF hoverBg() const {
        return isDarkBg() ? RGB(44, 56, 78) : RGB(235, 243, 253);
    }

    // 横向分页胶囊底色（浅 #F1F5FA / 深 #223353，与设置中心 control_bg 同族）。
    COLORREF pagerCapBg() const {
        return isDarkBg() ? RGB(0x22, 0x33, 0x53) : RGB(0xF1, 0xF5, 0xFA);
    }

    // 把「已按 alpha 混合在 bg 上的有效色」的透明度再按 num/256 缩放：
    // 结果 = bg + (有效色-bg)*num/256。用于单页翻页箭头置灰。
    bool isDarkBg() const { return GetBValue(panelBg) < 128; }

    static COLORREF fadeToward(COLORREF fg, COLORREF bg, int num) {
        const int r = GetRValue(bg) + (GetRValue(fg) - GetRValue(bg)) * num / 256;
        const int g = GetGValue(bg) + (GetGValue(fg) - GetGValue(bg)) * num / 256;
        const int b = GetBValue(bg) + (GetBValue(fg) - GetBValue(bg)) * num / 256;
        return RGB(r, g, b);
    }
};

// 描边线宽 pt 化：1pt 在 96dpi 下 MulDiv 四舍五入仍是 1px（下限钳 1）。
int strokePx(int dpi);

// 系统浅色/深色判定（HKCU Themes\Personalize\AppsUseLightTheme；未配置按浅色）。
bool isSystemDarkTheme();

}  // namespace chaoset::win

#endif  // CHAOSET_WIN_THEME_HPP_
