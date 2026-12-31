// daemon 懒启动/连接/熔断原语（模块实现；只有 worker 线程调用）。
// 叶子模块：不得 include/引用 TIP TU（tip.hpp / tip_*.cpp）的类型。

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <shlobj.h>   // SHGetFolderPathW（%LOCALAPPDATA%）
#include <string>

#include "daemon.hpp"
#include "diagnostics.hpp"
#include "winutil.hpp"

namespace chaoset::win {

// ---- daemon 懒启动（当前用户上下文） ----
//
// 安装器以管理员权限运行，不能可靠地替交互用户启动 daemon：LOCALAPPDATA、
// 命名管道 ACL、用户词库都可能属于提升后的管理员账户；反之亦然。
// 因此安装器只写开机 Run 项，不启动 daemon；TSF 在首次激活/首键时以当前
// 用户身份启动（-pipe，用户数据写 %LOCALAPPDATA%\Chaoset）。daemon 的
// -seeddict 负责首次从安装目录复制种子词库，不覆盖已有用户词库。
// 启动失败只记诊断日志并按英文透传降级，绝不阻塞/关闭宿主程序。

static std::wstring daemonQuote(const std::wstring& s) { return L"\"" + s + L"\""; }

// ---- daemon 懒启动（当前用户上下文） ----
//
// 安装器以管理员权限运行，不能可靠地替交互用户启动 daemon：LOCALAPPDATA、
// 命名管道 ACL、用户词库都可能属于提升后的管理员账户；反之亦然。
// 因此安装器只写开机 Run 项，不启动 daemon；TSF 在首次激活/首键时以当前
// 用户身份启动（-pipe，用户数据写 %LOCALAPPDATA%\Chaoset）。daemon 的
// -seeddict 负责首次从安装目录复制种子词库，不覆盖已有用户词库。
// 启动失败只记诊断日志并按英文透传降级，绝不阻塞/关闭宿主程序。
//
// 2026-11-06 零阻塞：本函数只允许在 ShellWorker 后台线程调用；
// TSF 线程绝不调用（引擎 I/O 在每 TIP 的 EnginePump 线程，issue #149）。


// spawn 前确认 daemon 单实例互斥体是否已存在（与 Rust chaosetd 的
// Local\ChaosetDaemon 同名）。比管道探测更强的判据：即使管道 BUSY/暂时连不上，
// 只要互斥体在就说明 daemon 已运行（或正在加载词库），绝不能 spawn 第二个。
bool daemonMutexPresent() {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\ChaosetDaemon");
    if (h == nullptr) return false;
    CloseHandle(h);
    return true;
}

// 返回 true 表示本次确实发起了 daemon 进程（CreateProcess 成功）。
bool ensureDaemonStarted() {
    // AppContainer 宿主（Windows 11 开始菜单、搜索框等）里不发起进程。
    // CreateProcessW 让子进程运行在调用者的安全上下文里；AC 拉起的 daemon
    // 会继承 AppContainer 身份（词库/日志写进包私有目录、抢同名管道）。
    if (isAppContainer()) return false;

    // 已在运行就不要 CreateProcess（审计 T8）：旧实现每次宿主激活都 spawn
    // 一个 chaosetd，子进程要先完整加载 65k 词库才发现单实例互斥体被占用
    // （实测 115/125 次全是空转）。先做一次非阻塞管道探测。
    if (daemonPipeExists()) return false;
    // 互斥体已存在但管道还没建好（daemon 正在加载词库）：已经在启动，绝不能再
    // spawn 第二个。此前只有 shell_worker 的两个调用点查互斥体，ensureDaemonConnected
    // 直达这里时会在加载窗口内空转 spawn。
    if (daemonMutexPresent()) return false;

    static volatile LONG lastAttempt = 0;
    const DWORD now = GetTickCount();
    const LONG prev = lastAttempt;
    if (prev != 0 && static_cast<DWORD>(now - static_cast<DWORD>(prev)) < 3000) return false;
    lastAttempt = static_cast<LONG>(now);

    wchar_t module[MAX_PATH] = {0};
    if (GetModuleFileNameW(g_hInst, module, MAX_PATH) == 0) return false;
    std::wstring dllDir(module);
    const size_t slash = dllDir.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    dllDir.resize(slash);
    const std::wstring exe = dllDir + L"\\chaosetd.exe";
    if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) return false;

