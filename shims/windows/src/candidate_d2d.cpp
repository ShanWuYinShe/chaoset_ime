// candidate_d2d.cpp：Windows 候选窗 Direct2D + DirectWrite 离屏分层绘制。
//
// 实现边界：
//   * 不创建窗口，不接管焦点；只填 32bpp 预乘 ARGB DIB 后 UpdateLayeredWindow。
//   * D2D/DWrite 用 LoadLibrary + GetProcAddress 动态接入：不增加 PE 静态导入，
//     Windows 10+ 必带；较旧系统或初始化失败返回 false，走 GDI 回退。
//   * 坐标按真实 DPI 布局（pt→DIP = 96/72）；D2D RenderTarget 设 dpiX/dpiY =
//     当前显示器 DPI，避免位图被 DWM 二次缩放。

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "candidate_d2d.hpp"

#include "candidate_layout.hpp"
#include "theme.hpp"

#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace chaoset::win {

namespace {

template <typename T>
void safeRelease(T*& ptr) {
    if (ptr != nullptr) {
        ptr->Release();
        ptr = nullptr;
    }
}

D2D1_COLOR_F d2dColor(COLORREF color, float alpha = 1.0f) {
    D2D1_COLOR_F c{};
    c.r = static_cast<float>(GetRValue(color)) / 255.0f;
    c.g = static_cast<float>(GetGValue(color)) / 255.0f;
    c.b = static_cast<float>(GetBValue(color)) / 255.0f;
    c.a = alpha;
    return c;
}

// 直接按 sRGB 分量 + alpha 构造颜色（分层窗支持每像素 alpha，带 alpha 的原色比预混实色更通透，
// 叠在柔和阴影或带 alpha 的面板底色上不会留下预混背景色边）。
D2D1_COLOR_F d2dRgba(int r, int g, int b, int a) {
    return D2D1_COLOR_F{static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f,
                        static_cast<float>(b) / 255.0f, static_cast<float>(a) / 255.0f};
}

float pxToDip(int px, int dpi) {
    return static_cast<float>(px) * 96.0f / static_cast<float>(dpi);
}

float ptToDip(float pt) {
    return pt * 96.0f / 72.0f;
}

D2D1_RECT_F dipRect(const RECT& r, int dpi) {
    return D2D1::RectF(pxToDip(r.left, dpi), pxToDip(r.top, dpi),
                        pxToDip(r.right, dpi), pxToDip(r.bottom, dpi));
}

}  // namespace

struct CandidateD2DPainter::Impl {
    using D2D1CreateFactoryFn = HRESULT(WINAPI*)(
        D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**);
    using DWriteCreateFactoryFn = HRESULT(WINAPI*)(
        DWRITE_FACTORY_TYPE, REFIID, IUnknown**);

    HMODULE d2d_module = nullptr;
    HMODULE dwrite_module = nullptr;
    ID2D1Factory* factory = nullptr;
    ID2D1DCRenderTarget* target = nullptr;
    IDWriteFactory* write_factory = nullptr;
    IDWriteTextFormat* body_format = nullptr;
    IDWriteTextFormat* index_format = nullptr;
    IDWriteTextFormat* page_text_format = nullptr;
    IDWriteTextFormat* mark_format = nullptr;
    IDWriteTypography* tabular_typography = nullptr;
    ID2D1SolidColorBrush* shadow_brush = nullptr;
    ID2D1StrokeStyle* round_stroke = nullptr;
    ID2D1SolidColorBrush* panel_bg = nullptr;
    ID2D1SolidColorBrush* panel_border = nullptr;
    ID2D1SolidColorBrush* text = nullptr;
    ID2D1SolidColorBrush* highlight_bg = nullptr;
    ID2D1SolidColorBrush* highlight_text = nullptr;
    ID2D1SolidColorBrush* chip_bg = nullptr;
    ID2D1SolidColorBrush* chip_border = nullptr;
    ID2D1SolidColorBrush* chip_digit = nullptr;
    ID2D1SolidColorBrush* highlight_chip_bg = nullptr;
    ID2D1SolidColorBrush* page_color = nullptr;
    ID2D1SolidColorBrush* user_mark = nullptr;
    ID2D1SolidColorBrush* divider = nullptr;
    ID2D1SolidColorBrush* chevron = nullptr;
    ID2D1SolidColorBrush* chevron_dim = nullptr;
    ID2D1SolidColorBrush* cap_bg = nullptr;
    ID2D1SolidColorBrush* cap_border = nullptr;
    ID2D1SolidColorBrush* chevron_dim_on_cap = nullptr;
    ID2D1SolidColorBrush* hover_bg = nullptr;

    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ old_bitmap = nullptr;
    int surface_width = 0;
    int surface_height = 0;

