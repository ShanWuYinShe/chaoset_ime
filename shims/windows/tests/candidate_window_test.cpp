// 候选窗运行期几何 / 命中 / 绘制后端集成测试（Windows 原生运行）。
//
// 直接实例化真实的 CandidateWindow（含 candidate_window.cpp、
// candidate_window_d2d.cpp、candidate_d2d.cpp、theme.cpp、winutil.cpp），验证：
//   1. 多页 / 单页 / loading 下设置滑杆钉在视觉面板最右（settingsRect_），
//      与横向分页胶囊（pagerCapRect_）、分割线（dividerX_）严格互不重叠，
//      所有候选项都完整位于分割线左侧；
//   2. 通过真实窗口消息（SendMessageW WM_LBUTTONDOWN / WM_LBUTTONUP /
//      WM_NCHITTEST）验证：点击视觉齿轮位置触发 showSettingsWindow、
//      点击胶囊左右半区翻对应页、点击候选项上屏、阴影留白区鼠标穿透；
//   3. D2D 主路径与 disableD2D() 回退的 GDI 路径下几何与命中契约一致。
//
// 测试不连接 daemon、不读写用户配置（config/diagnostics 符号由隔离桩提供）。
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <vector>

#include "candidate_window.hpp"
#include "config.hpp"
#include "diagnostics.hpp"


// ---- 分层窗口帧捕获（配合 run_candidate_window_test.sh 对 candidate_d2d.cpp 注入 -include 钩子）----
// 记录每次 UpdateLayeredWindow 提交的 32bpp 预乘 BGRA 像素，供像素级断言与导出对比图使用。
static std::vector<unsigned char> g_capturedFrame;
static int g_capturedW = 0;
static int g_capturedH = 0;

extern "C" BOOL WINAPI testCaptureULW(HWND hwnd, HDC hdcDst, POINT* pptDst, SIZE* psize,
                                      HDC hdcSrc, POINT* pptSrc, COLORREF crKey,
                                      BLENDFUNCTION* pblend, DWORD dwFlags) {
    if (psize != nullptr && hdcSrc != nullptr) {
        HGDIOBJ bmpObj = GetCurrentObject(hdcSrc, OBJ_BITMAP);
        BITMAP bm{};
        if (bmpObj != nullptr && GetObjectW(bmpObj, sizeof(bm), &bm) != 0) {
            const int w = psize->cx;
            const int h = psize->cy;
            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            std::vector<unsigned char> buf(static_cast<size_t>(w) * h * 4, 0);
            (void)bmi;
            // GetBitmapBits 直接读取 DIB 原始 BGRA 字节（位图正选入 hdcSrc 时 GetDIBits 会失败，故不用 GetDIBits）。
            const LONG bytes = static_cast<LONG>(w * h * 4);
            if (GetBitmapBits(static_cast<HBITMAP>(bmpObj), bytes, buf.data()) == bytes) {
                g_capturedFrame.swap(buf);
                g_capturedW = w;
                g_capturedH = h;
            }
        }
    }
    return ::UpdateLayeredWindow(hwnd, hdcDst, pptDst, psize, hdcSrc, pptSrc, crKey, pblend, dwFlags);
}

namespace chaoset::win {

// ---- 隔离桩：测试不写 tsf.log，不查注册表 ----
bool diagBudget() { return false; }
void diagPrintf(const wchar_t*, const char*, ...) {}
void diagErrText(DWORD, char* out, int cap) {
    if (out != nullptr && cap > 0) out[0] = '\0';
}

bool cachedFullscreenSuppress() { return false; }
bool cachedFullscreenActive() { return false; }
static bool g_testDark = false;
bool cachedDarkTheme() { return g_testDark; }
bool cachedAssociate() { return false; }
void invalidateThemeCache() {}
void invalidateAssociateCache() {}
UINT associateChangedMessage() { return RegisterWindowMessageW(L"Chaoset.Test.AssociateChanged"); }

namespace {

int g_failures = 0;
int g_checks = 0;

void expect(bool cond, const char* msg) {
    ++g_checks;
    if (cond) {
        std::printf("ok: %s\n", msg);
    } else {
        ++g_failures;
        std::fprintf(stderr, "FAIL: %s\n", msg);
    }
}

bool rectsOverlap(const RECT& a, const RECT& b) {
    if (a.right <= a.left || a.bottom <= a.top) return false;
    if (b.right <= b.left || b.bottom <= b.top) return false;
    return !(a.right <= b.left || b.right <= a.left || a.bottom <= b.top || b.bottom <= a.top);
}

int centerX(const RECT& r) { return (r.left + r.right) / 2; }
int centerY(const RECT& r) { return (r.top + r.bottom) / 2; }

class FakeHost : public CandidateWindowHost {
public:
    int settingsCount = 0;
    int lastSelected = -1;
    int flipNext = 0;
    int flipPrev = 0;

