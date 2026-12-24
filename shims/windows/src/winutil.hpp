// Windows 公共小工具：模块句柄、窗口类名、DPI、AppContainer 判定、
// 当前用户 SID/会话、宽字符转换。
//
// 叶子模块（docs/architecture.md §3.1）：无内部依赖；不得 include/引用
// TIP TU（tip.hpp / tip_*.cpp）的类型。实现见 winutil.cpp。

#ifndef CHAOSET_WIN_WINUTIL_HPP_
#define CHAOSET_WIN_WINUTIL_HPP_

#include <windows.h>

#include <string>

namespace chaoset::win {

// 本 DLL 的模块句柄（DllMain 赋值）：同目录 exe（chaosetd/chaoset-ui）定位
// 与窗口类名都靠它。
extern HINSTANCE g_hInst;

// 托盘的生命周期计数（DllCanUnloadNow 防卸载）。定义在 ui_host.cpp；
// TIP 相关计数分别在 win32.cpp（g_liveObjects）/ tip_thread.cpp
// （g_liveTipMsgWindows）/ candidate_window.cpp / mode_toast.cpp（对应窗口存活数）
// 定义，各自头文件里 extern。
extern volatile LONG g_liveTrayWindows;

// UTF-8 → UTF-16。
std::wstring toWide(const std::string& utf8);

// 当前进程是否运行在 AppContainer（UWP / 开始菜单 / 搜索）沙盒里。
bool isAppContainer();

// 窗口类名带上模块基址：DLL 重载后基址变化，避免沿用旧类里指向已卸载
// 内存的 lpfnWndProc（第二道防线，见 win32.cpp DllMain 注释）。
std::wstring windowClassName(const wchar_t* base, HINSTANCE inst);

// 浮窗（候选窗/模式提示条）的 owner：必须是当前前台窗口且属于本进程。
// 只有沉浸式 shell 宿主（开始菜单/搜索等）需要 owner（否则被 z 序 band 压住）；
// 普通桌面宿主不需要 owner（带 owner 会把 owner 窗口组抬到前面，见实现注释）。
bool shellHostNeedsOwner();
HWND popupOwner();

// 主屏 DPI / 指定屏幕坐标所在显示器的 DPI（Win8.1+ shcore，缺失时退回主屏）。
int systemDpi();
int dpiForPoint(POINT pt);

// ---- Per-Monitor V2 线程 DPI 上下文（候选窗物理像素布局/离屏绘制）----
//
// TSF 把 TIP 载入任意 DPI 感知的宿主进程：Direct2D 候选窗要在显示器
// 物理像素上 1:1 布局与呈现（否则 DWM 缩放位图/坐标与 GetDpiForMonitor
// 混用）。SetThreadDpiAwarenessContext 等 Win10 1607+ user32 API 动态加载
// （旧系统缺失时 no-op / 返回 false），不增加 PE 静态导入。
//
// 作用域内把当前线程切到 Per-Monitor V2，析构恢复原上下文。
class ScopedPerMonitorDpi {
public:
    explicit ScopedPerMonitorDpi(bool enable = true);
    ~ScopedPerMonitorDpi();
    ScopedPerMonitorDpi(const ScopedPerMonitorDpi&) = delete;
    ScopedPerMonitorDpi& operator=(const ScopedPerMonitorDpi&) = delete;
    bool active() const { return active_; }
    // 当前系统是否提供线程 DPI 上下文 API（Win10 1607+）。
    static bool available();

private:
    HANDLE previous_ = nullptr;
    bool active_ = false;
};

// 把宿主 DPI 感知坐标系下的屏幕点转换为物理像素屏幕坐标：
//  - 调用线程已是 per-monitor 感知 → 坐标本就是物理像素，直接成功；
//  - 否则用宿主窗口变换做 LogicalToPhysicalPointForPerMonitorDPI；
//  - 宿主窗口缺失/旧系统/转换失败返回 false（调用方保持宿主上下文，
//    不强行切换，避免锚点与窗口坐标系错位）。
bool toPhysicalScreenPoint(HWND hostWnd, POINT* pt);

// 当前用户 SID 字符串（多用户/非 ASCII 安全的管道名）、当前会话 ID
// （RDP/快速用户切换时同一 SID 的两个会话必须区分）。
std::wstring currentUserSid();
DWORD currentSessionId();

// Windows 11 圆角申请（DWMWA_WINDOW_CORNER_PREFERENCE = DWMWCP_ROUND）：
// dwmapi 动态加载，Win10 / 服务器核心上调用失败返回 false——调用方保持
// SetWindowRgn 旧路径不变。DWM 圆角自带抗锯齿与系统阴影，消除 GDI
// region 的锯齿轮廓（docs/ui-parity.md「面板质感」记载的锯齿即此）。
bool setDwmRoundedCorners(HWND wnd);

}  // namespace chaoset::win

#endif  // CHAOSET_WIN_WINUTIL_HPP_
