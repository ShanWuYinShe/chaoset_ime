// 候选词悬浮窗（Windows Direct2D 分层绘制 + GDI 回退）实现；声明与职责说明见 candidate_window.hpp。
//
// 从 win32.cpp 拆出（wave1 续）：本 TU 不 include/引用 TIP 类型，对 TIP 的唯一
// 接触是 CandidateWindowHost 抽象接口。叶子依赖见头文件注释与
// docs/architecture.md §3.1。

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <wingdi.h>
#include <uiautomationcore.h>     // UIA 类型（无障碍宿主 provider，2026-10-31）
#include <uiautomationcoreapi.h>  // UiaHostProviderFromHwnd / UiaReturnRawElementProvider

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "candidate_layout.hpp"
#include "candidate_d2d.hpp"
#include "candidate_window.hpp"
#include "config.hpp"
#include "core.hpp"
#include "diagnostics.hpp"
#include "theme.hpp"
#include "winutil.hpp"

namespace chaoset::win {

namespace {

// 无障碍（2026-10-31，基础能力）：候选窗处理 WM_GETOBJECT，向屏幕阅读器返回
// **UIA 宿主 provider**（窗口级：名称/控件类型/位置）。逐条候选的 UIA 子项
// 需要自定义 IRawElementProviderSimple/Fragment，留待 Windows 真机验收后再做。
//
// 动态加载 uiautomationcore.dll：不给 DLL 增加静态导入依赖（精简/旧系统没有
// 该 DLL 时输入法仍可正常使用；只有屏幕阅读器查询时才走这里）。
using UiaHostProviderFromHwndFn = HRESULT(WINAPI*)(HWND, IRawElementProviderSimple**);
using UiaReturnRawElementProviderFn = LRESULT(WINAPI*)(HWND, WPARAM, LPARAM, IRawElementProviderSimple*);
static UiaHostProviderFromHwndFn g_uiaHostProviderFromHwnd = nullptr;
static UiaReturnRawElementProviderFn g_uiaReturnRawElementProvider = nullptr;

// GetProcAddress 返回签名未知的 FARPROC，直接 reinterpret_cast 到具体导出
// 函数指针会触发 mingw -Wall 的 -Wcast-function-type（构建基线要求零警告）。
// 先经 void* 中转再转目标签名与直接转换语义等价（Win32 ABI 下函数指针与
// 数据指针同宽，实际签名由调用方按导出文档保证），不屏蔽/降级任何告警。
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

// 两次 show 的候选集合是否相同（页内预选归零判据）：输入串/页码/候选文本与
// 学习标记都参与比较。比较对象是「上一帧已显示的 comp_」与「本次要显示的
// comp」，与 TIP 的 comp_ 无关。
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

}  // namespace

// 当前存活的候选窗口数量。用于 DllCanUnloadNow —— 候选窗的窗口过程指向
// 本 DLL 内的代码，只要还开着窗口就不能让宿主 FreeLibrary（否则下一次
// WM_PAINT 会跳到已卸载内存，崩掉 explorer / TextInputHost）。
 volatile LONG g_liveCandidateWindows = 0;

CandidateWindow::CandidateWindow() = default;

CandidateWindow::~CandidateWindow() { destroy(); }


HWND CandidateWindow::hwnd() const { return hwnd_; }


// 设置候选窗 owner（宿主窗口）。窗口已创建时用 GWLP_HWNDPARENT 改 owner
// （SetWindowLongPtr(hwnd, GWLP_HWNDPARENT) 的语义就是 SetWindowLong 的
// owner 设置，不是父窗口——WS_POPUP 窗口没有父窗口）。
// 必须在 show() 之前设置才能作用于 CreateWindowExW；已创建时改 owner
// 会重建 z 序关系，同样有效。
void CandidateWindow::setOwner(HWND owner) {
    if (owner == ownerHwnd_) return;
    ownerHwnd_ = owner;
    if (hwnd_ != nullptr && IsWindow(hwnd_)) {
        SetLastError(0);
        const LONG_PTR prev = SetWindowLongPtrW(hwnd_, GWLP_HWNDPARENT,
                                                reinterpret_cast<LONG_PTR>(owner));
        // SetWindowLongPtr 返回旧值；失败时返回 0 且 GetLastError 非 0
        //（跨线程/跨完整性级别 owner 可能被拒）。真机排障需要这条日志：
        // owner 没设上时开始菜单/搜索仍会看不到候选窗。
        if (prev == 0 && GetLastError() != 0 && diagBudget()) {
            diagPrintf(L"tsf.log", "candidate setOwner FAILED err=%lu owner=%p\n",
                       static_cast<unsigned long>(GetLastError()),
                       reinterpret_cast<void*>(owner));
        }
    }
}


// 外部（TIP）设置：当前输入法是否真的处于激活状态。非激活时**任何**显示
// 请求都必须被拒绝——候选窗是 WS_EX_TOPMOST 且要接收鼠标点选，绝不能
// 在后台留着挡住别的应用。2026-11-06 用户反馈「鼠标点系统设置/开始菜单
// 无效」：TOPMOST 窗口没及时隐藏就会吃掉点击。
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
    // owner 连带销毁后先统一回收，再按新建窗口解析锚点与 DPI 模式。
    if (hwnd_ != nullptr && !IsWindow(hwnd_)) onWindowDestroyed();
    // 锚点先转物理屏幕坐标（宿主窗口为空时尝试前台窗口作参考句柄）；转不了则保持宿主上下文。
    POINT anchor = pt;
    const HWND hostWnd = host != nullptr ? host->anchorHostWindow() : nullptr;
    if (hwnd_ != nullptr && IsWindow(hwnd_)) {
        if (physicalDpi_ && !toPhysicalScreenPoint(hostWnd, &anchor)) anchor = pt;
    } else {
        POINT physical = pt;
        physicalDpi_ = ScopedPerMonitorDpi::available() &&
                       toPhysicalScreenPoint(hostWnd, &physical);
        if (physicalDpi_) anchor = physical;
    }
    targetPos_ = anchor;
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
    if (!activeGate_ || comp.candidates.empty()) {
        hide();
        return;
    }
    // 候选集合/页码/输入串变化时页内预选归零；移动预选走 moveSelection，不触发 show。
    const bool keepSelection = sameCandidateSet(comp_, comp);
    const bool dark = cachedDarkTheme();
    if (!loading_ && keepSelection && hwnd_ != nullptr && IsWindow(hwnd_) &&
        IsWindowVisible(hwnd_) && tip_ == host && targetPos_.x == pt.x &&
        targetPos_.y == pt.y && targetLineHeight_ == lineH && lastDark_ == dark &&
        !items_.empty()) {
        return;  // 候选/锚点/主题/可见态全部一致：跳过 GDI 重排与整窗重绘
    }
    loading_ = false;
    comp_ = comp;
    if (!keepSelection) selectedIndex_ = 0;
    if (!beginShow(hinst, pt, lineH, host, dark)) return;

