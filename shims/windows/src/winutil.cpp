// Windows 公共小工具（模块实现；声明见 winutil.hpp）。
// 叶子模块：无内部依赖；不得 include/引用 TIP TU（tip.hpp / tip_*.cpp）的类型。

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <sddl.h>  // ConvertSidToStringSidW（命名管道名按当前用户 SID）
#include <string>
#include <vector>

#include "winutil.hpp"

namespace chaoset::win {

// 本 DLL 模块句柄（原 win32.cpp 的 static 全局；DllMain 赋值）。
HINSTANCE g_hInst = nullptr;

std::wstring toWide(const std::string& utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring w;
    if (n > 0) {
        w.resize(static_cast<std::size_t>(n));
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &w[0], n);
    }
    return w;
}

bool isAppContainer() {
    static int cached = -1;
    if (cached != -1) return cached == 1;

    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        cached = 0;
        return false;
    }
    BOOL isAppCont = FALSE;
    DWORD len = 0;
    // TokenIsAppContainer (29) 判断当前进程是否运行在 UWP / AppContainer 沙盒中
    if (GetTokenInformation(hToken, static_cast<TOKEN_INFORMATION_CLASS>(29), &isAppCont, sizeof(isAppCont), &len)) {
        cached = isAppCont ? 1 : 0;
    } else {
        cached = 0;
    }
    CloseHandle(hToken);
    return cached == 1;
}

// ---- 窗口类名：带模块基址（防止 DLL 重载后沿用旧类的悬垂 WndProc）----
//
// TSF 会在宿主空闲时调用 DllCanUnloadNow 卸载本 DLL。Windows 不会随 DLL
// 卸载注销窗口类（RegisterClassExW 文档原文：No window classes registered
// by a DLL are unregistered when the DLL is unloaded）。重新加载后若模块
// 基址变化，同名旧类的 lpfnWndProc 仍指向已卸载内存；RegisterClassExW
// 失败后 CreateWindowExW 会沿用旧类，第一次 WM_PAINT 就跳到野指针，
// 宿主进程直接退出（2026-10-29 审查发现，与「输入拼音后进程消失」的
// 候选窗首帧时序一致）。
//
// 类名带上模块基址只是**第二道防线**，不能单独作为安全依据：跨版本重载时
// 同一基址下函数偏移可能不同（「基址相同 = 同地址」不成立）。真正的保护是
// DllMain（DLL_PROCESS_DETACH）里主动 UnregisterClassW 所有本 DLL 注册的
// 窗口类；新增窗口类必须同时加到 DllMain 的注销列表（2026-11-05 回归审计
// P1-4/P3-4：ChaosetTrayWndClass 曾漏注销）。
std::wstring windowClassName(const wchar_t* base, HINSTANCE inst) {
    wchar_t buf[96] = {0};
    wsprintfW(buf, L"%s-%p", base, static_cast<void*>(inst));
    return std::wstring(buf);
}

// ---- 系统 DPI ----
//
// 候选窗 / 模式提示共用。MulDiv(pt, dpi, 72) 即 pt→设备像素。
//
// 2026-10-31：per-monitor DPI 已接入（候选窗 / Toast）：
//   - dpiForPoint：动态加载 shcore!GetDpiForMonitor，按锚点所在显示器取 DPI；
//   - 两处窗口都处理 WM_DPICHANGED 重新布局/重绘（候选窗以锚点显示器为准）。
// systemDpi() 保留为主屏/旧系统（Win8.1 之前无 shcore）兜底。
// 仍需 Windows 真机验收混合 DPI 多屏（本机无 Windows 运行时）。
int systemDpi() {
    HDC hdc = GetDC(nullptr);
    int dpi = 96;
    if (hdc != nullptr) {
        dpi = GetDeviceCaps(hdc, LOGPIXELSY);
        ReleaseDC(nullptr, hdc);
    }
    return dpi;
}