    bool createTextFormat(DWRITE_FONT_WEIGHT weight, float size_dip,
                          DWRITE_TEXT_ALIGNMENT align,
                          IDWriteTextFormat** out,
                          const wchar_t* family = L"Microsoft YaHei UI") {
        HRESULT hr = write_factory->CreateTextFormat(
            family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, size_dip, L"zh-CN", out);
        if (FAILED(hr) || *out == nullptr) return false;
        (*out)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        (*out)->SetTextAlignment(align);
        (*out)->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        return true;
    }

    bool initialize() {
        d2d_module = LoadLibraryW(L"d2d1.dll");
        dwrite_module = LoadLibraryW(L"dwrite.dll");
        if (d2d_module == nullptr || dwrite_module == nullptr) return false;

        auto create_d2d = reinterpret_cast<D2D1CreateFactoryFn>(
            reinterpret_cast<void*>(GetProcAddress(d2d_module, "D2D1CreateFactory")));
        auto create_dwrite = reinterpret_cast<DWriteCreateFactoryFn>(
            reinterpret_cast<void*>(GetProcAddress(dwrite_module, "DWriteCreateFactory")));
        if (create_d2d == nullptr || create_dwrite == nullptr) return false;

        HRESULT hr = create_d2d(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                __uuidof(ID2D1Factory), nullptr,
                                reinterpret_cast<void**>(&factory));
        if (FAILED(hr) || factory == nullptr) return false;

        hr = create_dwrite(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                           reinterpret_cast<IUnknown**>(&write_factory));
        if (FAILED(hr) || write_factory == nullptr) return false;

        D2D1_RENDER_TARGET_PROPERTIES props{};
        props.type = D2D1_RENDER_TARGET_TYPE_SOFTWARE;
        props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
        props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
        props.dpiX = 96.0f;
        props.dpiY = 96.0f;
        props.usage = D2D1_RENDER_TARGET_USAGE_NONE;
        props.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;
        hr = factory->CreateDCRenderTarget(&props, &target);
        if (FAILED(hr) || target == nullptr) return false;

        if (!createTextFormat(DWRITE_FONT_WEIGHT_NORMAL, ptToDip(15.0f),
                              DWRITE_TEXT_ALIGNMENT_LEADING, &body_format) ||
            !createTextFormat(DWRITE_FONT_WEIGHT_MEDIUM, ptToDip(11.0f),
                              DWRITE_TEXT_ALIGNMENT_CENTER, &index_format) ||
            !createTextFormat(DWRITE_FONT_WEIGHT_SEMI_BOLD, ptToDip(10.5f),
                              DWRITE_TEXT_ALIGNMENT_CENTER, &page_text_format, L"Segoe UI") ||
            !createTextFormat(DWRITE_FONT_WEIGHT_MEDIUM, ptToDip(11.0f),
                              DWRITE_TEXT_ALIGNMENT_LEADING, &mark_format)) {
            return false;
        }
        // 页码等宽数字（OpenType tnum）：1/5 与 12/12 切换时数字宽度不抖动。
        if (SUCCEEDED(write_factory->CreateTypography(&tabular_typography)) &&
            tabular_typography != nullptr) {
            DWRITE_FONT_FEATURE tnum{};
            tnum.nameTag = DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES;
            tnum.parameter = 1;
            if (FAILED(tabular_typography->AddFontFeature(tnum))) {
                safeRelease(tabular_typography);
            }
        }

        D2D1_STROKE_STYLE_PROPERTIES stroke{};
        stroke.startCap = D2D1_CAP_STYLE_ROUND;
        stroke.endCap = D2D1_CAP_STYLE_ROUND;
        stroke.dashCap = D2D1_CAP_STYLE_ROUND;
        stroke.lineJoin = D2D1_LINE_JOIN_ROUND;
        stroke.miterLimit = 10.0f;
        stroke.dashStyle = D2D1_DASH_STYLE_SOLID;
        stroke.dashOffset = 0.0f;
        hr = factory->CreateStrokeStyle(stroke, nullptr, 0, &round_stroke);
        if (FAILED(hr) || round_stroke == nullptr) return false;

        const D2D1_COLOR_F black = d2dColor(RGB(0, 0, 0));
        auto makeBrush = [&](ID2D1SolidColorBrush** brush) {
            return SUCCEEDED(target->CreateSolidColorBrush(black, brush));
        };
        if (!makeBrush(&panel_bg) || !makeBrush(&panel_border) || !makeBrush(&text) ||
            !makeBrush(&highlight_bg) || !makeBrush(&highlight_text) ||
            !makeBrush(&chip_bg) || !makeBrush(&chip_border) ||
            !makeBrush(&chip_digit) || !makeBrush(&highlight_chip_bg) ||
            !makeBrush(&page_color) || !makeBrush(&user_mark) ||
            !makeBrush(&divider) || !makeBrush(&chevron) || !makeBrush(&chevron_dim) ||
            !makeBrush(&cap_bg) || !makeBrush(&cap_border) ||
            !makeBrush(&chevron_dim_on_cap) || !makeBrush(&hover_bg) ||
            !makeBrush(&shadow_brush)) {
            return false;
        }
        return true;
    }