    layoutAndPosition();
    refreshWindow();
    if (!IsWindowVisible(hwnd_)) ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
}

void CandidateWindow::showLoading(HINSTANCE hinst, POINT pt, int lineH, CandidateWindowHost* host) {
    if (!activeGate_) {
        hide();
        return;
    }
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
    refreshWindow();
    if (!IsWindowVisible(hwnd_)) ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
}

void CandidateWindow::hide() {
    if (contextMenuTracking_) return;  // 菜单模态跟踪期间阻止误杀候选窗
    gearPressed_ = false;
    pressedItemIndex_ = -1;
    chevronPressed_ = 0;
    // 收起即丢弃页内预选与布局缓存：下次 show 重新布局后从第一项开始。
    selectedIndex_ = 0;
    loading_ = false;
    lastRealWinW_ = 0;
    loadingDotRect_ = {};
    lastWindowRect_ = {};
    pagerCapRect_ = {};
    chevronUpRect_ = {};
    chevronDownRect_ = {};
    dividerX_ = 0;
    settingsRect_ = {};
    items_.clear();
    if (hwnd_ != nullptr && IsWindow(hwnd_)) {
        ShowWindow(hwnd_, SW_HIDE);
    }
}


// ---- 页内预选：状态由候选窗持有，TIP 经这些方法移动/读取 ----

int CandidateWindow::selectedIndex() const {
    if (items_.empty()) return 0;
    if (selectedIndex_ < 0) return 0;
    const int last = static_cast<int>(items_.size()) - 1;
    return selectedIndex_ > last ? last : selectedIndex_;
}


int CandidateWindow::itemCount() const { return static_cast<int>(items_.size()); }


// 页内移动。返回 false 表示已到页首/页尾——调用方（TIP）据此决定是否
// 翻上一页/下一页并在新页里选末项/首项。
bool CandidateWindow::moveSelection(int delta) {
    if (delta == 0 || items_.empty()) return false;
    const int next = selectedIndex_ + delta;
    if (next < 0 || next >= static_cast<int>(items_.size())) return false;
    selectedIndex_ = next;
    refreshWindow();
    return true;
}


// 跨页后指定新的页内序号（内部钳制到已布局的可见项）。
void CandidateWindow::setSelectedIndex(int index) {
    if (items_.empty()) {
        selectedIndex_ = 0;
        return;
    }
    int clamped = index < 0 ? 0 : index;
    const int last = static_cast<int>(items_.size()) - 1;
    if (clamped > last) clamped = last;
    if (clamped == selectedIndex_) return;
    selectedIndex_ = clamped;
    refreshWindow();
}


void CandidateWindow::destroy() {
    if (contextMenuTracking_) return;  // 菜单跟踪期间禁止销毁
    if (hwnd_ != nullptr) {
        // 主动销毁走 DestroyWindow：WM_NCDESTROY 里统一回收（见
        // onWindowDestroyed），避免这里和窗口过程各减一次计数。
        // DestroyWindow 失败（跨线程等）时兜底回收，防止计数泄漏。
        if (!IsWindow(hwnd_) || !DestroyWindow(hwnd_)) onWindowDestroyed();
    }
    tip_ = nullptr;
}


// 窗口被销毁时统一回收：无论是我们主动 DestroyWindow，还是 owner 宿主
// 窗口销毁时系统连带销毁 owned 候选窗（2026-10-31 审计 A1）。此前
// WM_DESTROY 是空 case，owner 连带销毁路径不会清 hwnd_、也不递减
// g_liveCandidateWindows——同一 TIP 线程内关掉一个窗口再到另一个窗口
// 打字时，ensureWindow 会重建窗口并再次 ++，计数永久 >0，
// DllCanUnloadNow 恒 S_FALSE（升级时旧 DLL 无法卸载）。
void CandidateWindow::onWindowDestroyed() {
    d2d_.reset();
    physicalDpi_ = false;
    panelW_ = 0;
    panelH_ = 0;
    shadow_ = {};
    if (hwnd_ != nullptr) {
        hwnd_ = nullptr;
        // 窗口过程已失效，此时才允许 DLL 被卸载（见 DllCanUnloadNow）
        InterlockedDecrement(&g_liveCandidateWindows);
    }
    // 清掉裸指针，避免窗口已销毁却仍被引用（审查指出的悬垂风险）
    tip_ = nullptr;
}