// 取指定屏幕坐标所在显示器的 DPI（Win8.1+ 的 shcore!GetDpiForMonitor）。
// 动态加载：Win7 没有 shcore.dll，缺失时退回主屏 DPI，不影响启动。
int dpiForPoint(POINT pt) {
    typedef HRESULT(WINAPI* GetDpiForMonitorFn)(HMONITOR, int, UINT*, UINT*);
    static GetDpiForMonitorFn fn = []() -> GetDpiForMonitorFn {
        HMODULE mod = LoadLibraryW(L"shcore.dll");
        if (mod == nullptr) return nullptr;
        // 经 void* 中转：FARPROC 与具体函数指针类型不同，直接 reinterpret_cast
        // 会触发 -Wcast-function-type（不改编译选项）。
        return reinterpret_cast<GetDpiForMonitorFn>(
            reinterpret_cast<void*>(GetProcAddress(mod, "GetDpiForMonitor")));
    }();
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (fn != nullptr && mon != nullptr) {
        UINT x = 96, y = 96;
        // MDT_EFFECTIVE_DPI = 0
        if (SUCCEEDED(fn(mon, 0, &x, &y)) && x > 0) return static_cast<int>(x);
    }
    return systemDpi();
}

// ---- Per-Monitor V2 线程 DPI 上下文（实现）----
//
// 全部动态取 user32 导出：不增加静态导入，Win10 1607 之前的系统上 helper
// 是 no-op（候选窗退回宿主感知的虚拟化坐标，不破坏旧系统）。
namespace {

using SetThreadDpiAwarenessContextFn = HANDLE(WINAPI*)(HANDLE);
using GetThreadDpiAwarenessContextFn = HANDLE(WINAPI*)();
using GetAwarenessFromDpiAwarenessContextFn = int(WINAPI*)(HANDLE);
using LogicalToPhysicalPointForPerMonitorDPIFn = BOOL(WINAPI*)(HWND, POINT*);

template <typename Fn>
Fn loadUser32Proc(const char* name) {
    HMODULE mod = GetModuleHandleW(L"user32.dll");
    if (mod == nullptr) mod = LoadLibraryW(L"user32.dll");
    if (mod == nullptr) return nullptr;
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(mod, name)));
}

SetThreadDpiAwarenessContextFn setThreadDpiAwarenessContextFn() {
    static auto fn = loadUser32Proc<SetThreadDpiAwarenessContextFn>("SetThreadDpiAwarenessContext");
    return fn;
}

}  // namespace

bool ScopedPerMonitorDpi::available() {
    return setThreadDpiAwarenessContextFn() != nullptr &&
           loadUser32Proc<GetThreadDpiAwarenessContextFn>("GetThreadDpiAwarenessContext") != nullptr;
}

ScopedPerMonitorDpi::ScopedPerMonitorDpi(bool enable) {
    if (!enable) return;
    auto fn = setThreadDpiAwarenessContextFn();
    if (fn == nullptr) return;
    // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = (DPI_AWARENESS_CONTEXT)-4
    // （winuser.h 的预定义句柄；旧 SDK 头文件未必有该符号，按官方数值传）。
    HANDLE prev = fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
    if (prev == nullptr) return;
    previous_ = prev;
    active_ = true;
}

ScopedPerMonitorDpi::~ScopedPerMonitorDpi() {
    if (!active_) return;
    auto fn = setThreadDpiAwarenessContextFn();
    if (fn != nullptr) fn(previous_);
    active_ = false;
}

bool toPhysicalScreenPoint(HWND hostWnd, POINT* pt) {
    if (pt == nullptr) return false;
    auto getCtx = loadUser32Proc<GetThreadDpiAwarenessContextFn>("GetThreadDpiAwarenessContext");
    auto getAwareness =
        loadUser32Proc<GetAwarenessFromDpiAwarenessContextFn>("GetAwarenessFromDpiAwarenessContext");
    if (getCtx == nullptr || getAwareness == nullptr) return false;
    HANDLE ctx = getCtx();
    // DPI_AWARENESS_PER_MONITOR_AWARE = 2：该线程拿到的屏幕坐标已是物理像素。
    if (ctx != nullptr && getAwareness(ctx) == 2) return true;
    // 参考句柄只用于确定目标显示器（决定逻辑→物理缩放比），缺宿主句柄时退到前台窗口。
    if (hostWnd == nullptr || !IsWindow(hostWnd)) hostWnd = GetForegroundWindow();
    if (hostWnd == nullptr || !IsWindow(hostWnd)) return false;
    auto toPhysical =
        loadUser32Proc<LogicalToPhysicalPointForPerMonitorDPIFn>("LogicalToPhysicalPointForPerMonitorDPI");
    if (toPhysical == nullptr) return false;
    return toPhysical(hostWnd, pt) != FALSE;
}