    void releaseSurface() {
        if (dc != nullptr) {
            if (old_bitmap != nullptr) {
                SelectObject(dc, old_bitmap);
                old_bitmap = nullptr;
            }
            DeleteDC(dc);
            dc = nullptr;
        }
        if (bitmap != nullptr) {
            DeleteObject(bitmap);
            bitmap = nullptr;
        }
        surface_width = 0;
        surface_height = 0;
    }

    bool ensureSurface(int width, int height) {
        if (width <= 0 || height <= 0) return false;
        if (dc != nullptr && bitmap != nullptr && surface_width == width &&
            surface_height == height) {
            return true;
        }
        releaseSurface();
        dc = CreateCompatibleDC(nullptr);
        if (dc == nullptr) return false;
        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width;
        bmi.bmiHeader.biHeight = -height;  // top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bitmap == nullptr || bits == nullptr) {
            releaseSurface();
            return false;
        }
        old_bitmap = SelectObject(dc, bitmap);
        std::memset(bits, 0, static_cast<std::size_t>(width) * height * 4u);
        surface_width = width;
        surface_height = height;
        return true;
    }

    void release() {
        releaseSurface();
        safeRelease(panel_bg);
        safeRelease(panel_border);
        safeRelease(text);
        safeRelease(highlight_bg);
        safeRelease(highlight_text);
        safeRelease(chip_bg);
        safeRelease(chip_border);
        safeRelease(chip_digit);
        safeRelease(highlight_chip_bg);
        safeRelease(page_color);
        safeRelease(user_mark);
        safeRelease(divider);
        safeRelease(chevron);
        safeRelease(chevron_dim);
        safeRelease(cap_bg);
        safeRelease(cap_border);
        safeRelease(chevron_dim_on_cap);
        safeRelease(hover_bg);
        safeRelease(round_stroke);
        safeRelease(body_format);
        safeRelease(index_format);
        safeRelease(page_text_format);
        safeRelease(mark_format);
        safeRelease(tabular_typography);
        safeRelease(shadow_brush);
        safeRelease(target);
        safeRelease(write_factory);
        safeRelease(factory);
        if (d2d_module != nullptr) {
            FreeLibrary(d2d_module);
            d2d_module = nullptr;
        }
        if (dwrite_module != nullptr) {
            FreeLibrary(dwrite_module);
            dwrite_module = nullptr;
        }
    }

    void setBrushColor(ID2D1SolidColorBrush* brush, COLORREF color) const {
        if (brush != nullptr) brush->SetColor(d2dColor(color));
    }
};