// 候选窗按**锚点（光标）所在显示器**的 DPI 布局，而不是主屏 DPI：
// 混合 DPI 多屏下候选窗落到副屏时尺寸/字号才正确（2026-10-31）。
int CandidateWindow::getDpi() const { return layoutDpi_ > 0 ? layoutDpi_ : systemDpi(); }


// 候选窗统一以 **pt** 为布局单位：MulDiv(pt, dpi, 72)，与 macOS
// CandidatePanel.Layout 的 pt 值 1:1（2026-10-30 三端一致性整改 A1）。
//
// 历史：字号一直用 MulDiv(v,dpi,72)（pt→px），而间距/键帽/圆角/最大宽
// 用 MulDiv(v,dpi,96)（px@96）——同一面板两套换算基准，Windows 上「字
// 一样大、留白和键帽小 25%」，最大宽只有 macOS 的 0.75（候选更容易被
// 丢弃/截断）。现在全部改成 pt，各 DPI 下的实际像素值（MulDiv 四舍五入）：
//
//   参数             pt    96dpi  120dpi  144dpi  192dpi
//   padding           8     11      13      16      21
//   firstPadLeft     10     13      17      20      27
//   itemPadX          0      0       0       0       0
//   gap              14     19      23      28      37
//   chipPadX          4      5       7       8      11
//   chipPadY          2      3       3       4       5
//   pillMargin        2      3       3       4       5
//   pagerCapW        68     91      113     136     181
//   pagerCapH        24     32      40      48      64
//   pagerSideGap     10     13      17      20      27
//   gearBoxW         28     37      47      56      75
//   panelRadius      10     27      33      40      53（RoundRect 传直径 20pt）
//   textH            21     28      35      42      56
//   chipH            17     23      28      34      45
//   maxWidth        720    960    1200    1440    1920
//   minWidth        104    139     173     208     277
//   caret gap         6      8      10      12      16
//
// 截断判定统一用「内容宽度上限」的 pt 换算值，与 mac 同口径。
int CandidateWindow::pt(int v, int dpi) { return MulDiv(v, dpi, 72); }


bool CandidateWindow::isInteractiveArea() const {
    ScopedPerMonitorDpi dpiGuard(physicalDpi_);
    POINT pt;
    if (GetCursorPos(&pt) && hwnd_ != nullptr && IsWindow(hwnd_)) {
        ScreenToClient(hwnd_, &pt);
        pt = toPanelPoint(pt.x, pt.y);
        for (const auto& it : items_) {
            if (PtInRect(&it.itemRect, pt)) return true;
        }
        // 两枚翻页箭头各自的命中区（不可用方向不注册矩形，点空白处无效）。
        if (PtInRect(&chevronUpRect_, pt) || PtInRect(&chevronDownRect_, pt)) return true;
        // 齿轮也算可点区域：悬停显示手型光标，与翻页/候选一致。
        if (PtInRect(&settingsRect_, pt)) return true;
    }
    return false;
}


void CandidateWindow::ensureWindow(HINSTANCE hinst) {
    if (hwnd_ != nullptr) {
        if (IsWindow(hwnd_)) return;
        // 句柄失效：owner 宿主窗口销毁时 owned 候选窗被系统连带销毁。
        // 先归还计数再重建，否则每重建一次计数 +1（2026-10-31 审计 A1）。
        onWindowDestroyed();
    }

    // Direct2D/DirectWrite 分层后端：动态加载；初始化失败保持现有 GDI 路径。
    d2d_.reset();
    auto d2d = std::make_unique<CandidateD2DPainter>();
    if (d2d->initialize()) d2d_ = std::move(d2d);
    ScopedPerMonitorDpi dpiGuard(physicalDpi_);

    const std::wstring cls = windowClassName(L"ChaosetCandidateWndClass", hinst);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    // 不注册 CS_DROPSHADOW：DWM 对带圆角的分层窗口仍按外接矩形投生硬直角阴影。
    // 柔和阴影由 candidate_d2d.cpp 在分层位图内用多层圆角矢量叠加绘制。
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = CandidateWndProc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = cls.c_str();
    // 注册失败原因此前被丢弃。ERROR_CLASS_ALREADY_EXISTS 属正常复用
    // （同名类已由本模块注册），其它错误码则意味着窗口注定创建失败。
    if (RegisterClassExW(&wc) == 0 && diagBudget()) {
        const DWORD err = GetLastError();
        if (err != ERROR_CLASS_ALREADY_EXISTS) {
            diagPrintf(L"tsf.log", "RegisterClassEx failed err=%lu\n",
                       static_cast<unsigned long>(err));
        }
    }

    // 层级设计（三端对照，2026-10-28 复核）：候选窗保持 TOPMOST——
    // 微软自带拼音与搜狗等输入法的候选窗同样是置顶 popup。Windows 的
    // 下拉菜单是系统模态的 topmost popup，弹出时位于 Z 序最顶端且
    // 独占鼠标（模态菜单循环），候选窗 frame 即使重叠也不会拦截菜单
    // 点击——与 macOS 不同（NSPanel.popUpMenu 层级会真的压住菜单栏
    // 拦截点击，macOS 端因此降级为 floating）。去掉 TOPMOST 会让
    // 候选窗被宿主文档窗口盖住，不可行。
    // 全链路防拦截：WS_EX_NOACTIVATE 不抢焦点 + 失焦即收候选窗
    // （OnSetFocus(FALSE)），点击其它应用时候选窗先收起再切换。
    //
    // **owner 窗口**（2026-10-30 开始菜单排障）：owner 此前恒为 nullptr，
    // 候选窗是无主顶层窗口，仅靠 WS_EX_TOPMOST 维持可见性。普通桌面宿主
    // （记事本/浏览器/终端）够用，但 Windows 11 开始菜单/搜索这类**沉浸式
    // band** 窗口自带独立 z 序层级，无主 topmost 窗口会被压在整个 band 之下。
    // 实机取证（2026-10-30 用户机器枚举）：SearchApp 里候选窗根本不存在，
    // 而 firefox/WindowsTerminal 里存在且 Owner=0x0——说明 owner 缺失与
    // 「只有沉浸式宿主看不到」高度相关。
    // owner 设为宿主窗口后，owned window 恒在其 owner 之上，可跨 band 显示
    //（微软拼音与搜狗候选窗同样以宿主窗口为 owner）。
    // **不要**在这里兜底取 GetForegroundWindow()（2026-11-05 实机根因）：
    // 对普通宿主 popupOwner() 返回 nullptr，旧代码这里又回退到前台窗口，
    // 等于绕过了「只给沉浸式 shell 宿主设 owner」的规则。带 owner 的
    // TOPMOST 窗口一显示就会把 owner 所在窗口组抬到前面——Chrome/Firefox
    // 多窗口时表现为「按 Shift 后另一个窗口弹上来，焦点却不变」。
    // 实机证据：chrome pid=5372 的 candidate shown ownpid=5372（本进程窗口），
    // 而同进程的 toast shown ownpid=0（提示条没有这条兜底，所以不弹）。
    HWND owner = ownerHwnd_;
    if (owner == nullptr || !IsWindow(owner)) owner = popupOwner();
    const DWORD exStyle = WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE |
                          (d2d_ ? WS_EX_LAYERED : 0);
    hwnd_ = CreateWindowExW(
        exStyle,
        cls.c_str(),
        L"Chaoset 候选",
        WS_POPUP,
        0, 0, 0, 0,
        owner, nullptr, hinst, nullptr
    );
    if (hwnd_ != nullptr) {
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        // 窗口过程现在指向本 DLL 的代码：只要它还活着，DLL 就不能被卸载
        InterlockedIncrement(&g_liveCandidateWindows);
        // Windows 11：申请 DWM 抗锯齿圆角（成功则布局不再套锯齿 GDI region，
        // 圆角与系统阴影由 DWM 呈现；Win10 申请失败保持 SetWindowRgn 旧路径）。
        dwmRounded_ = setDwmRoundedCorners(hwnd_);
    }
}


