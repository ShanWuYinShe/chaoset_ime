// 候选词悬浮窗（Windows Direct2D + DirectWrite 分层绘制，GDI 回退）——Windows 壳独立 TU。
//
// 从 win32.cpp 拆出（wave1 续）：D2D/DWrite 离屏抗锯齿渲染（失败回退 GDI）、
// DPI 感知、光标跟随、圆角胶囊与 macOS CandidatePanel 视觉一致；无屏幕阅读器时的 UIA 宿主 provider
// 动态加载、齿轮圆头几何笔、左右键/右键菜单交互与联想开关广播处理都在本模块。
//
// 模块边界（docs/architecture.md §3.1 依赖方向）：
//   * 本模块**不得** include/引用 TIP 类型（ChaosetTIP）：对 TIP 的唯一接触是
//     CandidateWindowHost 抽象接口（TIP 在同一 DLL 内实现并继承它，不影响
//     COM QI 返回的接口指针）。
//   * 依赖叶子模块 winutil（owner/DPI/类名/宽字符转换）、theme（配色）、
//     config（TTL 缓存/广播消息）、diagnostics（预算日志）、candidate_layout
//     （纯布局数学）、candidate_d2d（Direct2D/DirectWrite 离屏绘制）与
//     core（chaoset::Comp 纯数据）。
//   * 存活计数 g_liveCandidateWindows 参与 DllCanUnloadNow 防卸载判定：窗口
//     过程指向本 DLL 代码，只要窗口还活着就不能让宿主 FreeLibrary。

#ifndef CHAOSET_WIN_CANDIDATE_WINDOW_HPP_
#define CHAOSET_WIN_CANDIDATE_WINDOW_HPP_

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

#include "core.hpp"
#include "candidate_layout.hpp"

namespace chaoset::win {

class CandidateD2DPainter;
struct CandidateWindowTestAccess;

// 候选窗对 TIP 的唯一接触面（抽象接口，避免候选窗 TU 反向依赖 TIP 类型）。
// 实现方：ChaosetTIP（同 DLL 内部类型，可继承；不影响 COM QI 返回的接口指针）。
class CandidateWindowHost {
public:
    virtual ~CandidateWindowHost() = default;
    // 打开统一设置中心（单例 UI 宿主启动 chaoset-settings.exe，TIP 只发管道请求）。
    virtual void showSettingsWindow() = 0;
    // 候选点选/删除（鼠标抬起后调用，语义与数字键一致）。
    virtual void selectCandidateByIndex(int index) = 0;
    virtual void deleteCandidateByIndex(int index) = 0;
    // 翻页：组词页与联想页数据源不同，候选窗箭头据此二选一。
    virtual void flipPage(bool next) = 0;
    virtual void flipAssociateFromPanel(bool next) = 0;
    virtual bool isAssociatePanel() const = 0;
    virtual void clearAssociateFromSettings() = 0;
    // 右键菜单 owner：由 TIP 返回「TSF 焦点上下文所属的**本进程**宿主窗口」。
    // 候选窗必须用它做 TrackPopupMenu 的 owner（并只对它 SetForegroundWindow）——
    // 绝不能把 WS_EX_NOACTIVATE 候选窗自身设为前台/owner：SetForegroundWindow 会
    // 程序化激活它（微软文档明确 NOACTIVATE 仍可被程序化激活），宿主文档因此失去
    // TSF 键盘焦点 → 激活闸门关闭（打字变英文、Shift 失效）、合成被外部终止
    //（未上屏拼音留在文档，issue #1）。
    // 返回 nullptr = 当前上下文取不到可用宿主窗口，候选窗应放弃弹菜单（安全优先）。
    virtual HWND menuOwnerWindow() = 0;
    // 右键上下文菜单跟踪保护：弹出菜单模态期间阻止候选窗被临时失焦或外部终止信号误杀。
    virtual void setContextMenuTracking(bool active) = 0;
    // 锚点坐标所在的宿主窗口（供候选窗把宿主 DPI 感知坐标转换为物理屏幕像素；
    // 返回 nullptr 时保持宿主上下文，不强行切换 PMv2）。
    virtual HWND anchorHostWindow() const = 0;
};

// 存活中的候选窗口数量（定义在 candidate_window.cpp）。用于 DllCanUnloadNow——
// 候选窗的窗口过程指向本 DLL 内的代码，只要还开着窗口就不能让宿主 FreeLibrary
//（否则下一次 WM_PAINT 会跳到已卸载内存，崩掉 explorer / TextInputHost）。
extern volatile LONG g_liveCandidateWindows;
// GDI 回退绘制计数（测试断言 GDI 路径确实执行到 BitBlt，防止回退空白窗回归）。
extern volatile LONG g_gdiPaintCount;

// 候选词悬浮窗：Direct2D 分层渲染（失败回退 GDI）、DPI 感知、光标跟随、圆角胶囊与 macOS 视觉一致。
// 成员名 tip_ 沿用拆出前的名字，类型已收敛为 CandidateWindowHost*。
class CandidateWindow {
public:
    CandidateWindow();
    ~CandidateWindow();