CandidateD2DPainter::CandidateD2DPainter() : impl_(std::make_unique<Impl>()) {}

CandidateD2DPainter::~CandidateD2DPainter() {
    release();
}

bool CandidateD2DPainter::initialize() {
    if (!impl_ || !impl_->initialize()) {
        release();
        return false;
    }
    return true;
}

void CandidateD2DPainter::release() {
    if (impl_) impl_->release();
}

bool CandidateD2DPainter::paint(HWND hwnd, const CandidateD2DFrame& frame) {
    if (hwnd == nullptr || !IsWindow(hwnd) || !impl_ || impl_->target == nullptr ||
        impl_->body_format == nullptr || impl_->index_format == nullptr ||
        impl_->mark_format == nullptr || impl_->shadow_brush == nullptr ||
        frame.width <= 0 || frame.height <= 0 || frame.dpi <= 0) {
        return false;
    }
    Impl& d = *impl_;
    if (!d.ensureSurface(frame.width, frame.height)) return false;

    RECT bind_rect{0, 0, frame.width, frame.height};
    if (FAILED(d.target->BindDC(d.dc, &bind_rect))) return false;
    d.target->SetDpi(static_cast<float>(frame.dpi), static_cast<float>(frame.dpi));
    d.target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    d.target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    d.target->SetTransform(D2D1::Matrix3x2F::Identity());

    CandidateColors theme = CandidateColors::get(frame.dark);
    // 面板底/描边/键帽描边/分割线用带 alpha 原色（与 mac NSColor 同值）；GDI 回退用 theme.hpp 预混色。
    d.panel_bg->SetColor(frame.dark ? d2dRgba(0x1A, 0x27, 0x40, 0xF5)
                                    : d2dRgba(0xFF, 0xFF, 0xFF, 0xFA));
    d.panel_border->SetColor(frame.dark ? d2dRgba(0xFF, 0xFF, 0xFF, 0x24)
                                        : d2dRgba(0x00, 0x00, 0x00, 0x1A));
    d.setBrushColor(d.text, theme.text);
    d.setBrushColor(d.highlight_bg, theme.highlightBg);
    d.setBrushColor(d.highlight_text, theme.highlightText);
    d.setBrushColor(d.chip_bg, theme.chipBg);
    // 精致键帽描边：浅色黑 alpha 2E / 深色白 alpha 38（与 macOS CandidateTheme 同值）。
    d.chip_border->SetColor(frame.dark ? d2dRgba(0xFF, 0xFF, 0xFF, 0x38)
                                       : d2dRgba(0x00, 0x00, 0x00, 0x2E));
    d.setBrushColor(d.chip_digit, theme.chipDigit);
    d.setBrushColor(d.highlight_chip_bg, theme.highlightChipBg);
    d.setBrushColor(d.page_color, theme.pageColor);
    d.setBrushColor(d.user_mark, theme.userMark);
    d.divider->SetColor(frame.dark ? d2dRgba(0xFF, 0xFF, 0xFF, 0x1E)
                                   : d2dRgba(0x00, 0x00, 0x00, 0x12));
    d.setBrushColor(d.chevron, theme.chevron);
    d.setBrushColor(d.cap_bg, theme.pagerCapBg());
    // 分页胶囊描边与 mac CandidatePanelView 同值（浅黑 alpha 0F / 深白 alpha 1A）。
    d.cap_border->SetColor(frame.dark ? d2dRgba(0xFF, 0xFF, 0xFF, 0x1A)
                                      : d2dRgba(0x00, 0x00, 0x00, 0x0F));
    d.setBrushColor(d.hover_bg, theme.hoverBg());
    d.setBrushColor(d.chevron_dim_on_cap,
                    CandidateColors::fadeToward(theme.chevron, theme.pagerCapBg(), 64));

    const float width_dip = pxToDip(frame.panelWidth > 0 ? frame.panelWidth : frame.width, frame.dpi);
    const float height_dip = pxToDip(frame.panelHeight > 0 ? frame.panelHeight : frame.height, frame.dpi);
    const float stroke = ptToDip(1.0f);
    const float radius = ptToDip(10.0f);

    d.target->BeginDraw();
    d.target->Clear(D2D1_COLOR_F{0.0f, 0.0f, 0.0f, 0.0f});

    // 将后续所有绘制坐标平移到「面板左上角」（(0,0) = 面板左上角，内部元素沿用面板局部坐标）。
    const float origin_x_dip = pxToDip(frame.originX, frame.dpi);
    const float origin_y_dip = pxToDip(frame.originY, frame.dpi);
    d.target->SetTransform(D2D1::Matrix3x2F::Translation(origin_x_dip, origin_y_dip));

    // 柔和漫反射阴影：用多层同心圆角矩形 SourceOver 叠加精确逼近高斯模糊阴影，
    // 替代 CS_DROPSHADOW 的生硬直角阴影（不引入 d2d1effects 额外依赖）。
    {
        // 阴影随面板视觉风格偏冷蓝灰（浅色）/ 深黑（深色），sigma ≈ 3.8pt，向下偏移 ≈ 2pt。
        const float sigma_dip = ptToDip(3.8f);
        const float max_alpha = frame.dark ? 0.44f : 0.20f;
        const D2D1_COLOR_F shadow_base = frame.dark ? d2dRgba(0, 0, 0, 255)
                                                    : d2dRgba(18, 38, 72, 255);
        chaoset::layout::ShadowLayer layers[64];
        const int count = chaoset::layout::buildShadowLayers(sigma_dip * 3.4f, sigma_dip, max_alpha,
                                                              layers, 64);
        const float shadow_off_y = ptToDip(1.8f);
        for (int i = 0; i < count; ++i) {
            const float ex = layers[i].expandDip;
            D2D1_RECT_F sr = D2D1::RectF(-ex, shadow_off_y - ex,
                                         width_dip + ex, height_dip + shadow_off_y + ex);
            const float r = radius + ex;
            D2D1_ROUNDED_RECT srr{sr, r, r};
            d.shadow_brush->SetColor(D2D1_COLOR_F{shadow_base.r, shadow_base.g, shadow_base.b,
                                                  layers[i].alpha});
            d.target->FillRoundedRectangle(srr, d.shadow_brush);
        }
    }

    D2D1_RECT_F panel_rect = D2D1::RectF(stroke * 0.5f, stroke * 0.5f,
                                         width_dip - stroke * 0.5f,
                                         height_dip - stroke * 0.5f);
    D2D1_ROUNDED_RECT panel{panel_rect, std::max(0.0f, radius - stroke * 0.5f),
                            std::max(0.0f, radius - stroke * 0.5f)};
    d.target->FillRoundedRectangle(panel, d.panel_bg);
    d.target->DrawRoundedRectangle(panel, d.panel_border, stroke);

    if (frame.loading) {
        const D2D1_RECT_F rc = dipRect(frame.loadingDotRect, frame.dpi);
        d.target->DrawText(L"...", 3, d.body_format, rc, d.page_color);
    } else {
        // 未选中 hover：8% 品牌蓝/白软底，与选中蓝胶囊分层。
        if (frame.hoverItemIndex >= 0) {
            for (std::size_t i = 0; i < frame.items.size(); ++i) {
                const auto& item = frame.items[i];
                if (item.selected || static_cast<int>(i) != frame.hoverItemIndex) continue;
                d.target->FillRoundedRectangle(
                    D2D1_ROUNDED_RECT{dipRect(item.pillRect, frame.dpi), ptToDip(8.0f), ptToDip(8.0f)},
                    d.hover_bg);
            }
        }
        // 选中胶囊先画，避免压住其它项文本/键帽。
        for (const auto& item : frame.items) {
            if (!item.selected) continue;
            D2D1_ROUNDED_RECT pill{dipRect(item.pillRect, frame.dpi),
                                   ptToDip(8.0f), ptToDip(8.0f)};
            d.target->FillRoundedRectangle(pill, d.highlight_bg);
        }
        for (const auto& item : frame.items) {
            D2D1_ROUNDED_RECT chip{dipRect(item.chipRect, frame.dpi),
                                   ptToDip(4.0f), ptToDip(4.0f)};
            d.target->FillRoundedRectangle(
                chip, item.selected ? d.highlight_chip_bg : d.chip_bg);
            if (!item.selected) {
                // 内描边：圆角矩形与线宽各内缩半个线宽，边框不外溢（与 mac 外框+内填 1pt 描边一致）。
                D2D1_ROUNDED_RECT inner{chip.rect, chip.radiusX, chip.radiusY};
                inner.rect.left += stroke * 0.5f;
                inner.rect.top += stroke * 0.5f;
                inner.rect.right -= stroke * 0.5f;
                inner.rect.bottom -= stroke * 0.5f;
                inner.radiusX = std::max(0.0f, chip.radiusX - stroke * 0.5f);
                inner.radiusY = inner.radiusX;
                d.target->DrawRoundedRectangle(inner, d.chip_border, stroke);
            }
            d.target->DrawText(item.indexStr.c_str(),
                               static_cast<UINT32>(item.indexStr.size()),
                               d.index_format, dipRect(item.chipRect, frame.dpi),
                               item.selected ? d.highlight_bg : d.chip_digit);
            // 文字在整行行框（textH = 21pt）内垂直居中；不硬裁切上下沿，避免汉字上延/西文降部被平切。
            const D2D1_RECT_F text_rect = dipRect(item.textRect, frame.dpi);
            d.target->DrawText(item.textStr.c_str(),
                               static_cast<UINT32>(item.textStr.size()),
                               d.body_format, text_rect,
                               item.selected ? d.highlight_text : d.text);

            if (item.fromUser) {
                // 学习标记用 11pt medium 画在文字右上侧（贴近 mac SF 上标星号观感，不再又大又沉）。
                const float mark_left = pxToDip(item.textRect.right, frame.dpi) + ptToDip(0.5f);
                const float mark_top = text_rect.top + ptToDip(1.0f);
                const D2D1_RECT_F mark_rect = D2D1::RectF(
                    mark_left, mark_top, mark_left + ptToDip(12.0f), mark_top + ptToDip(13.0f));
                d.target->DrawText(L"*", 1, d.mark_format, mark_rect,
                                   item.selected ? d.highlight_text : d.user_mark);
            }
        }
    }
    // 分割线（高度 textH(21pt) * 55%，在面板内垂直居中；全程 DIP 计算不混用像素单位）。
    const float div_h_dip = ptToDip(21.0f) * 0.55f;
    const float div_y_dip = (height_dip - div_h_dip) * 0.5f;
    const float divider_x = pxToDip(frame.dividerX, frame.dpi);
    d.target->DrawLine(D2D1::Point2F(divider_x, div_y_dip),
                       D2D1::Point2F(divider_x, div_y_dip + div_h_dip),
                       d.divider, stroke);
    // 横向分页胶囊（多页时 ‹ 3/12 ›；单页/loading 不画）。
    if (!frame.loading && frame.pageCount > 1 &&
        frame.pagerCapRect.right > frame.pagerCapRect.left) {
        const D2D1_ROUNDED_RECT cap{dipRect(frame.pagerCapRect, frame.dpi), ptToDip(8.0f), ptToDip(8.0f)};
        d.target->FillRoundedRectangle(cap, d.cap_bg);
        {
            D2D1_ROUNDED_RECT cap_inner{cap.rect, cap.radiusX, cap.radiusY};
            cap_inner.rect.left += stroke * 0.5f;
            cap_inner.rect.top += stroke * 0.5f;
            cap_inner.rect.right -= stroke * 0.5f;
            cap_inner.rect.bottom -= stroke * 0.5f;
            cap_inner.radiusX = std::max(0.0f, cap.radiusX - stroke * 0.5f);
            cap_inner.radiusY = cap_inner.radiusX;
            d.target->DrawRoundedRectangle(cap_inner, d.cap_border, stroke);
        }

        if (frame.hoverChevron != 0) {  // 可用方向 hover：半胶囊淡色软底
            const float mid = (cap.rect.left + cap.rect.right) * 0.5f;
            D2D1_RECT_F hr = cap.rect;
            if (frame.hoverChevron < 0) hr.right = mid - ptToDip(1.0f);
            else hr.left = mid + ptToDip(1.0f);
            hr = D2D1::RectF(hr.left + ptToDip(2.0f), hr.top + ptToDip(2.0f),
                             hr.right - ptToDip(2.0f), hr.bottom - ptToDip(2.0f));
            d.target->FillRoundedRectangle(
                D2D1_ROUNDED_RECT{hr, ptToDip(6.0f), ptToDip(6.0f)}, d.hover_bg);
        }
        const float cap_cy = cap.rect.top + (cap.rect.bottom - cap.rect.top) * 0.5f;
        const float left_cx = pxToDip(frame.pagerCapRect.left + MulDiv(13, frame.dpi, 72), frame.dpi);
        const float right_cx = pxToDip(frame.pagerCapRect.right - MulDiv(13, frame.dpi, 72), frame.dpi);
        const float arm = ptToDip(3.0f);
        const float dx = arm * 0.72f;
        const float chev_stroke = ptToDip(1.5f);
        const bool has_prev = frame.page > 0;
        const bool has_next = frame.page + 1 < frame.pageCount;
        auto drawH = [&](float cx, bool right_dir, ID2D1SolidColorBrush* brush) {
            if (right_dir) {
                d.target->DrawLine(D2D1::Point2F(cx - dx, cap_cy - arm),
                                   D2D1::Point2F(cx + dx, cap_cy), brush, chev_stroke, d.round_stroke);
                d.target->DrawLine(D2D1::Point2F(cx + dx, cap_cy),
                                   D2D1::Point2F(cx - dx, cap_cy + arm), brush, chev_stroke, d.round_stroke);
            } else {
                d.target->DrawLine(D2D1::Point2F(cx + dx, cap_cy - arm),
                                   D2D1::Point2F(cx - dx, cap_cy), brush, chev_stroke, d.round_stroke);
                d.target->DrawLine(D2D1::Point2F(cx - dx, cap_cy),
                                   D2D1::Point2F(cx + dx, cap_cy + arm), brush, chev_stroke, d.round_stroke);
            }
        };
        drawH(left_cx, false, has_prev ? d.chevron : d.chevron_dim_on_cap);
        drawH(right_cx, true, has_next ? d.chevron : d.chevron_dim_on_cap);

        std::wstring page_text =
            std::to_wstring(frame.page + 1) + L"/" + std::to_wstring(frame.pageCount);
        const D2D1_RECT_F page_rect = D2D1::RectF(
            cap.rect.left + ptToDip(20.0f), cap.rect.top,
            cap.rect.right - ptToDip(20.0f), cap.rect.bottom);
        IDWriteTextLayout* layout = nullptr;
        if (SUCCEEDED(d.write_factory->CreateTextLayout(
                page_text.c_str(), static_cast<UINT32>(page_text.size()),
                d.page_text_format, page_rect.right - page_rect.left,
                page_rect.bottom - page_rect.top, &layout)) && layout != nullptr) {
            if (d.tabular_typography != nullptr) {
                DWRITE_TEXT_RANGE range{0, UINT32_MAX};
                layout->SetTypography(d.tabular_typography, range);
            }
            d.target->DrawTextLayout(D2D1::Point2F(page_rect.left, page_rect.top),
                                     layout, d.text, D2D1_DRAW_TEXT_OPTIONS_NONE);
            layout->Release();
        }
    }

    // 双滑杆设置图标：钉在 settingsRect（视觉面板最右侧槽位）中心，与鼠标命中区完全重合。
    // 必须放在分页胶囊之后绘制——且 settingsRect 与 pagerCapRect 由布局保证互不重叠。
    {
        D2D1_RECT_F sr = dipRect(frame.settingsRect, frame.dpi);
        if (frame.hoverGear) {  // 悬停设置滑杆：槽位内淡色圆角底（不改几何与命中区）
            const D2D1_RECT_F gr = D2D1::RectF(sr.left + ptToDip(2.0f), ptToDip(6.0f),
                                               sr.right - ptToDip(2.0f), height_dip - ptToDip(6.0f));
            d.target->FillRoundedRectangle(
                D2D1_ROUNDED_RECT{gr, ptToDip(6.0f), ptToDip(6.0f)}, d.hover_bg);
        }
        float gear_cx = (sr.left + sr.right) * 0.5f;
        float gear_cy = height_dip * 0.5f;
        if (frame.settingsRect.right <= frame.settingsRect.left) {
            // 兜底：未传 settingsRect 时按右侧 28pt 槽位计算（绝不回退到 dividerX，避免被分页胶囊遮挡）。
            gear_cx = width_dip - ptToDip(8.0f + 14.0f);
        }
        const float half_w = ptToDip(6.0f);
        const float rail_y = ptToDip(3.0f);
        const float knob_r = ptToDip(2.2f);
        const float knob_shift = ptToDip(1.5f);
        const float gear_stroke = ptToDip(1.6f);
        d.target->DrawLine(D2D1::Point2F(gear_cx - half_w, gear_cy - rail_y),
                           D2D1::Point2F(gear_cx + knob_shift - knob_r, gear_cy - rail_y),
                           d.page_color, gear_stroke, d.round_stroke);
        d.target->DrawLine(D2D1::Point2F(gear_cx + knob_shift + knob_r, gear_cy - rail_y),
                           D2D1::Point2F(gear_cx + half_w, gear_cy - rail_y),
                           d.page_color, gear_stroke, d.round_stroke);
        d.target->DrawLine(D2D1::Point2F(gear_cx - half_w, gear_cy + rail_y),
                           D2D1::Point2F(gear_cx - knob_shift - knob_r, gear_cy + rail_y),
                           d.page_color, gear_stroke, d.round_stroke);
        d.target->DrawLine(D2D1::Point2F(gear_cx - knob_shift + knob_r, gear_cy + rail_y),
                           D2D1::Point2F(gear_cx + half_w, gear_cy + rail_y),
                           d.page_color, gear_stroke, d.round_stroke);
        for (int i = 0; i < 2; ++i) {
            const float cy = i == 0 ? gear_cy - rail_y : gear_cy + rail_y;
            const float cx = i == 0 ? gear_cx + knob_shift : gear_cx - knob_shift;
            d.target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), knob_r, knob_r),
                                  d.page_color, gear_stroke, d.round_stroke);
        }
    }

    const HRESULT end_hr = d.target->EndDraw();
    if (FAILED(end_hr)) return false;

    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    SIZE size{frame.width, frame.height};
    POINT src{0, 0};
    return UpdateLayeredWindow(hwnd, nullptr, nullptr, &size, d.dc, &src, 0,
                               &blend, ULW_ALPHA) != FALSE;
}

}  // namespace chaoset::win