LRESULT CALLBACK CandidateWindow::CandidateWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    CandidateWindow* self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == associateChangedMessage()) {
        if (self != nullptr) self->onAssociateChanged();
        return 0;
    }
    switch (msg) {
        case WM_GETOBJECT:
            // 屏幕阅读器（Narrator/NVDA）查询窗口无障碍对象：返回 UIA 宿主
            // provider（窗口级）。只处理根对象 id；其它对象交给 DefWindowProc。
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
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            if (self != nullptr) {
                self->onPaint(hwnd);
                return 0;
            }
            break;
        case WM_NCHITTEST:
            // D2D 分层窗四周外扩了柔和阴影留白：落在面板外的透明阴影区返回
            // HTTRANSPARENT 让鼠标穿透到下方窗口（不挡下方按钮，也不误触发空白收起）；
            // 面板内统一返回 HTCLIENT（避免系统把顶部边缘当非客户区拖动）。
            if (self != nullptr && self->d2d_ != nullptr) {
                POINT cp{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
                if (ScreenToClient(hwnd, &cp) && !self->inPanelClient(cp.x, cp.y)) {
                    return HTTRANSPARENT;
                }
            }
            return HTCLIENT;
        case WM_LBUTTONDOWN:
            if (self != nullptr) {
                const POINT p = self->toPanelPoint(static_cast<short>(LOWORD(lParam)),
                                                   static_cast<short>(HIWORD(lParam)));
                self->onLButtonDown(p.x, p.y);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            // 左键的全部动作（点选候选/翻页/设置齿轮）都在抬起时触发；
            // 按下只记录命中目标（见 onLButtonDown/onLButtonUp）。
            if (self != nullptr) {
                const POINT p = self->toPanelPoint(static_cast<short>(LOWORD(lParam)),
                                                   static_cast<short>(HIWORD(lParam)));
                self->onLButtonUp(p.x, p.y);
                return 0;
            }
            break;
        case WM_RBUTTONUP:
            // 右键候选行 → 弹出「删除该词」菜单（macOS CandidatePanel 的
            // menu(for:) 同语义）。右键只走菜单，不触发左键点选/上屏。
            if (self != nullptr) {
                const POINT p = self->toPanelPoint(static_cast<short>(LOWORD(lParam)),
                                                   static_cast<short>(HIWORD(lParam)));
                self->onRButtonUp(p.x, p.y);
                return 0;
            }
            break;
        case WM_SETCURSOR:
            if (self != nullptr && self->isInteractiveArea()) {
                SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32649)));  // IDC_HAND
                return TRUE;
            }
            break;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            invalidateThemeCache();  // 主题切换：深色主题 TTL 缓存立即失效
            // 系统深浅色/主题切换：onPaint 每帧按 cachedDarkTheme() 取色，窗口不会
            // 自动重绘——立即失效重绘，避免候选窗保持旧配色直到下次输入。
            if (self != nullptr) self->refreshWindow();
            break;
        case WM_DPICHANGED:
            // 窗口跨屏（不同缩放）后重新布局：DPI 仍以锚点所在显示器为准。
            if (self != nullptr) {
                self->layoutAndPosition();
                self->refreshWindow();
            }
            break;
        case WM_NCDESTROY:
            // 主动销毁与 owner 连带销毁的统一回收点（见 onWindowDestroyed）。
            // 必须在 DefWindowProc 之前取 self（WM_NCDESTROY 之后 USERDATA 失效）。
            if (self != nullptr) self->onWindowDestroyed();
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}