    CandidateWindow(const CandidateWindow&) = delete;
    CandidateWindow& operator=(const CandidateWindow&) = delete;

    HWND hwnd() const;

    // 设置候选窗 owner（宿主窗口）。窗口已创建时用 GWLP_HWNDPARENT 改 owner。
    // 必须在 show() 之前设置才能作用于 CreateWindowExW；已创建时改 owner 会
    // 重建 z 序关系，同样有效。
    void setOwner(HWND owner);

    // 外部（TIP）设置：当前输入法是否真的处于激活状态。非激活时**任何**显示
    // 请求都必须被拒绝——候选窗是 WS_EX_TOPMOST 且要接收鼠标点选，绝不能
    // 在后台留着挡住别的应用（2026-11-06 用户反馈）。
    void setActiveGate(bool active);

    // 显示候选窗：非激活/无候选/全屏免打扰直接 hide，绝不建窗。
    void show(HINSTANCE hinst, POINT pt, int lineH, const chaoset::Comp& comp,
              CandidateWindowHost* host);
    // 等待异步结果时显示 1 条「...」只读占位（保留上一帧有效宽度避免跳动）。
    void showLoading(HINSTANCE hinst, POINT pt, int lineH, CandidateWindowHost* host);

    void hide();
    // 主动销毁走 DestroyWindow，统一在 WM_NCDESTROY 回收（见 onWindowDestroyed）。
    void destroy();
    // 窗口被销毁时统一回收：归还 g_liveCandidateWindows 计数并清裸指针。
    void onWindowDestroyed();

    void onLButtonDown(int x, int y);
    // 设置齿轮在**鼠标抬起**（WM_LBUTTONUP）才打开统一设置中心（2026-11-06 用户要求：
    // 按下即弹窗属于误触语义）。按下只记录待触发状态，抬起时仍在齿轮区才生效；
    // 候选词点选保持按下即选的既有语义。
    void onLButtonUp(int x, int y);
    // 右键候选行：弹出上下文菜单「删除该词」（先记录命中项，菜单返回后
    // 由 TIP 删除学习记录并刷新候选；详见候选窗 TU 内定义与 docs/ui-parity.md）。
    void onRButtonUp(int x, int y);