std::wstring currentUserSid() {
    static std::wstring cached;
    static bool tried = false;
    if (tried) return cached;
    tried = true;
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return cached;
    DWORD len = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &len);
    if (len > 0) {
        std::vector<BYTE> buf(len);
        if (GetTokenInformation(token, TokenUser, buf.data(), len, &len)) {
            auto* user = reinterpret_cast<TOKEN_USER*>(buf.data());
            LPWSTR sid = nullptr;
            if (ConvertSidToStringSidW(user->User.Sid, &sid) && sid != nullptr) {
                cached = sid;
                LocalFree(sid);
            }
        }
    }
    CloseHandle(token);
    return cached;
}

// UI 宿主命名空间：管道与互斥体都带「当前用户 SID + 会话 ID」。
// 只用 SID 不够：RDP/快速用户切换时同一用户的两个会话各有自己的 explorer 与
// UI 宿主，共用一个管道名会让 mode/settings 落到另一个会话（2026-11-05 评审 P1）。
DWORD currentSessionId() {
    DWORD id = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &id);
    return id;
}

// 浮窗 owner 判定（原 win32.cpp 匿名命名空间；候选窗/提示条两个叶子 TU 都要用，
// 因此上移到 winutil 并由头文件声明，避免叶子 TU 反向依赖 TIP TU）。
//
// 2026-11-05 实机问题：只按 hostWindowOf(ctx) 设 owner 时，若 TSF 给的上下文
// 还停留在**另一个窗口**（用户先在别的窗口打过字、或窗口内部焦点抖动），
// owner 就指向了那个窗口。带 owner 的 TOPMOST 窗口显示时会把 owner 所在的
// 窗口组抬到前面，表现为「按 Shift 后弹到另一个窗口，但键盘焦点仍在原输入框」。
// 跨进程 owner 更糟（会把别人进程的窗口带上来），因此一并排除。
bool shellHostNeedsOwner() {
    static int cached = -1;  // -1 未判定，0 不需要，1 需要
    if (cached >= 0) return cached != 0;
    wchar_t path[MAX_PATH]{};
    bool need = false;
    if (GetModuleFileNameW(nullptr, path, MAX_PATH) > 0) {
        const wchar_t* base = wcsrchr(path, L'\\');
        const wchar_t* name = base != nullptr ? base + 1 : path;
        static const wchar_t* const kShellHosts[] = {
            L"explorer.exe", L"searchapp.exe", L"startmenuexperiencehost.exe",
            L"shellexperiencehost.exe", L"textinputhost.exe", L"applicationframehost.exe",
        };
        for (const wchar_t* host : kShellHosts) {
            if (lstrcmpiW(name, host) == 0) {
                need = true;
                break;
            }
        }
    }
    cached = need ? 1 : 0;
    return need;
}

HWND popupOwner() {
    if (!shellHostNeedsOwner()) return nullptr;
    const HWND fg = GetForegroundWindow();
    if (fg == nullptr) return nullptr;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid != GetCurrentProcessId()) return nullptr;
    return fg;
}

bool setDwmRoundedCorners(HWND wnd) {
    // Win11 SDK dwmapi.h 枚举常量：DWMWA_WINDOW_CORNER_PREFERENCE=33、
    // DWMWCP_ROUND=2。mingw-w64 头不一定带，这里用本地 constexpr（数值与
    // 官方定义一致，不与 SDK 枚举名冲突）。dwmapi 动态加载（候选窗圆角同理）：
    // 旧系统/服务器核心没有 dwmapi 时静默失败。
    constexpr DWORD kDwmwaCornerPreference = 33;
    constexpr DWORD kDwmwcpRound = 2;
    typedef HRESULT(WINAPI* DwmSetWindowAttributeFn)(HWND, DWORD, LPCVOID, DWORD);
    static DwmSetWindowAttributeFn fn = []() -> DwmSetWindowAttributeFn {
        HMODULE mod = LoadLibraryW(L"dwmapi.dll");
        if (mod == nullptr) return nullptr;
        return reinterpret_cast<DwmSetWindowAttributeFn>(
            reinterpret_cast<void*>(GetProcAddress(mod, "DwmSetWindowAttribute")));
    }();
    if (fn == nullptr) return false;
    const DWORD preference = kDwmwcpRound;
    return SUCCEEDED(fn(wnd, kDwmwaCornerPreference, &preference, sizeof(preference)));
}

}  // namespace chaoset::win