void CandidateWindow::layoutAndPosition() {
    // 窗口布局/SetWindowPos/绘制必须在同一 DPI 上下文（PMv2 物理像素 ↔ dpiForPoint；
    // 非 PMv2 宿主虚拟坐标 ↔ systemDpi），否则高 DPI 下窗口会被 DWM 二次拉伸，字体发虚变形。
    ScopedPerMonitorDpi dpiGuard(physicalDpi_);
    const int dpi = physicalDpi_ ? dpiForPoint(targetPos_) : systemDpi();
    layoutDpi_ = dpi;
    int fontH = -MulDiv(15, dpi, 72);
    int idxFontH = -MulDiv(11, dpi, 72);
    HFONT fontNormal = CreateFontW(fontH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    HFONT fontIndex = CreateFontW(idxFontH, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);
    HGDIOBJ oldFont = SelectObject(memDC, fontNormal);

    // 排版参数（与 macOS Layout 1:1；统一 pt 口径，见 pt() 注释）
    const int pad = pt(8, dpi);
    const int firstPadLeft = pt(10, dpi);
    const int itemPadX = pt(0, dpi);   // 键帽左缘相对内容框内边距（统一为 0）
    const int gap = pt(14, dpi);
    const int chipPadX = pt(4, dpi);
    const int chipPadY = pt(2, dpi);
    const int pillMargin = pt(2, dpi);
    // 横向分页胶囊在左（68×24pt，内嵌 ‹ 3/12 ›），双滑杆设置齿轮固定最右（28pt）。
    const int pagerCapW = pt(68, dpi);
    const int gearBoxW = pt(28, dpi);
    const int pagerCapH = pt(24, dpi);
    const int pagerSideGap = pt(10, dpi);
    const int singleRightReserve = pt(56, dpi);
    const int multiRightReserve = pt(134, dpi);

    // 行高固定为 mac Layout.textH = ceil(fontSize*1.4) = 21pt（CJK 安全值，
    // 不随 GDI 西文字体 metrics 跳动，保证文字行框与蓝胶囊严格对齐）。
    // textH 固定为 mac Layout.textH = ceil(15*1.4) = 21pt（不随 GDI 字体行高度量跳动）；
    // 键帽高对齐 mac 实测 17pt（11pt 序号行高 13pt + 上下各 2pt）与 Slint 预览，避免键帽偏胖。
    const int textH = pt(21, dpi);
    int chipH = (std::max)(pt(17, dpi), pt(11, dpi) + chipPadY * 2);
    int contentH = (std::max)(textH, chipH);
    // 多行折行布局（2026-10-31 与 macOS CandidatePanel.layoutRows 对齐）：
    // 逐项测量 → candidate_layout.hpp 纯布局函数折行 → 回填各 rect。
    // 折行上限 3 行（mac Layout.maxRows）；第 3 行之后的候选不参与布局
    //（与 mac 一致：数字键仍可能选中不可见项，文档记录为已知边角）。
    items_.clear();

    // 面板最大内容宽度：按最宽多页右侧控制区预留（与 mac maxContent 同口径）。
    constexpr int kMaxWidthPt = 720;
    const int kMaxContentW = pt(kMaxWidthPt, dpi) - firstPadLeft - multiRightReserve;
    constexpr int kMaxRows = 3;  // mac Layout.maxRows
    const int lineSpacing = pt(4, dpi);  // mac Layout.lineSpacing
    const int minW = pad + singleRightReserve + pt(40, dpi);
    int winW = minW;
    int winH = (std::max)(pad * 2 + contentH, pt(20, dpi));
    settingsRect_ = RECT{winW - gearBoxW - pad, 0, winW - pad, winH};
    pagerCapRect_ = {};
    dividerX_ = settingsRect_.left - pagerSideGap;
    chevronUpRect_ = {};
    chevronDownRect_ = {};

    if (loading_) {
        selectedIndex_ = 0;
        SelectObject(memDC, fontNormal);
        SIZE szDots{};
        GetTextExtentPoint32W(memDC, L"...", 3, &szDots);
        const int totalW = firstPadLeft + szDots.cx + singleRightReserve;
        winW = (std::max)(totalW, minW);
        if (IsWindowVisible(hwnd_) && lastRealWinW_ > 0) winW = (std::max)(winW, lastRealWinW_);
        loadingDotRect_ = RECT{firstPadLeft, pad,
                               firstPadLeft + szDots.cx, pad + textH};
        settingsRect_ = RECT{winW - gearBoxW - pad, 0, winW - pad, winH};
        dividerX_ = settingsRect_.left - pagerSideGap;
    } else {
        const wchar_t* kEllipsis = L"…";
        std::vector<chaoset::layout::Box> boxes;
        std::vector<ItemPos> measured;
        boxes.reserve(comp_.candidates.size());
        measured.reserve(comp_.candidates.size());
        for (std::size_t i = 0; i < comp_.candidates.size(); ++i) {
            ItemPos item;
            item.index = static_cast<int>(i);
            item.isFirst = (i == 0);
            item.fromUser = comp_.candidates[i].fromUser;
            item.indexStr = std::to_wstring(i + 1);
            item.textStr = toWide(comp_.candidates[i].text);
            SelectObject(memDC, fontIndex);
            SIZE szIdx{};
            GetTextExtentPoint32W(memDC, item.indexStr.c_str(), static_cast<int>(item.indexStr.size()), &szIdx);
            SelectObject(memDC, fontNormal);
            SIZE szTxt{};
            GetTextExtentPoint32W(memDC, item.textStr.c_str(), static_cast<int>(item.textStr.size()), &szTxt);

            int markW = 0;
            if (item.fromUser) {
                SIZE szMark{};
                GetTextExtentPoint32W(memDC, L"*", 1, &szMark);
                markW = szMark.cx + pt(2, dpi);
            }
            int chipW = szIdx.cx + chipPadX * 2;
            int chipTextGap = (std::max)(pt(3, dpi), static_cast<int>(szIdx.cx * 45 / 100));
            // boxW 只含真实内容宽（键帽 + 间距 + 文本 + 星号），不混入 padX*2（与 mac 同契约）。
            const int maxRowContentW = kMaxContentW;
            const int itemW = chipW + chipTextGap + szTxt.cx + markW;
            if (itemW > maxRowContentW) {
                const int avail = (std::max)(
                    maxRowContentW - chipW - chipTextGap - markW, pt(20, dpi));
                if (szTxt.cx > avail) {
                    SIZE szEll{};
                    SelectObject(memDC, fontNormal);
                    GetTextExtentPoint32W(memDC, kEllipsis, 1, &szEll);
                    while (item.textStr.size() > 1) {
                        item.textStr.resize(item.textStr.size() - 1);
                        // 截断点不能落在代理对中间：CJK 扩展 B 等非 BMP 字被切出一个孤立
                        // 高代理时 DrawTextW 会画成方框／替换符。
                        if (!item.textStr.empty() && item.textStr.back() >= 0xD800 &&
                            item.textStr.back() <= 0xDBFF) {
                            item.textStr.resize(item.textStr.size() - 1);
                        }
                        GetTextExtentPoint32W(memDC, item.textStr.c_str(), static_cast<int>(item.textStr.size()), &szTxt);
                        if (szTxt.cx + szEll.cx <= avail) break;
                    }
                    item.textStr += kEllipsis;
                    GetTextExtentPoint32W(memDC, item.textStr.c_str(), static_cast<int>(item.textStr.size()), &szTxt);
                }
            }
            chaoset::layout::Box box{chipW, chipTextGap, szTxt.cx, markW};
            boxes.push_back(box);
            measured.push_back(std::move(item));
        }

        const auto rowsLayout = chaoset::layout::wrapRows(boxes, kMaxContentW, gap, contentH, kMaxRows);
        int rowCount = static_cast<int>(rowsLayout.rows.size());
        if (rowCount == 0) rowCount = 1;
        const int rowH = contentH + lineSpacing;
        int contentW = 0;
        for (const auto& row : rowsLayout.rows) contentW = (std::max)(contentW, row.width);
        winH = (std::max)(pad * 2 + rowCount * rowH - lineSpacing, pt(20, dpi));
        const int reserveW = comp_.pageCount > 1 ? multiRightReserve : singleRightReserve;

        std::size_t flat = 0;
        for (int r = 0; r < static_cast<int>(rowsLayout.rows.size()); ++r) {
            const auto& row = rowsLayout.rows[static_cast<std::size_t>(r)];
            const int rowTop = pad + r * rowH;
            for (const auto& boxRect : row.items) {
                if (flat >= measured.size() || flat >= boxes.size()) break;
                ItemPos item = std::move(measured[flat]);
                const chaoset::layout::Box& box = boxes[flat];
                const int x = firstPadLeft + boxRect.x;
                ++flat;
                item.itemRect = RECT{x, rowTop, x + boxRect.w, rowTop + contentH};
                item.pillRect = RECT{x - pillMargin, rowTop - pillMargin,
                                     x + boxRect.w + pillMargin, rowTop + contentH + pillMargin};
                const int chipLeft = x + itemPadX;
                const int chipTop = rowTop + (contentH - chipH) / 2;
                item.chipRect = RECT{chipLeft, chipTop, chipLeft + box.chipW, chipTop + chipH};
                const int textLeft = item.chipRect.right + box.chipTextGap;
                item.textRect = RECT{textLeft, rowTop, textLeft + box.textW, rowTop + textH};
                item.markW = box.markW;
                items_.push_back(std::move(item));
            }
        }
        winW = (std::max)(firstPadLeft + contentW + reserveW, minW);
        lastRealWinW_ = winW;
        settingsRect_ = RECT{winW - gearBoxW - pad, 0, winW - pad, winH};
        chevronUpRect_ = {};
        chevronDownRect_ = {};
        if (comp_.pageCount > 1) {
            const int pagerLeft = settingsRect_.left - pagerSideGap - pagerCapW;
            const int pagerTop = (winH - pagerCapH) / 2;
            pagerCapRect_ = RECT{pagerLeft, pagerTop, pagerLeft + pagerCapW, pagerTop + pagerCapH};
            dividerX_ = pagerLeft - pagerSideGap;
            if (comp_.page > 0) chevronUpRect_ = RECT{pagerLeft, pagerTop, pagerLeft + pagerCapW / 2, pagerTop + pagerCapH};
            if (comp_.page + 1 < comp_.pageCount) {
                chevronDownRect_ = RECT{pagerLeft + pagerCapW / 2, pagerTop, pagerLeft + pagerCapW, pagerTop + pagerCapH};
            }
        } else {
            pagerCapRect_ = {};
            dividerX_ = settingsRect_.left - pagerSideGap;
        }
        if (items_.empty()) selectedIndex_ = 0;
        else if (selectedIndex_ >= static_cast<int>(items_.size())) {
            selectedIndex_ = static_cast<int>(items_.size()) - 1;
        }
    }

    SelectObject(memDC, oldFont);
    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);
    DeleteObject(fontNormal);
    DeleteObject(fontIndex);

    // 定位：与 mac candidateOrigin 同语义——光标行下方 gap 6pt，
    // 下方放不下且上方空间更大时改放上方，最后用工作区 rcWork 钳制。
    // 阴影留白只扩大透明外框，视觉面板左上角仍精确落在 (panelX, panelY)。
    panelW_ = winW;
    panelH_ = winH;
    shadow_ = chaoset::layout::shadowMargins(dpi, d2d_ != nullptr);

    POINT anchor = targetPos_;
    int lineH = targetLineHeight_ > 0 ? targetLineHeight_ : pt(20, dpi);
    const int caretGap = pt(6, dpi);
    const int edgeGap = pt(4, dpi);  // 屏幕边缘安全余量（mac 用 visibleFrame 钳制）
    int panelX = anchor.x;
    int panelY = anchor.y + caretGap;

    HMONITOR hMon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        RECT work = mi.rcWork;
        if (panelX + winW > work.right) {
            panelX = work.right - winW - edgeGap;
        }
        if (panelX < work.left) {
            panelX = work.left + edgeGap;
        }
        const int spaceBelow = work.bottom - (anchor.y + caretGap);
        const int spaceAbove = (anchor.y - lineH) - work.top;  // anchor.y 为行底，行顶为 anchor.y - lineH
        if (winH > spaceBelow && spaceAbove > spaceBelow) {
            panelY = anchor.y - lineH - winH - caretGap;
        }
        if (panelY + winH > work.bottom) {
            panelY = work.bottom - winH - edgeGap;
        }
        if (panelY < work.top) {
            panelY = work.top + edgeGap;
        }
    }

    const int outerW = winW + shadow_.left + shadow_.right;
    const int outerH = winH + shadow_.top + shadow_.bottom;
    const int winX = panelX - shadow_.left;
    const int winY = panelY - shadow_.top;
    const RECT nextRc{winX, winY, winX + outerW, winY + outerH};
    const bool wasVisible = IsWindowVisible(hwnd_) != FALSE;
    const bool sizeChanged = (nextRc.right - nextRc.left) != (lastWindowRect_.right - lastWindowRect_.left) ||
                             (nextRc.bottom - nextRc.top) != (lastWindowRect_.bottom - lastWindowRect_.top);
    const bool posChanged = !wasVisible || nextRc.left != lastWindowRect_.left ||
                            nextRc.top != lastWindowRect_.top || sizeChanged;
    // D2D 分层窗口的圆角与阴影由每像素 alpha 负责（不套锯齿 GDI region）。
    if (!d2d_ && !dwmRounded_ && (!wasVisible || sizeChanged)) {
        SetWindowRgn(hwnd_, CreateRoundRectRgn(0, 0, outerW + 1, outerH + 1, pt(20, dpi), pt(20, dpi)), TRUE);
    }
    if (posChanged) {
        // SWP_NOOWNERZORDER（issue #162）：候选窗是 owner 的附属 TOPMOST 窗口，
        // 显示/改尺寸时不得重排 owner 的 z 序——否则 owner 收到窗口位置变化、
        // 自动布局宿主（开始菜单/搜索等 shell 宿主）会跟着重排，表现为输入框
        // 尺寸/位置被候选窗带着变化。候选窗只负责出现在锚点下方。
        SetWindowPos(hwnd_, HWND_TOPMOST, winX, winY, outerW, outerH,
                     SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    }
    lastWindowRect_ = nextRc;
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
    if (!d2d_) {
        // paintD2D 失败已切换 GDI 并重排收回阴影留白：按新窗口尺寸重绘（避免首帧 GDI 位图拉伸）。
        EndPaint(hwnd, &ps);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }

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
        HPEN capPen = CreatePen(PS_SOLID, strokePx(dpi),
                                CandidateColors::fadeToward(theme.divider, capBg, 128));
        HGDIOBJ oldB = SelectObject(memDC, capBrush);
        HGDIOBJ oldP = SelectObject(memDC, capPen);
        const int rad = pt(16, dpi);  // 8pt 圆角半径 → RoundRect 直径 16pt
        RoundRect(memDC, pagerCapRect_.left, pagerCapRect_.top,
                  pagerCapRect_.right, pagerCapRect_.bottom, rad, rad);
        SelectObject(memDC, oldB);
        SelectObject(memDC, oldP);
        DeleteObject(capBrush);
        DeleteObject(capPen);

        const int capCy = (pagerCapRect_.top + pagerCapRect_.bottom) / 2;
        const int leftX = pagerCapRect_.left + pt(13, dpi);
        const int rightX = pagerCapRect_.right - pt(13, dpi);
        const COLORREF dimColor = CandidateColors::fadeToward(theme.pageColor, capBg, 64);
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
        drawHorizontalChevron(leftX, false, hasPrev ? theme.pageColor : dimColor);
        drawHorizontalChevron(rightX, true, hasNext ? theme.pageColor : dimColor);

        const std::wstring pageStr = std::to_wstring(comp_.page + 1) + L"/" + std::to_wstring(comp_.pageCount);
        RECT pageRc{pagerCapRect_.left + pt(22, dpi), pagerCapRect_.top,
                    pagerCapRect_.right - pt(22, dpi), pagerCapRect_.bottom};
        SetTextColor(memDC, theme.text);
        HFONT pageFont = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, 600, FALSE, FALSE, FALSE,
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

void CandidateWindow::onLButtonDown(int x, int y) {
    // **按下只记录命中目标，不执行任何动作**：候选点选、翻页、设置齿轮统一在
    // 鼠标抬起时触发（2026-11-06 用户要求：「鼠标用抬起触发才正常，按下触发
    // 太奇怪」；按下即上屏/即弹窗在按下后想拖走或放弃时会误触）。
    const POINT pt{ x, y };
    gearPressed_ = false;
    pressedItemIndex_ = -1;
    chevronPressed_ = 0;
    if (tip_ == nullptr) return;
    if (PtInRect(&settingsRect_, pt)) {
        gearPressed_ = true;
        return;
    }
    for (const auto& it : items_) {
        if (PtInRect(&it.itemRect, pt)) {
            pressedItemIndex_ = it.index;
            return;
        }
    }
    // 两枚箭头各自的命中区（不可用方向没有矩形，点空白不生效）。
    if (PtInRect(&chevronUpRect_, pt)) {
        chevronPressed_ = -1;
        return;
    }
    if (PtInRect(&chevronDownRect_, pt)) chevronPressed_ = 1;
}

void CandidateWindow::onLButtonUp(int x, int y) {
    // 抬起点必须仍在**同一个**命中目标上才执行（按下后拖走再松开不触发）。
    const POINT pt{ x, y };
    const bool wasGear = gearPressed_;
    const int wasItem = pressedItemIndex_;
    const int wasChevron = chevronPressed_;  // -1 上箭头 / +1 下箭头 / 0 无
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
            if (it.index == wasItem && PtInRect(&it.itemRect, pt)) {
                tip_->selectCandidateByIndex(it.index);
                break;
            }
        }
        return;
    }
    if (wasChevron != 0) {
        const RECT& rc = wasChevron > 0 ? chevronDownRect_ : chevronUpRect_;
        if (PtInRect(&rc, pt)) {
            const bool dirDown = wasChevron > 0;
            // 面板当前展示的可能是**联想**分页（showAssociatePage 传进来的是
            // 联想页切片），此时必须翻联想页。2026-10-29 修复：此前无条件走
            // flipPage（翻组词页）——而联想时组词态 comp_ 是空的，flipPage
            // 首行 hasCandidates() 直接 return，**点箭头完全没反应**
            // （macOS 面板箭头在联想态走 associateFlip、Linux 同理）。
            if (tip_->isAssociatePanel()) {
                tip_->flipAssociateFromPanel(dirDown);
            } else {
                tip_->flipPage(dirDown);
            }
        }
        return;  // 翻页命中后不得落到空白区 hide()（否则刚翻出的候选窗被收起）。
    }
    // 空白区点击（未命中候选/齿轮/翻页）：收起候选窗，不再静默吞掉鼠标事件。
    // 2026-10-29 鼠标零干扰契约；2026-11-06 改 mouseup 时被漏掉，本次恢复。
    hide();
}

