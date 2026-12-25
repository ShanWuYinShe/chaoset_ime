// 候选窗多行折行布局（纯数学、无 Win32 依赖）。
//
// 与 macOS CandidatePanel.layoutRows 同算法（2026-10-31 三端一致性收尾）：
// 按内容宽度 maxContentW 折行，最多 maxRows 行；第 maxRows 行之后的候选不参与
// 布局（与 mac 一致，数字键仍可能选中——文档记录为已知边角）。放在头文件里是
// 为了让候选窗 TU（candidate_window.cpp）与 tests/core_test.cpp 共用，并能在
// macOS 上单测布局数学。
#pragma once

#include <cmath>
#include <vector>

namespace chaoset::layout {

struct Box {
    int chipW = 0;        // 序号键帽宽
    int chipTextGap = 0;  // 键帽与文本间距
    int textW = 0;        // 候选文本宽（首项超宽时已是截断后宽度）
    int markW = 0;        // 学习标记宽（0 = 无）
};

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct Row {
    std::vector<Rect> items;  // x 相对内容区左缘；y/h 由调用方填
    int width = 0;            // 含项间距的行宽
};

struct Result {
    std::vector<Row> rows;
};

inline int boxWidth(const Box& b) {
    return b.chipW + b.chipTextGap + b.textW + b.markW;
}

// 行内坐标契约（与 macOS CandidatePanelView.layoutRows 完全一致）：
// originX = padding + pillMargin（行首内容左缘，蓝胶囊外扩 2pt 后恰在 padding 处）；
// 相邻候选内容间距恒为 gap（不再混入 padX*2），row.width 为该行的内容总宽（不含末尾 gap）。
inline Result wrapRows(const std::vector<Box>& boxes, int maxContentW, int gap,
                       int itemH, int maxRows) {
    Result out;
    Row row;
    int rowW = 0;  // 本行从行首到最后一项右缘的内容宽（含已排项之间的 gap）
    for (const Box& b : boxes) {
        int w = boxWidth(b);
        if (w > maxContentW) w = maxContentW;  // 防御：单条绝不超上限
        int step = (row.items.empty() ? 0 : gap) + w;
        if (!row.items.empty() && rowW + step > maxContentW) {
            row.width = rowW;
            out.rows.push_back(row);
            row = Row{};
            rowW = 0;
            if (static_cast<int>(out.rows.size()) >= maxRows) break;
            step = w;
        }
        Rect r;
        r.x = rowW + (row.items.empty() ? 0 : gap);
        r.w = w;
        r.h = itemH;
        row.items.push_back(r);
        rowW = r.x + w;
    }
    if (!row.items.empty() && static_cast<int>(out.rows.size()) < maxRows) {
        row.width = rowW;
        out.rows.push_back(row);
    }
    return out;
}

struct ShadowMargins {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

// pt→像素（四舍五入），与 Win32 MulDiv(v, dpi, 72) 对正整数参数结果一致；
// 放这里避免纯布局头文件依赖 windows.h。
inline int ptToPx(int ptValue, int dpi) {
    return (ptValue * dpi + 36) / 72;
}

// 分层窗阴影留白（pt）：只有 D2D 分层窗（自带柔和阴影绘制）才外扩窗口留白；
// GDI 回退不外扩（enabled=false → 全 0），保持原窗口紧贴面板矩形。
// 留白须容纳 3σ 模糊衰减 + 向下偏移，保证窗口外沿 alpha 已衰减到不可见，绝无截断硬边。
inline ShadowMargins shadowMargins(int dpi, bool enabled) {
    if (!enabled) return ShadowMargins{};
    return ShadowMargins{ptToPx(16, dpi), ptToPx(14, dpi),
                         ptToPx(16, dpi), ptToPx(20, dpi)};
}

struct ShadowLayer {
    float expandDip = 0.0f;  // 相对面板外框向外扩展的 DIP 距离（越大越靠外圈）
    float alpha = 0.0f;      // 该层填充的不透明度（0..1）
};

inline float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// 圆角面板外阴影在 signed distance（距面板外缘的 DIP 距离，d>=0 在外侧）处的目标不透明度。
// 标准高斯核卷积下阶跃边缘的解析解为 0.5*erfc(d/(sqrt(2)*sigma))：
// d=0（面板边缘）处为 maxAlpha/2，向外平滑单调衰减到 0，无硬台阶。
inline float shadowTargetAlpha(float distanceDip, float sigmaDip, float maxAlpha) {
    if (sigmaDip <= 0.0f || maxAlpha <= 0.0f) return 0.0f;
    return maxAlpha * 0.5f * std::erfc(distanceDip / (1.41421356f * sigmaDip));
}

// 计算用于 D2D SourceOver 叠加的同心圆角矩形层序列（按**绘制顺序：从最外圈到最内圈**输出）。
//
// 原理：第 i 层圆角矩形外扩 R_i（R_0 > R_1 > ... > R_{N-1}）。按数组顺序依次绘制时，
// 环带 [R_{i+1}, R_i) 只会被第 0..i 层覆盖到（后续层更小、盖不到它），其最终不透明度为
// A_i = 1 - (1 - a_i)*(1 - A_{i-1})（A_{-1} = 0）。因此正序递推反解
// a_i = (target(R_i) - A_{i-1}) / (1 - A_{i-1})，再按数组顺序画第 0..N-1 层，
// 即可让离散环带上的合成 alpha 精确贴合高斯目标曲线。
// 纯矢量叠加，不依赖 d2d1effects 高斯模糊器（零额外动态库/COM 效果器依赖）。
inline int buildShadowLayers(float rangeDip, float sigmaDip, float maxAlpha,
                             ShadowLayer* out, int maxLayers) {
    if (out == nullptr || maxLayers <= 0 || rangeDip <= 0.0f || sigmaDip <= 0.0f || maxAlpha <= 0.0f) {
        return 0;
    }
    const int count = maxLayers < 64 ? maxLayers : 64;
    const float step = rangeDip / static_cast<float>(count);
    float accum = 0.0f;
    for (int i = 0; i < count; ++i) {
        const float expand = rangeDip - static_cast<float>(i) * step;  // 外圈距离，递减
        const float mid = expand - step * 0.5f;  // 环带中点距离（采样目标 alpha）
        const float target = shadowTargetAlpha(mid, sigmaDip, maxAlpha);
        float layerAlpha = 0.0f;
        if (accum < 0.999f && target > accum) {
            layerAlpha = (target - accum) / (1.0f - accum);
        }
        out[i] = ShadowLayer{expand, clamp01(layerAlpha)};
        accum = 1.0f - (1.0f - out[i].alpha) * (1.0f - accum);
    }
    return count;
}

}  // namespace chaoset::layout