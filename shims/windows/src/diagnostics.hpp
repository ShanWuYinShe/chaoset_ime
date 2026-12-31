// 诊断日志（tsf.log / crash.log）与 VEH 崩溃取证。
//
// 叶子模块（docs/architecture.md §3.1）：不得 include/引用 TIP TU（tip.hpp /
// tip_*.cpp）的类型；由 win32.cpp（DLL 编排）与 TIP TU 向下编排。实现见 diagnostics.cpp。

#ifndef CHAOSET_WIN_DIAGNOSTICS_HPP_
#define CHAOSET_WIN_DIAGNOSTICS_HPP_

#include <windows.h>

namespace chaoset::win {

// 最后一次 TSF 操作（崩溃日志用；TIP 各入口只写这个原子值）。
enum DiagOp : LONG {
    kOpNone = 0,
    kOpActivate,
    kOpDeactivate,
    kOpTestKeyDown,
    kOpKeyDown,
    kOpRender,
    kOpPreedit,
    kOpCommit,
    kOpEndComposition,
    kOpCompositionTerminated,
    kOpCandidateClick,
};

extern volatile LONG g_lastOp;

const char* diagOpName(LONG op);
void diagHex64(char* out, unsigned long long v);
void diagStamp(char* out, int cap);
void diagWrite(const wchar_t* name, const char* text, int len);
void diagPrintf(const wchar_t* name, const char* fmt, ...);
bool diagBudget();
void diagTsfFail(const char* op, HRESULT hr);
void diagHostName(char* out, int cap);
// ---- 可读化辅助（叶子模块纯内存格式化，不写盘、不等待）----
// 中英模式文本：english=true → "英文模式"，false → "中文模式"。
const char* diagModeText(bool english);
// 布尔语义文本："是" / "否"。
const char* diagYes(bool v);
// HRESULT 中文可读说明（未知码回退为十六进制失败码），写入 UTF-8 字符串。
void diagHrText(HRESULT hr, char* out, int cap);
// Win32 错误码中文可读说明（管道忙/不存在/超时/权限/句柄无效等），写入 UTF-8 字符串。
void diagErrText(DWORD err, char* out, int cap);
// TSF 档案类型（TF_PROFILETYPE_*）中文说明。
const char* diagProfileTypeText(DWORD type);
bool diagModuleOf(const void* addr, char* module, int cap, char* offsetHex);
LONG CALLBACK diagCrashHandler(EXCEPTION_POINTERS* info);
void ensureCrashHandler();
// 动态卸载前撤销 VEH（否则宿主后续异常会跳进已卸载 DLL，见 diagnostics.cpp）。
void removeCrashHandler();

// tsf.log 的异步落盘入口。诊断是叶子模块，不能反向链接 TIP TU 的 ShellWorker：
// worker 段在 DllMain 里把 enqueueLogLine 注册进来。未注册时 tsf.log 直接丢弃，
// 绝不回退同步写盘（零阻塞契约）。
using AsyncLogFn = void (*)(const char* text, int len);
void diagSetAsyncLog(AsyncLogFn fn);

}  // namespace chaoset::win

#endif  // CHAOSET_WIN_DIAGNOSTICS_HPP_