    void showSettingsWindow() override { ++settingsCount; }
    void selectCandidateByIndex(int index) override { lastSelected = index; }
    void deleteCandidateByIndex(int) override {}
    void flipPage(bool next) override { if (next) ++flipNext; else ++flipPrev; }
    void flipAssociateFromPanel(bool next) override { if (next) ++flipNext; }
    bool isAssociatePanel() const override { return false; }
    void clearAssociateFromSettings() override {}
    HWND menuOwnerWindow() override { return nullptr; }
    void setContextMenuTracking(bool) override {}
    HWND anchorHostWindow() const override { return nullptr; }
};

chaoset::Comp makeComp(int page, int pageCount, bool withLearned) {
    chaoset::Comp c;
    c.ok = true;
    c.input = "ceshi";
    c.preedit = "ce'shi";
    c.page = page;
    c.pageCount = pageCount;
    const char* texts[] = {"测试", "侧室", "侧视", "测试仪", "测试版", "测试类"};
    for (int i = 0; i < 6; ++i) {
        chaoset::Candidate cand;
        cand.text = texts[i];
        cand.fromUser = withLearned && (i == 0 || i == 1);
        c.candidates.push_back(cand);
    }
    return c;
}

LPARAM clientLParam(int x, int y) {
    return static_cast<LPARAM>((static_cast<int64_t>(y) << 16) | (static_cast<uint32_t>(x) & 0xFFFF));
}

LPARAM screenLParam(HWND hwnd, int clientX, int clientY) {
    POINT p{clientX, clientY};
    ClientToScreen(hwnd, &p);
    return clientLParam(p.x, p.y);
}

void clickClient(HWND hwnd, int clientX, int clientY) {
    SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, clientLParam(clientX, clientY));
    SendMessageW(hwnd, WM_LBUTTONUP, 0, clientLParam(clientX, clientY));
}

}  // namespace

struct CandidateWindowTestAccess {
    static void clickPanel(CandidateWindow& w, int px, int py) {
        clickClient(w.hwnd(), px + w.shadow_.left, py + w.shadow_.top);
    }