    // ---- 页内预选（方向键 / 空格确认 / 高亮 pill 共用，2026-11 修复 issue#2）----
    // 预选序号是**当前页切片内**的 0 起序号（组词候选与联想候选共用同一个
    // 候选窗）。状态由候选窗持有：TIP 方向键经 moveSelection/setSelectedIndex
    // 移动，空格确认时经 selectedIndex 取值；show() 在候选集合变化（新输入/
    // 翻页/选词/删除刷新）时自动重置为 0，TIP 无需在每个按键分支重复清理。
    int selectedIndex() const;
    // 已布局（可见）的候选数；方向键只在可见项内移动。
    int itemCount() const;
    // 页内移动：成功返回 true；已在页首/页尾返回 false（调用方据此决定是否
    // 翻页）。移动后立即重绘高亮 pill。
    bool moveSelection(int delta);
    // 跨页后由 TIP 指定新的页内序号（上翻选末项 / 下翻选首项），内部钳制。
    void setSelectedIndex(int index);

private:
    struct ItemPos {
        int index = 0;
        std::wstring indexStr;
        std::wstring textStr;
        RECT itemRect{};
        RECT pillRect{};
        RECT chipRect{};
        RECT textRect{};
        bool isFirst = false;
        // 学习标记：daemon Candidate.FromUser → 文本后绿色「*」。
        // fromUser 来自 core::Candidate（IPC "from_user"），markW 是布局宽度
        //（"*" 文本宽 + 2pt，含绘制起点 +1pt），与 mac markW 同口径。
        bool fromUser = false;
        int markW = 0;
    };

    // 候选窗按**锚点（光标）所在显示器**的 DPI 布局，而不是主屏 DPI。
    int getDpi() const;
    int layoutDpi_ = 0;  // layoutAndPosition 时按当前窗口 DPI 上下文计算并缓存
    int panelW_ = 0;     // 视觉面板宽（不含阴影留白），layoutAndPosition 计算
    int panelH_ = 0;     // 视觉面板高（不含阴影留白），layoutAndPosition 计算
    chaoset::layout::ShadowMargins shadow_{};  // 分层窗四周柔和阴影留白（GDI 回退全 0）
    // 候选窗按 Per-Monitor V2 物理像素布局/绘制（beginShow 解析宿主坐标成功才启用）。
    bool physicalDpi_ = false;
    std::unique_ptr<CandidateD2DPainter> d2d_;  // 非空 = Direct2D 分层后端；空 = GDI

    // Windows 11 DWM 圆角申请成功标记：成功时布局跳过 SetWindowRgn（锯齿
    // GDI region），圆角轮廓交给 DWM 抗锯齿呈现；Win10 上申请失败走旧路径。
    bool dwmRounded_ = false;

    // 候选窗统一以 **pt** 为布局单位：MulDiv(pt, dpi, 72)（与 macOS 1:1）。
    static int pt(int v, int dpi);

    bool isInteractiveArea() const;
    // 设置中心关闭联想后的跨进程广播处理（实现在候选窗 TU，经 CandidateWindowHost
    // 转发 clearAssociateFromSettings；只查注册表，不信任消息参数）。
    void onAssociateChanged();

    void ensureWindow(HINSTANCE hinst);
    bool beginShow(HINSTANCE hinst, POINT pt, int lineH, CandidateWindowHost* host, bool dark);
    static LRESULT CALLBACK CandidateWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void layoutAndPosition();
    void onPaint(HWND hwnd);
    // 鼠标 hover：窗口内 WM_MOUSEMOVE 命中候选/翻页半区/滑杆时刷新淡色反馈（纯本地重绘）。
    void updateHover(int x, int y);
    void clearHover();
    // 鼠标客户区坐标 → 面板局部坐标（扣掉柔和阴影留白；GDI 回退留白为 0 时为恒等变换）。
    POINT toPanelPoint(int clientX, int clientY) const {
        return POINT{clientX - shadow_.left, clientY - shadow_.top};
    }
    bool inPanelClient(int clientX, int clientY) const {
        return clientX >= shadow_.left && clientX < shadow_.left + panelW_ &&
               clientY >= shadow_.top && clientY < shadow_.top + panelH_;
    }
    // 候选窗运行期几何/命中回归测试（定义于 tests/candidate_window_test.cpp；不进 DLL 符号表）。
    friend struct CandidateWindowTestAccess;
    friend int candidateWindowTestMain(HINSTANCE hinst);
    // 刷新候选窗：D2D 可用且可见时直接合成一帧（UpdateLayeredWindow），
    // 其余情况 InvalidateRect 走 WM_PAINT（内含 D2D/GDI 选择）。
    void refreshWindow();
    bool paintD2D();
    // D2D 运行时失败：释放后端并去掉 WS_EX_LAYERED，原地交给 GDI 绘制。
    void disableD2D();
    // 横向分页胶囊几何（layoutAndPosition 与绘制共用同一公式）：
    // 多页时位于设置齿轮左侧（pagerSideGap 间距），返回胶囊外框矩形。