    wchar_t appData[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, appData))) return false;
    const std::wstring dataDir = std::wstring(appData) + L"\\Chaoset";
    CreateDirectoryW(dataDir.c_str(), nullptr);

    std::wstring cmd = daemonQuote(exe) + L" -pipe" +
                       L" -dict " + daemonQuote(dataDir + L"\\dict.tsv") +
                       L" -seeddict " + daemonQuote(dllDir + L"\\dict.tsv") +
                       L" -userdict " + daemonQuote(dataDir + L"\\userdict.json") +
                       L" -log " + daemonQuote(dataDir + L"\\chaosetd.log");
    std::wstring mutableCmd = cmd;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    // lpCurrentDirectory 传 nullptr：daemon 所有路径都是绝对路径。
    // 优先 BREAKAWAY：TSF 宿主可能位于带 kill-on-close 的 Job 对象里。
    DWORD logErr = 0;
    BOOL ok = CreateProcessW(exe.c_str(), mutableCmd.data(), nullptr, nullptr, FALSE,
                             CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB,
                             nullptr, nullptr, &si, &pi);
    if (!ok) {
        logErr = GetLastError();
        if (logErr == ERROR_ACCESS_DENIED) {
            ok = CreateProcessW(exe.c_str(), mutableCmd.data(), nullptr, nullptr, FALSE,
                                CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
            if (!ok) logErr = GetLastError();
        }
    }
    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (diagBudget()) {
        if (ok) {
            diagPrintf(L"tsf.log", "已在后台发起 daemon 懒启动（chaosetd.exe 已拉起，正在加载词库）\n");
        } else {
            char errBuf[192];
            diagErrText(logErr, errBuf, static_cast<int>(sizeof(errBuf)));
            diagPrintf(L"tsf.log",
                       "daemon 懒启动失败：%s（AppContainer 宿主：%s；中文输入将不可用，按键原样放行）\n",
                       errBuf, diagYes(isAppContainer()));
        }
    }
    return ok;
}

// worker 线程专用：建立/等待 daemon 连接（有界，总共约 <=1s）。
// TSF 线程绝不调用——引擎 I/O 在每 TIP 的 EnginePump 线程，按键路径零等待。
bool ensureDaemonConnected(PipeTransport& transport) {
    if (transport.isConnected()) return true;
    if (transport.circuitOpen()) return false;
    ensureDaemonStarted();
    // daemon 首次加载 6.5 万词条约 100ms；刚发起时短等一轮，之后由下一次
    // 焦点/按键事件自然重试（worker 不会被每键调用）。
    for (int i = 0; i < 40; ++i) {
        transport.closeConn();
        if (transport.ensureConnected()) return true;
        if (!daemonPipeExists() && i > 5) break;
        Sleep(20);
    }
    return false;
}

// daemon 请求失败（连接还在但 session 方法返回 !ok）：每条 2s 最多记一次，
// 不随每个按键写日志。配合管道连接失败日志，可区分「根本没连上」与
// 「连上了但请求失败（超时/daemon 业务错误）」。
void diagDaemonRequestFailure(PipeTransport& transport, const char* op) {
    static DWORD last = 0;
    const DWORD now = GetTickCount();
    if (last != 0 && now - last < 2000) return;
    last = now;
    if (diagBudget()) {
        diagPrintf(L"tsf.log",
                   "daemon 请求失败：操作=%s 管道连接=%s（本次按键按降级策略处理）\n",
                   op, transport.isConnected() ? "已连接但请求超时/异常" : "未连接（daemon 不可达）");
    }
}

}  // namespace chaoset::win