    static void forcePaint(CandidateWindow& w) {
        // WS_EX_LAYERED 窗口由 UpdateLayeredWindow 管理内容，RedrawWindow 不派发 WM_PAINT；
        // 显式 SendMessage 触发真实 WM_PAINT → onPaint → paintD2D 链路（Session 0 无桌面合成亦适用）。
        if (w.hwnd() != nullptr) {
            InvalidateRect(w.hwnd(), nullptr, FALSE);
            SendMessageW(w.hwnd(), WM_PAINT, 0, 0);
        }
    }
    static void checkLayout(CandidateWindow& w, const char* prefix, bool expectPager) {
        forcePaint(w);
        const int dpi = w.getDpi();
        const int expectedTextH = MulDiv(21, dpi, 72);
        expect(w.panelW_ > 0 && w.panelH_ > 0, "面板宽高有效");
        (void)prefix;

        const int pad = MulDiv(8, dpi, 72);
        const int rightMargin = w.panelW_ - w.settingsRect_.right;
        expect(rightMargin == pad, "设置槽位右缘距面板右缘 == padding(8pt)");
        expect(w.settingsRect_.right <= w.panelW_ && w.settingsRect_.left >= 0,
               "设置槽位完整落在面板内");

        if (expectPager) {
            expect(w.pagerCapRect_.right > w.pagerCapRect_.left, "多页显示分页胶囊");
            expect(!rectsOverlap(w.pagerCapRect_, w.settingsRect_),
                   "分页胶囊与设置滑杆槽位互不重叠（核心回归：旧版 D2D 把齿轮画进胶囊下）");
            expect(w.pagerCapRect_.right < w.settingsRect_.left, "分页胶囊位于设置齿轮左侧");
            expect(w.dividerX_ < w.pagerCapRect_.left, "分割线位于分页胶囊左侧");
        } else {
            expect(w.pagerCapRect_.right == w.pagerCapRect_.left, "单页/loading 不显示分页胶囊");
            expect(w.dividerX_ < w.settingsRect_.left, "单页分割线位于设置槽位左侧");
        }

        bool allLeftOfDivider = true;
        bool rowHeightOk = true;
        for (const auto& it : w.items_) {
            if (it.itemRect.right > w.dividerX_) allLeftOfDivider = false;
            if ((it.textRect.bottom - it.textRect.top) != expectedTextH) rowHeightOk = false;
        }
        expect(allLeftOfDivider, "所有候选内容都在分割线左侧（不压字）");
        expect(rowHeightOk, "所有文字行框高 == 21pt");

        RECT cr{};
        GetClientRect(w.hwnd(), &cr);
        const int expOuterW = w.panelW_ + w.shadow_.left + w.shadow_.right;
        const int expOuterH = w.panelH_ + w.shadow_.top + w.shadow_.bottom;
        expect((cr.right - cr.left) == expOuterW && (cr.bottom - cr.top) == expOuterH,
               "窗口客户区尺寸与面板尺寸+阴影留白一致");

        // 像素级断言（D2D 分层帧捕获可用时）：齿轮像素画在 settingsRect 内、分页胶囊左侧分隔间隙无齿轮残留、
        // 位图左上角透明（圆角 alpha 生效，无 CS_DROPSHADOW 直角硬块）。
        if (w.d2d_ != nullptr && !g_capturedFrame.empty() &&
            g_capturedW == expOuterW && g_capturedH == expOuterH) {
            auto pxAt = [&](int x, int y) -> const unsigned char* {
                return g_capturedFrame.data() + (static_cast<size_t>(y) * expOuterW + x) * 4;
            };
            const int ox = w.shadow_.left, oy = w.shadow_.top;
            // 1) settingsRect 内一定有非面板底色、非透明的高对比笔画像素（双滑杆图标确实画在这）
            int gearPixelsInSlot = 0;
            for (int y = oy + w.panelH_ * 25 / 100; y < oy + w.panelH_ * 75 / 100; ++y) {
                for (int x = ox + w.settingsRect_.left + 4; x < ox + w.settingsRect_.right - 4; ++x) {
                    const unsigned char* p = pxAt(x, y);
                    if (p[3] > 200 && !(p[0] > 235 && p[1] > 235 && p[2] > 235)) {
                        // 非纯白且 alpha 高的像素（浅色模式下 pageColor 滑杆轨道/旋钮）
                        gearPixelsInSlot++;
                    }
                }
            }
            expect(gearPixelsInSlot > 0, "像素验证：设置双滑杆图标确实绘制在 settingsRect 槽位内");

            if (expectPager && w.pagerCapRect_.right > w.pagerCapRect_.left) {
                // 2) 分割线右侧到分页胶囊左缘之间的间隙内不应有深色/滑杆色残留（旧版齿轮错画在此处会露出半截轨道）
                const int gx0 = ox + w.dividerX_ + MulDiv(3, dpi, 72);
                const int gx1 = ox + w.pagerCapRect_.left - MulDiv(3, dpi, 72);
                int strayDark = 0;
                if (gx1 > gx0) {
                    for (int y = oy + w.panelH_ * 30 / 100; y < oy + w.panelH_ * 70 / 100; ++y) {
                        for (int x = gx0; x < gx1; ++x) {
                            const unsigned char* p = pxAt(x, y);
                            if (p[3] > 150 && p[0] < 200) ++strayDark;  // BGR 蓝通道低=非白背景
                        }
                    }
                }
                expect(strayDark == 0, "像素验证：分割线至分页胶囊间隙干净无齿轮残留");
            }
            const unsigned char* corner = pxAt(0, 0);
            expect(corner[3] == 0, "像素验证：分层窗口外角像素 alpha==0（无直角硬阴影）");
        }
    }