    HWND hwnd_ = nullptr;
    bool contextMenuTracking_ = false;
    // 只在输入法真正激活时才允许显示（见 setActiveGate）。默认 false：
    // 建窗/Activate 之前不存在任何窗口，从根上杜绝「后台 app 里留一个
    // TOPMOST 窗口挡鼠标」。
    bool activeGate_ = false;
    // 候选窗的 owner 窗口（宿主窗口）。非空时候选窗是其 owned window，
    // 恒在 owner 之上，可跨越 Windows 11 开始菜单/搜索的沉浸式 z 序 band。
    // 由 show() 的调用方经 setOwner() 设置（来源见 TIP TU 的 render 里
    // 的 ITfContextView::GetWnd 探测）。
    HWND ownerHwnd_ = nullptr;
    chaoset::Comp comp_;
    CandidateWindowHost* tip_ = nullptr;
    POINT targetPos_{0, 0};
    int targetLineHeight_ = 20;

    std::vector<ItemPos> items_;
    // 页内预选序号（当前页切片内 0 起）与翻页页码槽高（固定 16pt，单页也显示 1/1；
    // layoutAndPosition 设置、onPaint 复用，保证绘制与命中区几何一致）。
    int selectedIndex_ = 0;
    RECT pagerCapRect_{};      // 横向分页胶囊矩形（单页/loading 为全零）
    // 两枚翻页箭头各自的命中矩形：只有该方向**可用**时才非空
    //（首页无上箭头、末页无下箭头、单页都没有），点击不可用方向无动作。
    RECT chevronUpRect_{};
    RECT chevronDownRect_{};
    int dividerX_ = 0;
    RECT settingsRect_{};  // 设置齿轮命中区
    // 鼠标左键按下命中的目标，抬起时才真正执行（2026-11-06 用户要求：
    // 「鼠标用抬起触发才正常，按下触发太奇怪」）。按下只记录，抬起点仍在
    // 同一目标上才触发；按下后拖走再松开不触发。
    bool gearPressed_ = false;     // 按在设置齿轮上
    int pressedItemIndex_ = -1;    // 按在候选词上（当前页切片内序号）
    int chevronPressed_ = 0;       // -1 上箭头 / +1 下箭头 / 0 无
    bool lastDark_ = false;        // 上次渲染主题，供 show() 无变更早退判定
    bool loading_ = false;         // 异步加载中：显示 1 条不可选「...」占位
    int lastRealWinW_ = 0;         // 上一次真实候选窗视觉面板宽：loading 期间保持宽度不抖动
    RECT loadingDotRect_{};        // loading 占位文字绘制矩形
    RECT lastWindowRect_{};        // 上次窗口屏幕坐标：几何未变时跳过 SetWindowPos
    int hoverItemIndex_ = -1;      // 悬停候选（当前页切片内序号）
    int hoverChevron_ = 0;         // -1 上一页 / +1 下一页 / 0
    bool hoverGear_ = false;       // 悬停设置滑杆
    bool mouseTracking_ = false;   // 已注册 TrackMouseEvent(TME_LEAVE)
};

}  // namespace chaoset::win

#endif  // CHAOSET_WIN_CANDIDATE_WINDOW_HPP_
