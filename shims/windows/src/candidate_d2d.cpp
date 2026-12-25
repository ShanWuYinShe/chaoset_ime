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

#include "theme.hpp"

#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>

#include <algorithm>
#include <cmath>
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

D2D1_COLOR_F d2dColor(COLORREF color) {
    D2D1_COLOR_F c{};
    c.r = static_cast<float>(GetRValue(color)) / 255.0f;
    c.g = static_cast<float>(GetGValue(color)) / 255.0f;
    c.b = static_cast<float>(GetBValue(color)) / 255.0f;
    c.a = 1.0f;
    return c;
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

    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ old_bitmap = nullptr;
    int surface_width = 0;
    int surface_height = 0;

    bool createTextFormat(DWRITE_FONT_WEIGHT weight, float size_dip,
                          DWRITE_TEXT_ALIGNMENT align,
                          IDWriteTextFormat** out) {
        HRESULT hr = write_factory->CreateTextFormat(
            L"Microsoft YaHei UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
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
                              DWRITE_TEXT_ALIGNMENT_CENTER, &page_text_format)) {
            return false;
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
            !makeBrush(&chevron_dim_on_cap)) {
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
        safeRelease(round_stroke);
        safeRelease(body_format);
        safeRelease(index_format);
        safeRelease(page_text_format);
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
    d.setBrushColor(d.panel_bg, theme.panelBg);
    d.setBrushColor(d.panel_border, theme.panelBorder);
    d.setBrushColor(d.text, theme.text);
    d.setBrushColor(d.highlight_bg, theme.highlightBg);
    d.setBrushColor(d.highlight_text, theme.highlightText);
    d.setBrushColor(d.chip_bg, theme.chipBg);
    d.setBrushColor(d.chip_border, theme.chipBorder);
    d.setBrushColor(d.chip_digit, theme.chipDigit);
    d.setBrushColor(d.highlight_chip_bg, theme.highlightChipBg);
    d.setBrushColor(d.page_color, theme.pageColor);
    d.setBrushColor(d.user_mark, theme.userMark);
    d.setBrushColor(d.divider, theme.divider);
    d.setBrushColor(d.chevron, theme.chevron);
    d.setBrushColor(d.chevron_dim,
                    CandidateColors::fadeToward(theme.chevron, theme.panelBg, 85));
    d.setBrushColor(d.cap_bg, theme.pagerCapBg());
    d.setBrushColor(d.cap_border, theme.divider);
    d.setBrushColor(d.chevron_dim_on_cap,
                    CandidateColors::fadeToward(theme.pageColor, theme.pagerCapBg(), 64));

    d.target->BeginDraw();
    d.target->Clear(D2D1_COLOR_F{0.0f, 0.0f, 0.0f, 0.0f});

    const float width_dip = pxToDip(frame.width, frame.dpi);
    const float height_dip = pxToDip(frame.height, frame.dpi);
    const float stroke = ptToDip(1.0f);
    const float radius = ptToDip(10.0f);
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
                d.target->DrawRoundedRectangle(chip, d.chip_border, stroke);
            }
            d.target->DrawText(item.indexStr.c_str(),
                               static_cast<UINT32>(item.indexStr.size()),
                               d.index_format, dipRect(item.chipRect, frame.dpi),
                               item.selected ? d.highlight_bg : d.chip_digit);

            const D2D1_RECT_F text_rect = dipRect(item.textRect, frame.dpi);
            d.target->PushAxisAlignedClip(text_rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            d.target->DrawText(item.textStr.c_str(),
                               static_cast<UINT32>(item.textStr.size()),
                               d.body_format, text_rect,
                               item.selected ? d.highlight_text : d.text);
            d.target->PopAxisAlignedClip();

            if (item.fromUser) {
                RECT mark_rect{
                    item.textRect.right + MulDiv(1, frame.dpi, 72), item.textRect.top,
                    item.textRect.right + MulDiv(1, frame.dpi, 72) + item.markW,
                    item.textRect.bottom};
                d.target->DrawText(L"*", 1, d.body_format,
                                   dipRect(mark_rect, frame.dpi),
                                   item.selected ? d.highlight_text : d.user_mark);
            }
        }
    }

    // 分割线（textH * 55%，垂直居中，与原生 GDI/mac 同几何）。
    const int text_h = MulDiv(21, frame.dpi, 72);
    const int div_h = text_h * 55 / 100;
    const int div_y = (frame.height - div_h) / 2;
    const float divider_x = pxToDip(frame.dividerX, frame.dpi);
    d.target->DrawLine(D2D1::Point2F(divider_x, pxToDip(div_y, frame.dpi)),
                       D2D1::Point2F(divider_x, pxToDip(div_y + div_h, frame.dpi)),
                       d.divider, stroke);

    // 双滑杆设置图标（圆头轨 + 空心旋钮），全矢量抗锯齿。
    const int gear_box = MulDiv(28, frame.dpi, 72);
    const float gear_cx = pxToDip(frame.dividerX + gear_box / 2, frame.dpi);
    const float gear_cy = height_dip * 0.5f;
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

    // 横向分页胶囊（多页时 ‹ 3/12 ›，设置滑杆已在上方画在最右侧；单页不画分页器）。
    if (!frame.loading && frame.pageCount > 1 &&
        frame.pagerCapRect.right > frame.pagerCapRect.left) {
        const D2D1_ROUNDED_RECT cap{dipRect(frame.pagerCapRect, frame.dpi), ptToDip(8.0f), ptToDip(8.0f)};
        d.target->FillRoundedRectangle(cap, d.cap_bg);
        d.target->DrawRoundedRectangle(cap, d.cap_border, stroke);

        const float cap_cy = pxToDip((frame.pagerCapRect.top + frame.pagerCapRect.bottom) * 0.5f, frame.dpi);
        const float left_cx = pxToDip(frame.pagerCapRect.left + MulDiv(13, frame.dpi, 72), frame.dpi);
        const float right_cx = pxToDip(frame.pagerCapRect.right - MulDiv(13, frame.dpi, 72), frame.dpi);
        const float arm = ptToDip(3.0f);
        const float dx = ptToDip(3.0f * 0.72f);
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
        drawH(left_cx, false, has_prev ? d.page_color : d.chevron_dim_on_cap);
        drawH(right_cx, true, has_next ? d.page_color : d.chevron_dim_on_cap);

        std::wstring page_text =
            std::to_wstring(frame.page + 1) + L"/" + std::to_wstring(frame.pageCount);
        D2D1_RECT_F page_rect = cap.rect;
        page_rect.left += ptToDip(20.0f);
        page_rect.right -= ptToDip(20.0f);
        d.target->DrawText(page_text.c_str(), static_cast<UINT32>(page_text.size()),
                           d.page_text_format, page_rect, d.text);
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