    static RECT settingsRect(const CandidateWindow& w) { return w.settingsRect_; }
    static RECT pagerRect(const CandidateWindow& w) { return w.pagerCapRect_; }
    static RECT itemRect(const CandidateWindow& w, size_t i) { return w.items_[i].itemRect; }
    static bool hasShadowMargin(const CandidateWindow& w) { return w.shadow_.left > 0; }
    static int shadowLeft(const CandidateWindow& w) { return w.shadow_.left; }
    static int shadowTop(const CandidateWindow& w) { return w.shadow_.top; }
    static int panelHeight(const CandidateWindow& w) { return w.panelH_; }
};

namespace {

void clickPanel(CandidateWindow& w, int px, int py) {
    CandidateWindowTestAccess::clickPanel(w, px, py);
}

void runSuite(HINSTANCE hinst, const char* modeName) {
    std::printf("== 后端模式: %s ==\n", modeName);
    FakeHost host;
    CandidateWindow w;
    w.setActiveGate(true);

    POINT anchor{200, 200};
    w.show(hinst, anchor, 20, makeComp(0, 4, true), &host);
    CandidateWindowTestAccess::checkLayout(w, "多页-首页", true);

    RECT sr = CandidateWindowTestAccess::settingsRect(w);
    RECT cap = CandidateWindowTestAccess::pagerRect(w);
    int midX = cap.left + (cap.right - cap.left) / 2;

    clickPanel(w, centerX(sr), centerY(sr));
    expect(host.settingsCount == 1, "点击最右设置滑杆位置触发 showSettingsWindow");
    expect(host.flipNext == 0 && host.flipPrev == 0 && host.lastSelected == -1,
           "点击设置滑杆不误触翻页或候选点选");

    clickPanel(w, (midX + cap.right) / 2, centerY(cap));
    expect(host.flipNext == 1, "点击胶囊右半触发翻下一页");

    RECT item2 = CandidateWindowTestAccess::itemRect(w, 2);
    clickPanel(w, centerX(item2), centerY(item2));
    expect(host.lastSelected == 2, "点击第 3 个候选词触发 selectCandidateByIndex(2)");

    // 首页左半不可用：不翻上一页（未命中可用箭头区，按空白区契约收起候选窗）
    clickPanel(w, (cap.left + midX) / 2, centerY(cap));
    expect(host.flipPrev == 0, "首页点击胶囊左半（不可用方向）不翻上一页");

    w.show(hinst, anchor, 20, makeComp(1, 4, false), &host);
    CandidateWindowTestAccess::checkLayout(w, "多页-中间页", true);
    sr = CandidateWindowTestAccess::settingsRect(w);
    cap = CandidateWindowTestAccess::pagerRect(w);
    midX = cap.left + (cap.right - cap.left) / 2;
    int prevBefore = host.flipPrev;
    clickPanel(w, (cap.left + midX) / 2, centerY(cap));
    expect(host.flipPrev == prevBefore + 1, "中间页点击胶囊左半触发翻上一页");
    // 中间页齿轮位置仍然可点（不跟胶囊抢事件）
    clickPanel(w, centerX(sr), centerY(sr));
    expect(host.settingsCount == 2, "多页中间页点击最右齿轮依然正常打开设置");

    w.show(hinst, anchor, 20, makeComp(3, 4, true), &host);
    CandidateWindowTestAccess::checkLayout(w, "多页-末页", true);
    cap = CandidateWindowTestAccess::pagerRect(w);
    midX = cap.left + (cap.right - cap.left) / 2;
    int nextBefore = host.flipNext;
    clickPanel(w, (midX + cap.right) / 2, centerY(cap));
    expect(host.flipNext == nextBefore, "末页点击胶囊右半（不可用方向）不翻下一页");

    w.show(hinst, anchor, 20, makeComp(0, 1, true), &host);
    CandidateWindowTestAccess::checkLayout(w, "单页", false);
    sr = CandidateWindowTestAccess::settingsRect(w);
    int scBefore = host.settingsCount;
    clickPanel(w, centerX(sr), centerY(sr));
    expect(host.settingsCount == scBefore + 1, "单页模式点击最右设置滑杆仍正常打开设置");

    w.showLoading(hinst, anchor, 20, &host);
    CandidateWindowTestAccess::checkLayout(w, "loading", false);

    if (CandidateWindowTestAccess::hasShadowMargin(w)) {
        const LRESULT outside = SendMessageW(w.hwnd(), WM_NCHITTEST, 0,
                                             screenLParam(w.hwnd(), 2, 2));
        expect(outside == HTTRANSPARENT, "阴影留白区 WM_NCHITTEST 返回 HTTRANSPARENT（鼠标穿透）");
        const LRESULT inside = SendMessageW(w.hwnd(), WM_NCHITTEST, 0,
                                            screenLParam(w.hwnd(), CandidateWindowTestAccess::shadowLeft(w) + 20,
                                                         CandidateWindowTestAccess::shadowTop(w) + CandidateWindowTestAccess::panelHeight(w) / 2));
        expect(inside == HTCLIENT, "面板内 WM_NCHITTEST 返回 HTCLIENT");
    }
    w.destroy();
}

}  // namespace