void CandidateWindow::onRButtonUp(int x, int y) {
    // issue #1 根因：候选窗是 WS_EX_NOACTIVATE，但 TrackPopupMenu 前对它调用
    // SetForegroundWindow 会**程序化激活**它（微软文档明确 NOACTIVATE 仍可被
    // SetForegroundWindow 激活）——候选窗与宿主文档同进程/同线程，宿主文档因此
    // 收到 WM_KILLFOCUS → TSF 文本服务失去键盘焦点 → inputActive_ 闸门关闭
    // （打字变英文、Shift 失效）、合成被外部终止（未上屏拼音留在文档）。
    // 因此菜单 owner 一律取 TIP 返回的**本进程宿主窗口**：它本来就是前台，
    // SetForegroundWindow 等于零变化，同时满足 KB135788（owner 必须是前台窗口，
    // 否则点菜单外菜单不消失）。取不到 owner 时**不弹菜单**：安全优先于可用性，
    // 绝不为了弹菜单去抢焦点把输入法搞死（真机排障看 tsf.log 的 menu skipped 行）。
    CandidateWindowHost* host = tip_;
    if (host == nullptr) return;
    POINT pt{ x, y };
    const int index = [&]() {
        for (const auto& it : items_) {
            if (PtInRect(&it.itemRect, pt)) return it.index;
        }
        return -1;
    }();
    if (index < 0) return;
    POINT screen{ pt.x + shadow_.left, pt.y + shadow_.top };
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
    // B1（issue #1）：菜单是模态的，期间 TSF 焦点回调可能已 retireUiCompletely()
    //（tip_ 置空、hwnd_ 销毁、hide() 清空 items_）或 TIP 已 Deactivate。任一校验
    // 失败都放弃本次删除，绝不操作悬垂 host/失效窗口。
    // TPM_RETURNCMD：命令在返回后同步执行；候选在菜单跟踪期间不刷新，
    // index 仍是当前页切片内的序号（与 onLButtonDown 的点击语义一致）。
    if (host != tip_ || !IsWindow(hwnd_) || index < 0 ||
        index >= static_cast<int>(items_.size())) {
        if (diagBudget()) {
            diagPrintf(L"tsf.log", "candidate menu stale after close: skip delete\n");
        }
        return;
    }
    host->deleteCandidateByIndex(index);
}

// 候选窗收到「联想开关变化」广播：关闭时立即收起联想；只查注册表，
// 不信任消息参数（消息 id 由字符串注册，跨进程一致）。
void CandidateWindow::onAssociateChanged() {
    invalidateAssociateCache();  // 广播到达：立即失效缓存
    if (cachedAssociate()) return;
    if (tip_ != nullptr) tip_->clearAssociateFromSettings();
}

}  // namespace chaoset::win