static bool saveBmpComposite(const std::wstring& path, bool dark) {
    if (g_capturedFrame.empty() || g_capturedW <= 0 || g_capturedH <= 0) return false;
    const int w = g_capturedW, h = g_capturedH;
    // 合成到纯色背景（浅色 #F4F7FB，深色 #131E33），输出 24bpp BMP
    const int stride = ((w * 3 + 3) / 4) * 4;
    BITMAPFILEHEADER bfh{};
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + stride * h;
    BITMAPINFOHEADER bih{};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = w;
    bih.biHeight = h;  // bottom-up
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = stride * h;
    HANDLE hf = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    WriteFile(hf, &bfh, sizeof(bfh), &written, nullptr);
    WriteFile(hf, &bih, sizeof(bih), &written, nullptr);
    const unsigned int br = dark ? 0x13 : 0xF4;
    const unsigned int bg = dark ? 0x1E : 0xF7;
    const unsigned int bb = dark ? 0x33 : 0xFB;
    std::vector<unsigned char> row(stride);
    for (int y = h - 1; y >= 0; --y) {
        std::memset(row.data(), 0, row.size());
        for (int x = 0; x < w; ++x) {
            const unsigned char* p = g_capturedFrame.data() + (static_cast<size_t>(y) * w + x) * 4;
            const unsigned int a = p[3];
            row[x * 3 + 0] = static_cast<unsigned char>((p[0] + bb * (255 - a) / 255) > 255 ? 255 : p[0] + bb * (255 - a) / 255);
            row[x * 3 + 1] = static_cast<unsigned char>((p[1] + bg * (255 - a) / 255) > 255 ? 255 : p[1] + bg * (255 - a) / 255);
            row[x * 3 + 2] = static_cast<unsigned char>((p[2] + br * (255 - a) / 255) > 255 ? 255 : p[2] + br * (255 - a) / 255);
        }
        WriteFile(hf, row.data(), stride, &written, nullptr);
    }
    CloseHandle(hf);
    return true;
}

int candidateWindowTestMain(HINSTANCE hinst) {
    SetProcessDPIAware();
    runSuite(hinst, "Direct2D 主路径");

    {
        std::printf("== 后端模式: GDI 回退路径 ==\n");
        FakeHost host;
        CandidateWindow w;
        w.setActiveGate(true);
        w.showLoading(hinst, POINT{200, 200}, 20, &host);
        w.disableD2D();
        w.show(hinst, POINT{200, 200}, 20, makeComp(0, 4, true), &host);
        CandidateWindowTestAccess::checkLayout(w, "GDI 多页", true);
        expect(g_gdiPaintCount > 0, "GDI 回退模式确实执行到 GDI 绘制主体（非提前 return 的空白窗）");
        expect(!CandidateWindowTestAccess::hasShadowMargin(w), "GDI 回退模式阴影留白为 0");
        RECT sr = CandidateWindowTestAccess::settingsRect(w);
        clickPanel(w, centerX(sr), centerY(sr));
        expect(host.settingsCount == 1, "GDI 回退点击最右设置滑杆触发 showSettingsWindow");
        w.destroy();
    }

    {
        chaoset::layout::ShadowLayer layers[64];
        const int n = chaoset::layout::buildShadowLayers(100.0f, 10.0f, 0.25f, layers, 64);
        expect(n == 64, "阴影层数受控且非零");
        float accum = 0.0f;
        bool monotonic = true;
        bool inRange = true;
        for (int i = 0; i < n; ++i) {
            if (layers[i].alpha < 0.0f || layers[i].alpha > 1.0f) inRange = false;
            if (i > 0 && layers[i].expandDip >= layers[i - 1].expandDip) monotonic = false;
            accum = 1.0f - (1.0f - layers[i].alpha) * (1.0f - accum);
        }
        expect(monotonic && inRange, "阴影层外扩半径严格递减且各层 alpha ∈ [0,1]");
        expect(layers[0].alpha < 0.01f, "最外圈阴影 alpha 趋近 0（无窗口边缘截断硬边）");
        // 最后一层采样点 mid = 0.5*step = (100/64)*0.5 = 0.78125 DIP，递推合成 alpha 应精确贴合其目标 alpha
        const float expectedAtInner = chaoset::layout::shadowTargetAlpha(100.0f / 64.0f * 0.5f, 10.0f, 0.25f);
        expect(std::abs(accum - expectedAtInner) < 0.002f,
               "多层 SourceOver 递推合成 alpha 精确贴合高斯目标曲线（误差 < 0.002）");
        const auto smOff = chaoset::layout::shadowMargins(192, false);
        expect(smOff.left == 0 && smOff.bottom == 0, "禁用阴影时留白全 0");
        const auto smOn = chaoset::layout::shadowMargins(96, true);
        expect(smOn.left > 0 && smOn.bottom > smOn.top, "启用阴影时底部留白容纳向下偏移");
    }

    std::printf("\n候选窗运行期测试汇总: %d 项断言, 失败 %d 项 -> %s\n",
                g_checks, g_failures, g_failures == 0 ? "PASS" : "FAIL");
    return g_failures == 0 ? 0 : 1;
}

}  // namespace chaoset::win

// 导出指定 DPI 上下文下各状态的渲染图（--dump <输出目录> 模式，供 PR 证据使用）
static int runDump(const wchar_t* outDir) {
    using namespace chaoset::win;
    g_failures = 0;
    for (int dark = 0; dark < 2; ++dark) {
        g_testDark = dark != 0;
        for (int mode = 0; mode < 3; ++mode) {  // 0 多页 / 1 单页 / 2 loading
            CandidateWindow w;
            w.setActiveGate(true);
            FakeHost host;
            POINT anchor{400, 300};
            if (mode == 2) {
                w.showLoading(GetModuleHandleW(nullptr), anchor, 20, &host);
            } else {
                chaoset::Comp c = makeComp(mode == 0 ? 2 : 0, mode == 0 ? 5 : 1, true);
                // 第 1、2 项都标记学习以展示星号对比
                if (c.candidates.size() > 1) c.candidates[1].fromUser = true;
                w.show(GetModuleHandleW(nullptr), anchor, 20, c, &host);
            }
            CandidateWindowTestAccess::forcePaint(w);
            const wchar_t* modeTag = mode == 0 ? L"multi" : (mode == 1 ? L"single" : L"loading");
            wchar_t path[MAX_PATH];
            swprintf_s(path, L"%s\\win_%ls_%ls.bmp", outDir, dark ? L"dark" : L"light", modeTag);
            if (!saveBmpComposite(path, dark != 0)) {
                std::fwprintf(stderr, L"FAIL save %s\n", path);
                ++g_failures;
            } else {
                wprintf(L"saved %s (%dx%d)\n", path, g_capturedW, g_capturedH);
            }
            w.destroy();
        }
    }
    return g_failures == 0 ? 0 : 1;
}

int wmain(int argc, wchar_t** argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int rc = 0;
    if (argc >= 3 && std::wcscmp(argv[1], L"--dump") == 0) {
        CreateDirectoryW(argv[2], nullptr);
        rc = runDump(argv[2]);
    } else {
        rc = chaoset::win::candidateWindowTestMain(GetModuleHandleW(nullptr));
    }
    CoUninitialize();
    return rc;
}
