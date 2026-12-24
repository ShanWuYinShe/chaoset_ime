// checks_tsf.go：Windows TSF 壳专属契约（UI 宿主/托盘/零阻塞/生命周期/安装器/版本信息）。
//
// 文件名刻意不用 checks_windows.go：Go 把 `_windows.go` 后缀当作隐式 GOOS 构建约束，
// 在 macOS/Linux 上该文件会被排除，本机 `go run ./tools/checkuiparity` 直接编译失败。

package main

import (
	"fmt"
	"io/fs"
	"strings"
)

// UILess 能力契约（2026-11-05 建立，2026-11-15 官方协议落地）：
// 微软《UILess Mode Overview》明确要求 TIP 实现 ITfTextInputProcessorEx，否则
// 在 UILess 线程里**不会被激活**（连日志都不会有，所以「日志里 uiless=0」不是
// 证据）。官方协议（微软《UI less mode》+ 官方示例 SampleIME
// CCandidateListUIPresenter）：UILess 线程激活后经 ITfUIElementMgr::
// BeginUIElement 提交 ITfCandidateListUIElement——宿主 pbShow=TRUE 由宿主渲染，
// pbShow=FALSE 按官方语义 TIP 自绘（SDL2/Dota 2/CS2 即此路径，本壳回退 GDI
// 浮窗）。注册 TFCAT_TIPCAP_UIELEMENTENABLED 的前提是 ITfUIElementMgr 实现
// 真实存在——2026-10-30「只声明不实现」曾致开始菜单候选窗完全消失，本次随
// ui_element 模块落地后正牌注册，声明与实现一致。
// 回退开关 cachedUilessActivate（HKCU UILessActivate，缺省 1）必须保留，
// 宿主异常时可一键恢复「UILess 线程不激活」的旧行为。
//
// 锚点契约（2026-11-15 用户 Dota 2 真机反馈）：UILess 宿主的 GetTextExt 不可信，
// 但游戏会经 IMM32 兼容层（ImmSetCompositionWindow / ImmSetCandidateWindow）把
// 聊天输入框位置写进窗口输入上下文（HIMC）——那是宿主自己给出的真实输入区坐标。
// 候选窗锚点必须先读它（updateGameCaretAnchor），并用同值回写组字窗位置，把固定
// 贴在屏幕左上角的系统拼音组字窗挪到输入区；拿不到时才退回 GDI 光标/鼠标旧链。
func checkUILessCapability(fsys fs.FS, problems *[]string) {
	const group = groupUILess
	// 探测实证（2026-11-15）：只断言函数名 "cachedUilessActivate" 锁不住调用点——
	// 定义留在 config.cpp 时，把 ActivateEx 里的调用删掉回归旧「不激活」行为，
	// 断言仍绿。必须锁**调用形态**（开关被 ActivateEx 实际调用）与决策理由注释，
	// 后来者删任一处都会红。
	checkContains(fsys, problems, group, winShell,
		"ITfTextInputProcessorEx",      // 接口声明（Windows SDK 规范）
		"ActivateEx(",                  // 实现
		"IID_ITfTextInputProcessorEx",  // SDK 原生 IID 做 QI 匹配
		"TF_TMAE_UIELEMENTENABLEDONLY", // 标志位判定入日志
		// 回退开关必须在 ActivateEx 调用点使用（锁函数名锁不住调用被删，见上）：
		"if (!cachedUilessActivate()) {",
		"照常激活", // 决策理由注释：UILess 线程照常激活，删注释即红
		// ---- 官方 UILess 协商（ITfUIElementMgr / ITfCandidateListUIElement）----
		"ITfUIElementMgr",               // 协商管理器（Activate QI）
		"BeginUIElement(",               // 官方协商入口（render 提交候选元素）
		"UpdateUIElement(",              // 数据变化差量通知
		"EndUIElement(",                 // 关闭收口（endCandidatesUiElement）
		"ITfCandidateListUIElement",     // 候选列表元素
		"IID_ITfCandidateListUIElement", // SDK 原生 IID
		"RegisterCategory(CLSID_ChaosetTIP, GUID_TFCAT_TIPCAP_UIELEMENTENABLED",
		"声明与实现一致", // 类别注册前提：实现真实存在（防 2026-10-30 事故复发）
		// UILess 候选默认自绘（Direct2D，失败回退 GDI；通用，无宿主名单；2026-11-15 实测名单式
		// 特判不可持续）；官方协商是显式开关——锁开关在 render 的调用形态，
		// 绕过/默认启用都会红。
		"cachedUiElementRender() && presentCandidatesUiElement()",
		"if (!cachedUiElementRender()) {",
		// UILess 宿主 GetTextExt 不可信（实测垃圾坐标致候选窗飞左上角）：
		// 锚点必须跳过采信，改走宿主经 IMM32 兼容层给出的真实输入区坐标
		// （updateGameCaretAnchor：游戏用 ImmSetCompositionWindow /
		// ImmSetCandidateWindow 把输入框位置写进 HIMC，SDL2 系宿主即如此），
		// 并用同值回写组字窗位置——系统默认组字窗固定在屏幕左上角是
		// 2026-11-15 用户实测的另一个问题。删任一实现/日志取证即红。
		"一律**不采信** GetTextExt",
		"updateGameCaretAnchor(ctx)",
		"宿主自己给出的真实输入区",
		"ImmGetCompositionWindow(",
		"ImmGetCandidateWindow(",
		"ImmSetCompositionWindow(",
		"ImmGetContext(",
		"ImmReleaseContext(",
		// 真机排障证据：锚点来源/宿主原始坐标与 GetTextExt 原始值各记一条
		// （游戏内问题真机才能复现，日志是唯一取证通道，删掉即失去定位能力）。
		"gameanchor host=%p",
		"gameanchor unusable host=%p",
		"uiless gettextext hr=0x%08lX",
	)
}

// 焦点兜底契约（2026-11-05）：Windows 11 开始菜单/搜索**不投递
// OnSetFocus(FALSE)**（实机：关闭开始菜单重开，上一轮拼音与候选窗仍在）。
// 必须有系统级前台事件兜底，且清理只能发生在 TIP 线程的按键入口——
// 前台回调里不得碰 TSF（旧上下文可能已销毁）。
func checkForegroundFallback(fsys fs.FS, problems *[]string) {
	const group = groupForegroundFallback
	checkContains(fsys, problems, group, winShell,
		"SetWinEventHook(EVENT_SYSTEM_FOREGROUND",
		"onForegroundChanged",
		"pendingStaleReset_",
		"applyPendingStaleReset();",                // 必须在按键入口被调用
		"stale state dropped (foreground changed)", // 留证据，便于排障
	)
}

// 输入法激活判据契约（2026-11-05 用户反馈「选定的输入法不是 chaoset 时按 Shift
// 仍有中英提示」）：TSF 在某些宿主里会把按键继续投给未激活的 TIP，因此必须在
// 按键入口查询「本线程激活的输入处理器是不是我们」（
// ITfInputProcessorProfileMgr::GetActiveProfile），不是就整键放行。
// 四个按键入口（Test/Key × 按下/抬起）都要有这道闸门。
func checkActiveProfileGate(fsys fs.FS, problems *[]string) {
	const group = groupActiveGate
	checkContains(fsys, problems, group, winShell,
		"ITfInputProcessorProfileMgr", "GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD",
		"bool isActiveTip()", "bailOutIfInactive",
		"TF_PROFILETYPE_INPUTPROCESSOR", "CLSID_ChaosetTIP",
	)
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		if n := strings.Count(string(data), "if (bailOutIfInactive())"); n < 4 {
			*problems = append(*problems, fmt.Sprintf(
				"%s：bailOutIfInactive() 闸门只有 %d 处，应为 4 处"+
					"（OnTestKeyDown/OnTestKeyUp/OnKeyDown/OnKeyUp）", group, n))
		}
	}
	checkKeyDownRecovery(fsys, problems)
}

// 按键路径按需激活契约（issue #162）：部分宿主（WinUI / Windows 11 新版记事本等）
// 只投递按键、不投递 OnSetFocus / OnSetThreadFocus，inputActive_ 会永久停在 false，
// 用户表现为「打开程序后不能立马输入中文，等也没用」。OnTestKeyDown / OnKeyDown
// 入口在 bailOutIfInactive 之前调 ensureActiveForKeyDown：
//   - 预筛只读本地缓存 inputActive_ / profileActive_，任一不满足即零动作、零查询；
//   - 只有「档案缓存为本输入法 + 本进程在前台」才补一次 updateInputActive(true)，
//     真正的档案复核仍在 updateInputActive 内（isActiveTip 实时查询）；
//   - profileActive_ 必须在 isActiveTip 每条返回路径与两条失活收口同步，否则缓存
//     会把「已切走」误判为「仍是我们」；
//   - KeyUp 入口不得触发按需激活（修饰键永不消费）。
func checkKeyDownRecovery(fsys fs.FS, problems *[]string) {
	const group = groupActiveGate
	data, err := fs.ReadFile(fsys, winShell)
	if err != nil {
		return
	}
	src := string(data)
	if body, line, ok := cppFunctionBody(src, "void ChaosetTIP::ensureActiveForKeyDown()"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 ensureActiveForKeyDown()", group, winShell))
	} else {
		code := stripCppComments(body)
		for _, need := range []string{
			"if (inputActive_ || !profileActive_) return;",
			"if (!foregroundIsSelf()) return;",
			"updateInputActive(true)",
		} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 ensureActiveForKeyDown（约第 %d 行）缺少 %q", group, winShell, line, need))
			}
		}
	}
	for _, cb := range []struct{ name, sig string }{
		{"OnTestKeyDown", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnKeyDown", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM"},
	} {
		body, line, ok := cppFunctionBody(src, cb.sig)
		if !ok {
			continue
		}
		code := stripCppComments(body)
		gate := strings.Index(code, "bailOutIfInactive()")
		if gate < 0 || !strings.Contains(code[:gate], "ensureActiveForKeyDown()") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 %s（约第 %d 行）未在 bailOutIfInactive() 之前调用 ensureActiveForKeyDown()",
				group, winShell, cb.name, line))
		}
	}
	for _, cb := range []struct{ name, sig string }{
		{"OnTestKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
	} {
		if body, _, ok := cppFunctionBody(src, cb.sig); ok &&
			strings.Contains(stripCppComments(body), "ensureActiveForKeyDown()") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 %s 不得触发按需激活（修饰键永不消费）", group, winShell, cb.name))
		}
	}
	// isActiveTip 三条返回路径 + Deactivate + switchToInactiveProfile。
	if n := strings.Count(stripCppComments(src), "profileActive_ = "); n < 5 {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 的 profileActive_ 同步点只有 %d 处，应不少于 5 处（isActiveTip 全部返回路径 + Deactivate + switchToInactiveProfile）",
			group, winShell, n))
	}
}

// 崩溃日志契约（2026-11-05）：crash.log 只允许记录**错误级**异常。
// 曾经什么都记，结果 AppContainer 宿主里堆了 197 条「崩溃」，实际全是宿主
// 自己抛出又接住的 COM/RPC 首次异常（pid 一直没变、进程一直活着）。
// NTSTATUS 严重性位非 0xC0000000 档的一律跳过。
func checkCrashLogFilter(fsys fs.FS, problems *[]string) {
	const group = groupCrashLog
	checkContains(fsys, problems, group, winShell,
		"0xF0000000u) != 0xC0000000u", // 严重性位过滤
		"EPT_S_NOT_REGISTERED",        // 决策理由留档
	)
}

// 中英状态指示器 / 设置窗宿主契约（2026-11-05 用户反馈后的架构定稿）：
//
// 用户反馈「中英文模式提示完全乱套：输入光标、鼠标附近、任务栏都在显示，
// 任务栏甚至同时多个；开始菜单里点设置齿轮没反应」。根因：
//   - TSF 把 TIP 加载进每个宿主进程（实机 explorer.exe 单进程 4 个实例），
//     TIP 进程内自绘托盘 = 每个实例一个图标，且 enMode_ 每实例独立（中/英混显）；
//   - 托盘不可用时的浮动 toast 兜底，加上候选窗锚点会退化成鼠标坐标，
//     就成了「光标附近 + 鼠标附近」两处提示。
//
// 定稿架构：中英模式仍写 TSF 线程隔间（语义/兼容），但**显示只由每用户会话
// 唯一的 UI 宿主进程（chaoset-ui.exe）负责**——它持有唯一托盘图标，TIP 只通过
// 命名管道上报模式；设置窗也由它创建（开始菜单/搜索是 Low IL AppContainer，
// TIP 自己创建窗口会被 z 序 band 压住、也无法 CreateProcess/文件对话框）。
// 不许回退成 TIP 自绘托盘或 toast 兜底。
func checkModeIndicator(fsys fs.FS, problems *[]string) {
	const group = groupModeIndicator
	checkContains(fsys, problems, group, winShell,
		"GUID_COMPARTMENT_KEYBOARD_OPENCLOSE",
		"syncModeCompartment",
		"IID_ITfCompartmentMgr",
		"VT_I4", // 隔间值类型（非零 = 键盘打开/中文）
	)
	// TIP 侧只上报，不持有任何托盘/浮窗兜底。
	checkExcludes(fsys, problems, group, winShell,
		"modeTray_", "ModeTray", "showModeToast(",
	)
	checkContains(fsys, problems, group, winShell,
		"reportModeToUi", "uiSendCommand", "chaoset-ui.exe",
		"openSettingsViaUi", "LaunchSettingsCenter",
	)
	// UI 宿主实现（在 DLL 内）：唯一托盘、命令管道、单实例、设置窗入口。
	checkContains(fsys, problems, group, winShell,
		"class UiTray", "Shell_NotifyIconW", "makeGlyphIcon", "TaskbarCreated",
		"g_liveTrayWindows", // 托盘窗口过程在 DLL 内，必须防卸载
		"runUiHost", "ChaosetRunUi", "ChaosetUi-", "ALL APPLICATION PACKAGES",
		"S-1-15-2-1",  // DACL: ALL APPLICATION PACKAGES（AC 宿主才能写）
		"ML;;NW;;;LW", // SACL: 低完整性 NO_WRITE_UP
		"LaunchSettingsCenter",
	)
	// 初始化/切换/焦点回来都必须上报，否则托盘会停在旧模式。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		if n := strings.Count(string(data), "reportModeToUi("); n < 3 {
			*problems = append(*problems, fmt.Sprintf(
				"%s：reportModeToUi( 只有 %d 处，应至少 3 处"+
					"（Activate / 切换模式 / 焦点回来）", group, n))
		}
		// 设置中心启动入口只允许出现在 UI 宿主路径里（UI 宿主消息处理 + 首启
		// --settings + 托盘菜单），且候选栏齿轮只发管道请求。
		if n := strings.Count(string(data), "LaunchSettingsCenter"); n < 3 {
			*problems = append(*problems, fmt.Sprintf(
				"%s：LaunchSettingsCenter 只有 %d 处，应至少 3 处"+
					"（UI 宿主消息 / 首启 --settings / 托盘菜单）", group, n))
		}
	}
	// TIP 的齿轮入口必须走管道（AC 宿主内 TIP 不能 CreateProcess）。
	checkContains(fsys, problems, group, winShell,
		"void ChaosetTIP::showSettingsWindow() {", "if (openSettingsViaUi()) return;")
	// UI 宿主退出必须 join 管道线程后才能返回（ui_main 随后 FreeLibrary；
	// 线程若还阻塞在 ConnectNamedPipe/ReadFile 会进已卸载代码——2026-11-05 评审 P0）。
	checkContains(fsys, problems, group, winShell,
		"g_uiStopEvent", "CancelSynchronousIo(", "WaitForSingleObject(pipeThread")
	// 命令管道必须加 PIPE_REJECT_REMOTE_CLIENTS，且服务端读命令有超时
	// （连上不发数据不能永久占住单线程服务）。
	checkContains(fsys, problems, group, winShell,
		"PIPE_REJECT_REMOTE_CLIENTS", "PeekNamedPipe(", "deadline")
	// 设置失败不得静默：必须留日志并给用户可见反馈（否则回归无人发现）。
	checkContains(fsys, problems, group, winShell,
		"open settings failed", "设置窗口打不开：chaoset-ui.exe 未运行")
	// AppContainer 内 UI 未运行时由 daemon 代拉起（IPC "ui"），不能静默失败。
	checkContains(fsys, problems, group, winShell,
		"ensureUiHostStartedByDaemon", "session_.ensureUiHost(settings)")
	checkContains(fsys, problems, group, ipcServer, "\"ui\" =>")
	checkContains(fsys, problems, group, "crates/chaosetd/src/ui.rs", "chaoset-ui.exe", "ensure_ui_host")
	checkContains(fsys, problems, group, "crates/chaosetd/src/ui.rs", "单例 UI 宿主仅 Windows 支持")
	// 构建/打包/安装三条链路都必须带上 UI 宿主，否则托盘与设置窗整体不可用。
	checkContains(fsys, problems, group, winBuild,
		"chaoset-ui.exe", "ui_main.cpp", "ChaosetRunUi")
	checkContains(fsys, problems, group, winPackageMsvc,
		"chaoset-ui.exe", "ChaosetRunUi")
	checkContains(fsys, problems, group, winInstaller,
		"chaoset-ui.exe", "ChaosetUi")
	checkContains(fsys, problems, group, ".github/workflows/release.yml",
		"chaoset-ui.exe", "ChaosetRunUi")
}

// 带 owner 的 TOPMOST 窗口显示时会把 owner 所在窗口组抬到前面，所以 owner
// 必须是**当前前台窗口且属于本进程**，不得用 TSF 上下文推出来的窗口
// （那可能是另一个窗口的，用户会看到「弹窗但焦点不动」）。
func checkPopupOwner(fsys fs.FS, problems *[]string) {
	const group = groupPopupOwner
	// Windows：统一经 popupOwner() 取 owner。
	// 2026-11-08 wave1：owner 判定从 win32.cpp 迁到 winutil.cpp（候选窗/提示条
	// 两个叶子 TU 共用，避免反向依赖 TIP TU）；规则本身不变，防回退断言留在 winShell 聚合上。
	checkContains(fsys, problems, group, winShell,
		"HWND popupOwner()", "candidateWnd_.setOwner(popupOwner());")
	// 不得回退为用上下文窗口当 owner。
	checkExcludes(fsys, problems, group, winShell, "setOwner(hostWindowOf(ctx))")
	// 候选窗创建时不得再兜底取前台窗口当 owner——那会绕过「只给 shell 宿主
	// 设 owner」的规则，让 Chrome/Firefox 多窗口互相顶到前面（实机 2026-11-05）。
	checkExcludes(fsys, problems, group, winShell, "owner = GetForegroundWindow();")
	// 跨进程 owner 必须被排除（否则会把别人进程的窗口带上来）。
	checkContains(fsys, problems, group, winShell, "pid != GetCurrentProcessId()")
	// **只有沉浸式 shell 宿主才需要 owner**：普通桌面宿主带 owner 会让同进程的
	// 另一个窗口被抬到前面（Firefox 多窗口实机复现）。判定必须集中在一处。
	checkContains(fsys, problems, group, winShell,
		"bool shellHostNeedsOwner()", "if (!shellHostNeedsOwner()) return nullptr;",
		"startmenuexperiencehost.exe", "searchapp.exe")
	// 判定实现必须落在叶子模块 winutil.cpp，而不是散在 TIP TU。
	checkContains(fsys, problems, group, "shims/windows/src/winutil.cpp", "HWND popupOwner()")
	// 前台事件回调里不得碰 TSF（ITfContext::GetActiveView 等 COM）：合成窗口
	// HWND 必须在 TSF 线程缓存（composeHostWnd_），回调只做纯 Win32 比较。
	//（2026-11-05 回归审计 P2-3）
	checkContains(fsys, problems, group, winShell, "composeHostWnd_")
	checkExcludes(fsys, problems, group, winShell,
		"compCtx_ != nullptr ? hostWindowOf(compCtx_) : nullptr")
	// issue #162：候选窗显示/改尺寸不得重排 owner 的 z 序——带 owner 的 TOPMOST
	// 窗口一 SetWindowPos 就会把 owner 所在窗口组抬到前面，自动布局宿主跟着
	// 重排（表现为输入框尺寸/位置被候选窗带着变化）。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		body, line, ok := cppFunctionBody(string(data), "void CandidateWindow::layoutAndPosition()")
		if !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 CandidateWindow::layoutAndPosition()", group, winShell))
		} else if code := stripCppComments(body); !strings.Contains(code, "SWP_NOOWNERZORDER") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 layoutAndPosition（约第 %d 行）SetWindowPos 缺少 SWP_NOOWNERZORDER（候选窗不得重排 owner z 序）",
				group, winShell, line))
		}
	}
	// 模式提示条同样：它的 owner 恰好只在开始菜单/搜索/explorer 这类自动布局宿主上
	// 设置，显示/改尺寸时也必须带 SWP_NOOWNERZORDER（issue #162 同类问题：候选窗修了 Toast 漏了）。
	if data, err := fs.ReadFile(fsys, "shims/windows/src/mode_toast.cpp"); err == nil {
		code := stripCppComments(string(data))
		if n, m := strings.Count(code, "SetWindowPos("), strings.Count(code, "SWP_NOOWNERZORDER"); n == 0 || n != m {
			*problems = append(*problems, fmt.Sprintf(
				"%s：mode_toast.cpp 有 %d 处 SetWindowPos 但只有 %d 处带 SWP_NOOWNERZORDER（Toast 不得重排 owner z 序）", group, n, m))
		}
	}
	// issue #162：同一次合成内本轮探不到锚点时沿用上一轮有效锚点，不再落到
	// GDI 光标/鼠标兜底——XAML/CoreText 宿主没有 GDI caret，对刚 SetText 的范围
	// GetTextExt 会间歇失败，旧实现在文本矩形与鼠标位置间来回跳（候选窗闪烁）。
	checkContains(fsys, problems, group, winShell,
		"const bool hadCaret = caretFound_;",
		"if (!caretFound_ && hadCaret) {",
		"// 本轮没探到、上一轮有：沿用旧锚点与精度标记，不落到兜底链。")
}

// checkWindowsVersionInfo 锁住「安装程序与 Windows 二进制都带版本信息 / app
// 信息」契约（2026-11-06 用户反馈：ChaosetSetup.exe 属性页全空，无法判断
// 装的是哪一版）。版本号必须来自单一真源 scripts/version.sh——NSIS 用注入的
// ${VERSION}/${VERSION_QUAD}，资源模板用 @VERSION@ 占位符，
// 任何一处写死数字都会被 make check-version 拦下。
//
// 发行面 Rust 化后，Rust exe（chaosetctl / chaosetd / chaoset-settings）也必须带
// VS_VERSION_INFO：ctl/daemon 由 build.rs 从同一份 rc 模板 + CHAOSET_VERSION_QUAD
// 注入，scripts/check_windows_version_info.py 统一校验包内所有 PE 二进制与图标资源。
func checkWindowsVersionInfo(fsys fs.FS, problems *[]string) {
	const group = groupWindowsVersionInfo
	// 安装器 EXE：VS_FIXEDFILEINFO（数字 4 段）+ 属性页字符串键。
	checkContains(fsys, problems, group, winInstaller,
		"VIProductVersion", "VIFileVersion", "VIAddVersionKey",
		`"ProductName"`, `"CompanyName"`, `"LegalCopyright"`,
		`"FileDescription"`, `"FileVersion"`, `"ProductVersion"`,
		`"OriginalFilename"`, `"InternalName"`, `"Comments"`,
		`"Chaoset 拼音输入法"`, `"ShanWuYinShe"`)
	// 卸载注册表（已安装的应用）：显示版本、安装位置、安装日期、帮助/
	// 主页/更新链接与体积等 app 元数据；InstallDate 必须是标准格式。
	checkContains(fsys, problems, group, winInstaller,
		`"DisplayVersion"`, `"InstallLocation"`, `"InstallDate"`,
		`"HelpLink"`, `"URLInfoAbout"`, `"URLUpdateInfo"`,
		`"EstimatedSize"`, `"NoModify"`, `"NoRepair"`,
		"${GetTime}")
	// 版本号不得写死：全部走注入的 define / 占位符。
	checkContains(fsys, problems, group, winInstaller,
		`"${VERSION}"`, `"${VERSION_QUAD}"`,
		"VIProductVersion \"${VERSION_QUAD}\"")
	checkExcludes(fsys, problems, group, winInstaller,
		`"DisplayVersion" "0.`, `VIProductVersion "0.`)
	// Windows 二进制资源模板：图标 + VS_VERSION_INFO，版本号用占位符。
	checkExists(fsys, problems, group, winResource)
	checkContains(fsys, problems, group, winResource,
		`1 ICON "chaoset.ico"`, "VS_VERSION_INFO VERSIONINFO",
		"FILEVERSION", "PRODUCTVERSION", "StringFileInfo", "VarFileInfo",
		`"CompanyName"`, `"FileDescription"`, `"FileVersion"`,
		`"ProductName"`, `"ProductVersion"`, `"LegalCopyright"`,
		"@VERSION@", "@VERSION_QUAD@", "@VER_MAJOR@",
		"@FILE_DESCRIPTION@", "@ORIGINAL_FILENAME@", "@FILE_TYPE@")
	// 发行链切到 Rust 后，Makefile 只负责把版本注入 cargo（build.rs 生成 PE 资源）；
	// Windows 原生资源/NSIS 调用在 package_msvc.sh，mingw 本地链在 build.sh。
	checkContains(fsys, problems, group, makefile,
		"CHAOSET_BUILD_VERSION", "CHAOSET_VERSION_QUAD")
	checkContains(fsys, problems, group, winPackageMsvc,
		"@VERSION@", "@VERSION_QUAD@", "/c 65001",
		"chaoset-ui.rc", "cargo build", "--bin chaosetctl",
		"chaosetctl.exe", "/DVERSION_QUAD")
	checkContains(fsys, problems, group, winBuild,
		"@VERSION@", "@VERSION_QUAD@", "-c 65001",
		"ui.gen.rc", "ui_rc.o",
		"gen_rc", "VERSION_QUAD", "-Wl,--export-all-symbols")
	// 发行面 Rust 化：chaosetctl/chaosetd 由 build.rs 从同一份 rc 模板注入版本资源。
	for _, path := range []string{rustCtlBuildScript, rustDaemonBuildScript} {
		checkContains(fsys, problems, group, path, "chaoset.rc", "CHAOSET_VERSION_QUAD")
	}
	// 发行包自检必须真的验证版本资源与图标（包内 Rust exe 全部在 DEFAULT_FILES 里），
	// 而不只是「文件存在」。
	checkContains(fsys, problems, group, winVersionCheck,
		"DEFAULT_FILES", "chaosetctl.exe", "chaosetd.exe", "chaoset-settings.exe",
		"RT_GROUP_ICON")
	checkContains(fsys, problems, group, releaseYML,
		"check_windows_version_info.py", "ChaosetSetup.exe")
}

// checkInactiveNoAction 锁住 2026-11-06 用户反馈的契约：**输入法未激活时不许有
// 任何动作**（不拦按键、不弹窗、不占屏幕、不挂全局钩子），且所有浮窗都不能
// 在别人的应用上面挡鼠标/卡住宿主。
//
// 背景（用户实机反馈）：系统设置、开始菜单等 Win10/11 应用被卡住，鼠标点击
// 打开的应用无效。根因是候选窗（WS_EX_TOPMOST 且要收鼠标点选）在非激活时
// 仍可能留在屏幕上，以及 Activate 在宿主 UI 线程上串了一堆同步阻塞操作
// （CreateProcess、管道重试 3×20ms、全局 SetWinEventHook）。
func checkInactiveNoAction(fsys fs.FS, problems *[]string) {
	const group = groupInactiveNoAction
	// 候选窗必须有「激活门」：非激活时连 show() 都不许走到建窗。
	checkContains(fsys, problems, group, winShell,
		"setActiveGate", "activeGate_")
	// 门必须在 show() 的**最前面**生效（只声明成员不算：变异测试证明过，
	// 删掉 show 里的判断时上面的 checkContains 仍然通过）。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		sig := "void CandidateWindow::show(HINSTANCE hinst, POINT pt, int lineH, const chaoset::Comp& comp, CandidateWindowHost* host) {"
		i := strings.Index(text, sig)
		if i < 0 {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少候选窗 show() 入口", group, winShell))
		} else {
			end := i + 300
			if end > len(text) {
				end = len(text)
			}
			if !strings.Contains(text[i:end], "activeGate_") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的候选窗 show() 未先判 activeGate_（非激活不许建/显示 TOPMOST 窗口）",
					group, winShell))
			}
		}
	}
	// 四个按键入口都必须先过激活闸门（顺序即语义：闸门在最前）。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		for _, sig := range []string{
			"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyDown(",
			"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyDown(",
			"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyUp(",
			"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyUp(",
		} {
			i := strings.Index(text, sig)
			if i < 0 {
				*problems = append(*problems, fmt.Sprintf("%s：%s 缺少按键入口 %q",
					group, winShell, sig))
				continue
			}
			// 入口函数体前 ~200 字节内必须出现 bailOutIfInactive()。
			end := i + 400
			if end > len(text) {
				end = len(text)
			}
			if !strings.Contains(text[i:end], "bailOutIfInactive()") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 %s 未在入口先调 bailOutIfInactive()（非激活必须整键放行）",
					group, winShell, sig))
			}
		}
	}
	// 渲染/提示同样必须受激活约束（render 有多个非按键调用点）。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		for _, sig := range []struct{ entry, gate string }{
			{"void ChaosetTIP::render(ITfContext* pic) {", "inputActive_"},
			{"void ChaosetTIP::showToast(const wchar_t* text, bool allowMouseAnchor) {", "isActiveTip()"},
		} {
			i := strings.Index(text, sig.entry)
			if i < 0 {
				*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 %q", group, winShell, sig.entry))
				continue
			}
			end := i + 600
			if end > len(text) {
				end = len(text)
			}
			if !strings.Contains(text[i:end], sig.gate) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 %q 未先判断 %s（非激活不许渲染/弹窗）",
					group, winShell, sig.entry, sig.gate))
			}
		}
	}
	// 宿主 UI 线程上不许有阻塞：Activate/OnSetFocus 里的 daemon 预热必须走
	// 后台线程，设置窗拉起不许长 Sleep。
	checkContains(fsys, problems, group, winShell,
		"warmDaemonInBackgroundOnce", "uiSendCommandFast")
	checkExcludes(fsys, problems, group, winShell,
		"for (int i = 0; i < 50; ++i) {")
	// 全局前台钩子必须按需注册/可撤销（不能每个 TIP 实例无条件挂）。
	checkContains(fsys, problems, group, winShell,
		"shouldWatchForeground", "ensureForegroundHook", "unhookForeground")
	// 「彻底退场」：失焦/停用不是只 hide()，而是销毁窗口 + 撤钩子。
	checkContains(fsys, problems, group, winShell,
		"retireUiCompletely", "candidateWnd_.destroy()", "toast_.destroy()")
	// 激活判定必须 fail-closed：查询不到就不许有动作（旧实现 return true，
	// 会让「不确定」时的后台实例继续建窗/挂钩子/处理按键）。
	checkExcludes(fsys, problems, group, winShell,
		"if (profileMgr_ == nullptr) return true;")
	// 拉起进程的副作用（daemon/UI 宿主预热）只能在「真正激活」时发生，且每
	// 实例只发一次（旧实现每次焦点回来都发 → worker 反复 spawn chaosetd，
	// 2026-11-07 用户看到 tsf.log 大量 daemon lazy start）。
	checkContains(fsys, problems, group, winShell,
		"updateInputActive(", "void warmDaemonInBackgroundOnce()", "if (warmed_) return;")
	// 设置窗拉起**不许轮询**：daemon 侧用 --settings 拉起，UI 宿主自己弹窗 /
	// 自己转发（2026-11-06 用户质疑「5×20ms 轮询在干什么」）。
	checkContains(fsys, problems, group, winShell,
		"ensureUiHostStartedByDaemon(/*settings=*/true)")
	checkContains(fsys, problems, group, ipcServer, `"settings"`)
	checkContains(fsys, problems, group, "crates/chaosetd/src/ui.rs", "--settings")
	checkExcludes(fsys, problems, group, winShell,
		"if (uiSendCommand(\"settings\", 1)) return;")
	// 失焦分支必须走「彻底退场」而不是只 hide（用户要求：失去焦点后
	// 候选窗之类全部消失、取消任何钩子）。变异测试证明只查 retireUiCompletely
	// 是否存在不够——它可能被定义但失焦路径没调。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		sig := "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground) {"
		i := strings.Index(text, sig)
		if i < 0 {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 OnSetFocus", group, winShell))
		} else {
			end := i + 1200
			if end > len(text) {
				end = len(text)
			}
			body := text[i:end]
			if !strings.Contains(body, "retireUiCompletely()") &&
				!strings.Contains(body, "setActiveGate(false)") &&
				!strings.Contains(body, "updateInputActive(false)") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 OnSetFocus 失焦分支未彻底退场（必须调 retireUiCompletely()）",
					group, winShell))
			}
		}
	}
}

// checkTrayAndModeScope 锁住 2026-11-06 用户要求的三件事，以及 2026-11-11
// 两档作用域/TSF 焦点重构（spec §2.2–§2.5）：
//  1. 托盘左键 = 切换中英、右键 = 弹菜单（旧实现左键打开设置、右键无处理）；
//  2. 中英状态只有两档作用域（global/window），且状态同步只在获得焦点/
//     激活时做一次——按键热路径不许做跨进程查询（性能要求）；
//  3. 设置窗改卡片式布局（左导航三页 + 右侧分组卡片 + 页脚版本号 + 滚动）。
//  4. TSF 焦点原语：ITfThreadFocusSink（线程 UI 焦点）+
//     ITfActiveLanguageProfileNotifySink（输入法之间切换），focused_ 判定不再
//     用 GetForegroundWindow 的 pid 启发式。
//  5. 托盘可见性由 TSF 信号事件驱动（issue #3 后语义＝本输入法是否被系统选中，
//     与输入焦点解耦）：active 1（显示并设 owner）/ active 0（只在输入法被切走
//     时上报，是唯一隐藏入口）；UI 宿主保留单活跃 owner 记账与 300ms 防抖，
//     无心跳/轮询定时器。
//
// checkTrayPalette 任务栏「中/英」托盘键帽配色（docs/ui-parity.md「托盘键帽配色」）：
// 英文模式并入蓝白浮窗浅色族（此前象牙白瓷键帽为暖陶配色残留），中文模式底色与
// 候选窗浅色高亮蓝/设置窗 accent 同值。以 ui_host.cpp 的整行三元片段锁住底/边框/
// 文字三值（顶边高光为键帽造型语义，不锁）。改配色须同步 docs 表与本断言。
func checkTrayPalette(fsys fs.FS, problems *[]string) {
	checkContains(fsys, problems, groupTrayPalette, winShell,
		"const COLORREF clrBody = english ? RGB(255, 255, 255) : RGB(0, 102, 235);",
		"const COLORREF clrBorder = english ? RGB(229, 229, 229) : RGB(0, 82, 190);",
		"const COLORREF clrText = english ? RGB(29, 29, 31) : RGB(255, 255, 255);",
	)
}

func checkTrayAndModeScope(fsys fs.FS, problems *[]string) {
	const group = groupTrayModeScope
	checkContains(fsys, problems, group, winShell,
		"kUiToggleModeMsg", "showTrayMenu", "TrackPopupMenu",
		"WM_RBUTTONUP", "WM_LBUTTONUP", "打开设置…", "关于 Chaoset")
	// 左键必须切中英：托盘回调里投递 toggle 消息。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		i := strings.Index(text, "if (ev == WM_LBUTTONUP) {")
		if i < 0 {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少左键分支", group, winShell))
		} else {
			end := i + 400
			if end > len(text) {
				end = len(text)
			}
			if !strings.Contains(text[i:end], "kUiToggleModeMsg") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的左键分支未切换中英（应投递 kUiToggleModeMsg）", group, winShell))
			}
		}
	}
	// 作用域只有两档（System/Process）+ 持久化；旧值只在读取路径归一化。
	checkContains(fsys, problems, group, winShell,
		"enum class ModeScope", "ModeScope::System", "ModeScope::Process",
		"uiLoadModeScope", "uiSaveModeScope")
	checkExcludes(fsys, problems, group, winShell,
		"ModeScope::Global", "ModeScope::Window",
		"windowModes()", "focusWindowKey()", "ITfThreadMgrEventSink",
		"IID_ITfThreadMgrEventSink")
	// 旧存储值迁移必须真的留在读取路径（window→Process；未知/空→System）。
	checkContains(fsys, problems, group, winShell,
		`_wcsicmp(buf, L"system") == 0`, `_wcsicmp(buf, L"process") == 0`,
		`_wcsicmp(buf, L"window") == 0`, "return ModeScope::Process;",
		"return ModeScope::System;")
	// 热路径只读本地缓存：currentEnglish() 内不许出现跨进程查询（uiQueryMode）；
	// System 档 300ms 权威 TTL 复读（readHkcuEnglish）、Process 档进程级状态
	// （processEnglish）都必须存在。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		if body, line, ok := cppFunctionBody(text, "bool ChaosetTIP::currentEnglish()"); ok {
			code := stripCppComments(body)
			if strings.Contains(code, "uiQueryMode") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 currentEnglish()（约第 %d 行）在按键热路径做跨进程查询（应在焦点/激活时同步）",
					group, winShell, line))
			}
			for _, need := range []string{"readHkcuEnglish", "300", "processEnglish"} {
				if !strings.Contains(code, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 currentEnglish()（约第 %d 行）缺少 %q——System 档需按 TTL 复读 HKCU 镜像 / Process 档读进程状态",
						group, winShell, line, need))
				}
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 currentEnglish()", group, winShell))
		}
	}
	checkContains(fsys, problems, group, winShell,
		"syncEnglishFromAuthority", "PIPE_ACCESS_DUPLEX", "uiQueryMode",
		"static bool& processEnglish()")
	// TSF 焦点/输入法切换原语：两个 sink + ITfSource Advise/Unadvise 成对。
	// ITfThreadFocusSink 判线程 UI 焦点（替换 GetForegroundWindow pid 启发式）；
	// ITfActiveLanguageProfileNotifySink 在「输入法之间切换」时通知（宿主常常
	// 不调 Deactivate，靠它立即收口）。
	checkContains(fsys, problems, group, winShell,
		"ITfThreadFocusSink", "ITfActiveLanguageProfileNotifySink", "IID_ITfSource",
		"IID_ITfThreadFocusSink", "IID_ITfActiveLanguageProfileNotifySink",
		// 2026-11-13 托盘常显收口：键盘布局切换只有激活档案 sink 会通知。
		"IID_ITfInputProcessorProfileActivationSink",
		"AdviseSink(IID_ITfThreadFocusSink", "AdviseSink(IID_ITfActiveLanguageProfileNotifySink",
		"AdviseSink(IID_ITfInputProcessorProfileActivationSink",
		"UnadviseSink(threadFocusCookie_)", "UnadviseSink(languageProfileCookie_)",
		"UnadviseSink(inputProcessorCookie_)",
		"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetThreadFocus()",
		"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKillThreadFocus()",
		"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated(",
		"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated(DWORD dwProfileType,",
	)
	// Advise/Unadvise 生命周期必须成对：Deactivate 与析构都调 unadviseThreadSinks。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		for _, sig := range []string{
			"HRESULT STDMETHODCALLTYPE ChaosetTIP::Deactivate()",
			"~ChaosetTIP()",
		} {
			if body, line, ok := cppFunctionBody(text, sig); ok {
				if !strings.Contains(stripCppComments(body), "unadviseThreadSinks()") {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 %s（约第 %d 行）未 Unadvise TSF sink（ITfSource cookie 必须成对摘除）",
						group, winShell, sig, line))
				}
			} else {
				*problems = append(*problems, fmt.Sprintf("%s：%s 找不到 %s 定义", group, winShell, sig))
			}
		}
		// OnActivated：Chaoset 激活 → 进入在用并按作用域应用模式；切走 → 立即
		// 收口（focused_/inputActive_/postActiveReport/retireUiCompletely）。
		if body, line, ok := cppFunctionBody(text, "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated("); !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 OnActivated 定义", group, winShell))
		} else {
			code := stripCppComments(body)
			for _, need := range []string{
				"CLSID_ChaosetTIP", "focused_ = true", "updateInputActive(true)",
				"applyModeForCurrentScope()", "switchToInactiveProfile()",
			} {
				if !strings.Contains(code, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 OnActivated（约第 %d 行）缺少 %q（输入法切换通知必须收口托盘/激活状态）",
						group, winShell, line, need))
				}
			}
		}
		// 焦点 sink 回调必须真的驱动激活状态迁移（只断言存在性不够：删掉
		// updateInputActive 调用后托盘/激活态就不再跟随线程焦点）。
		for _, cb := range []struct{ sig, need string }{
			{"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetThreadFocus()", "updateInputActive(true)"},
			{"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKillThreadFocus()", "updateInputActive(false)"},
		} {
			if body, line, ok := cppFunctionBody(text, cb.sig); !ok {
				*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 %s 定义", group, winShell, cb.sig))
			} else if !strings.Contains(stripCppComments(body), cb.need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 %s（约第 %d 行）缺少 %q（焦点 sink 必须驱动激活状态迁移）",
					group, winShell, cb.sig, line, cb.need))
			}
		}
		// Deactivate（2026-11-13 托盘常显收口）：宿主在「切换输入法」时也会调用
		// Deactivate——此时激活档案已换人、失活通知不会再发，必须按档案复核补
		// active 0；档案仍是本输入法（宿主关闭/TSF 卸载）则只退场不上报
		//（issue #3：关掉应用不代表切走输入法）。
		if body, line, ok := cppFunctionBody(text, "HRESULT STDMETHODCALLTYPE ChaosetTIP::Deactivate()"); !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 Deactivate 定义", group, winShell))
		} else {
			raw := stripCppComments(body)
			if !strings.Contains(noSpace(raw), "if(tm_!=nullptr&&!isActiveTip())") ||
				!strings.Contains(raw, "postActiveReport(false") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 Deactivate（约第 %d 行）缺少「tm_!=nullptr && !isActiveTip() → "+
						"postActiveReport(false…)」——切走型 Deactivate 不上报 active 0 会让托盘常显",
					group, winShell, line))
			}
			for _, need := range []string{"retireUiCompletely()", "inputActive_ = false"} {
				if !strings.Contains(raw, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 Deactivate（约第 %d 行）缺少 %q（停用必须彻底退场）",
						group, winShell, line, need))
				}
			}
		}
		// OnActivated(false) 是隐藏入口之一：必须收口到 switchToInactiveProfile
		//（统一上报 active 0 + 退场；不再用 wasActive 守卫——焦点丢失路径已不再
		// 产生 active 0，重复上报由 UI 宿主 300ms 防抖 + active 1 取消处理）。
		if body, line, ok := cppFunctionBody(text, "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated("); ok {
			code := stripCppComments(body)
			for _, need := range []string{
				"switchToInactiveProfile()",
			} {
				if !strings.Contains(code, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 OnActivated（约第 %d 行）缺少 %q（切走输入法必须上报 active 0 并退场）",
						group, winShell, line, need))
				}
			}
			if strings.Contains(code, "const bool wasActive = inputActive_") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 OnActivated（约第 %d 行）仍用 wasActive 守卫——失焦不再产生 active 0 后，切走必须无条件隐藏",
					group, winShell, line))
			}
		}
		// QueryInterface 必须真的暴露两个新 sink 接口（AdviseSink 的字面量会
		// 被其它文本满足，只有 body 级断言能抓住 QI 分支被删）。
		if body, line, ok := cppFunctionBody(text, "HRESULT STDMETHODCALLTYPE ChaosetTIP::QueryInterface(REFIID riid, void** ppv)"); !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 QueryInterface 定义", group, winShell))
		} else {
			code := stripCppComments(body)
			for _, need := range []string{"IID_ITfThreadFocusSink", "IID_ITfActiveLanguageProfileNotifySink",
				"IID_ITfInputProcessorProfileActivationSink"} {
				if !strings.Contains(code, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 QueryInterface（约第 %d 行）未暴露 %s（TSF AdviseSink 会 QI 该接口）",
						group, winShell, line, need))
				}
			}
		}
	}
	// 两档同步方向：System 从权威同步（不上报 mode）；Process 取进程级状态并
	// 上报 mode。防回抖记账（本地切换 500ms / 权威同步 300ms）必须存在。
	checkContains(fsys, problems, group, winShell,
		"void ChaosetTIP::applyModeForCurrentScope()",
		"lastAuthoritySyncTick_", "lastLocalToggleTick_",
		"void ChaosetTIP::onWorkerModeAuthority()")
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		text := string(data)
		if body, _, ok := cppFunctionBody(text, "void ChaosetTIP::onWorkerModeAuthority()"); ok {
			if !strings.Contains(stripCppComments(body), "lastLocalToggleTick_") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 onWorkerModeAuthority 未用本地切换防回抖窗（异步校准会把刚切的模式翻回去）",
					group, winShell))
			}
		}
		// 两档语义必须真的落在函数体里（防「只改枚举名/只改注释」）。
		if body, line, ok := cppFunctionBody(text, "void ChaosetTIP::applyModeForCurrentScope()"); !ok {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 缺少 applyModeForCurrentScope()（两档同步方向唯一出口）", group, winShell))
		} else {
			code := stripCppComments(body)
			for _, need := range []string{"syncEnglishFromAuthority", "processEnglish", "reportModeToUi("} {
				if !strings.Contains(code, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 applyModeForCurrentScope（约第 %d 行）缺少 %q（System 从权威同步 / Process 取进程级状态并上报）",
						group, winShell, line, need))
				}
			}
		}
		if body, line, ok := cppFunctionBody(text, "void ChaosetTIP::updateInputActive(bool fromFocusEvent)"); !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 updateInputActive()", group, winShell))
		} else {
			code := stripCppComments(body)
			for _, need := range []string{"IsThreadFocus", "applyModeForCurrentScope()", "postActiveReport(true, mode, true)"} {
				if !strings.Contains(code, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 updateInputActive（约第 %d 行）缺少 %q（TSF 焦点判定/按作用域重应用/激活上报）",
						group, winShell, line, need))
				}
			}
		}
	}
	// 托盘可见性由 TSF 信号事件驱动：命令带 pid 与当前模式；worker 不再用前台
	// 窗口 pid 门限（UWP/ApplicationFrameHost 宿主的前台窗口 pid != TIP 进程 pid）。
	checkContains(fsys, problems, group, winShell,
		"bool reportModeToUi(bool english, bool allowSpawn) {",
		`"active 1 %d %lu"`, `"active 0 %lu"`, `"mode %d %lu"`,
		"GetCurrentProcessId()")
	// 必须保留「激活迁移发一次 active 1」：不能因为去定时器而丢掉可见性上报。
	checkContains(fsys, problems, group, winShell, "postActiveReport(true, mode, true)")
	// 防回潮：禁止再引入激活档案轮询定时器 / 托盘心跳 prune / 前台 pid 门限。
	checkExcludes(fsys, problems, group, winShell,
		"workerWaitForegroundSelf", "GetNamedPipeClientProcessId",
		"kActiveWatchTimerId", "onActiveWatchTimer", "refreshActiveWatchTimer",
		"kUiPruneTimerId", "kUiActiveStaleMs", "g_uiActivePids")

	// 设置中心由 UI 宿主拉起（原生卡片式设置窗已删除）；「关于」直达关于页。
	checkContains(fsys, problems, group, winShell,
		"kUiOpenSettingsAboutMsg", `LaunchSettingsCenterAtPage(L"about")`)
}

// checkTrayLazyLifecycle 锁住 2026-11-06 用户要求：托盘中英图标不随开机显示，
// TIP 首次激活（切到输入法）时带 --mode 懒启动 UI 宿主，UI 宿主收到首条模式
// 上报后才第一次 Shell_NotifyIcon；安装器/便携包升级必须清掉旧版 ChaosetUi
// Run 项，且不得再写登录 Run 项。
func checkTrayLazyLifecycle(fsys fs.FS, problems *[]string) {
	const group = groupTrayLifecycle
	// 托盘可见性由 active 命令控制（2026-11-07）；启动/模式上报都不得无条件
	checkContains(fsys, problems, group, winShell,
		"ensureUiHostStarted(const wchar_t* args)",
		`ensureUiHostStarted(english ? L"--mode 1" : L"--mode 0")`,
		"--mode 1", "--mode 0", "visible_")
	// 安装器：ChaosetUi 只能出现在 DeleteRegValue（清旧 Run 项）行。
	if data, err := fs.ReadFile(fsys, winInstaller); err == nil {
		for i, line := range strings.Split(string(data), "\n") {
			if !strings.Contains(line, "ChaosetUi") {
				continue
			}
			if strings.Contains(line, "WriteRegStr") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s:%d 仍写入 ChaosetUi Run 项（UI 宿主不随登录启动）", group, winInstaller, i+1))
			} else if !strings.Contains(line, "DeleteRegValue") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s:%d 出现 ChaosetUi 但不是 DeleteRegValue 清理（升级必须清旧 Run 项）", group, winInstaller, i+1))
			}
		}
	}
	checkContains(fsys, problems, group, winInstaller, "DeleteRegValue", "ChaosetUi")
	// 便携包 install.bat 也必须幂等清理旧 Run 项。
	if data, err := fs.ReadFile(fsys, winInstallBat); err == nil {
		cleaned := false
		for _, line := range strings.Split(string(data), "\n") {
			if strings.Contains(line, "reg delete") && strings.Contains(line, "ChaosetUi") {
				cleaned = true
			}
		}
		if !cleaned {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 缺少 reg delete ... ChaosetUi（便携包升级清旧 Run 项）", group, winInstallBat))
		}
	}
	// 文档必须保留新的 UI 宿主生命周期描述（issue #3：可见性＝本输入法被系统
	// 选中，失焦/停用/owner 退出都不隐藏；只有切到其它输入法才隐藏）。
	checkContains(fsys, problems, group, uiParityDoc,
		"不写登录 Run 项", "TIP 首次激活带 --mode 懒启动",
		"active 1", "active 0",
		"只要系统当前选中的输入法是本输入法就显示", "切到其它输入法才隐藏")
}

// checkTsfZeroBlockContract 锁住 2026-11-06 用户要求（「输入法在任何情况下都
// 不应阻塞任何进程或 app」）+ AGENTS「零阻塞契约（Windows）」：
// TSF 把 TIP 加载进每个宿主进程，所有 TSF 回调都在宿主 UI 线程同步执行，
// 因此回调体内禁止任何跨进程等待/建进程/同步写盘——副作用统一交给每进程一个
// ShellWorker 后台线程（任务队列 + message-only 窗口回投结果）。
//
// 断言与 .workwork/impl/phase1-report.md §4 的 a–e 对应：
//
//	a) 18 个关键回调函数体不含阻塞/跨进程/同步写盘 API 与慢连接路径；
//	   tsf.log 只走 AsyncLog（diagPrintf → enqueueLogLine，不回退同步写）。
//	b) 零阻塞基础设施存在：ShellWorker/ShellTask/AsyncLog/message-only 窗口/
//	   overlapped 管道/熔断。
//	c) 慢连接 ensureDaemonConnected 只允许 worker；TSF 线程不直连引擎（异步引擎管线）。
//	d) 前台钩子回调只 PostMessage；TIP 线程处理前台变化时日志必须限流。
//	e) DllCanUnloadNow 计入 worker 线程与 message-only 窗口。
func checkTsfZeroBlockContract(fsys fs.FS, problems *[]string) {
	const group = groupTsfZeroBlock
	data, err := fs.ReadFile(fsys, winShell)
	if err != nil {
		*problems = append(*problems, fmt.Sprintf("%s：读取 %s 失败：%v", group, winShell, err))
		return
	}
	src := string(data)

	// a) 关键 TSF 回调函数体：禁止阻塞/跨进程/同步写盘 API 与慢连接路径。
	// wave2（TIP 类拆分）后这些方法定义在 tip_core/keys/composition/candidates.cpp，
	// 类内只剩声明；needle 必须是**类外定义**的完整签名（cppFunctionBody 遇到声明
	// 的 ';' 会跳过，再匹配不到就报「签名变了」，等于静默失去零阻塞守卫）。
	callbacks := []struct{ name, sig string }{
		{"Activate", "HRESULT STDMETHODCALLTYPE ChaosetTIP::Activate(ITfThreadMgr* ptim, TfClientId tid)"},
		{"ActivateEx", "HRESULT STDMETHODCALLTYPE ChaosetTIP::ActivateEx(ITfThreadMgr* ptim, TfClientId tid,"},
		{"OnSetFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground)"},
		// 2026-11-11 新增的 TSF 焦点/输入法切换 sink 回调同样在宿主 UI 线程
		// 同步执行：只允许内存操作 + 入队（零阻塞契约）。
		{"OnSetThreadFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetThreadFocus()"},
		{"OnKillThreadFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKillThreadFocus()"},
		{"OnActivated", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated(REFCLSID clsid,"},
		// ITfInputProcessorProfileActivationSink 回调同样在宿主 UI 线程同步执行
		//（2026-11-13 托盘常显收口）：只允许内存判断 + 入队（零阻塞契约）。
		{"OnActivated(activation sink)", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated(DWORD dwProfileType,"},
		{"OnTestKeyDown", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnKeyDown", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnTestKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"render", "void ChaosetTIP::render(ITfContext* pic)"},
		{"handleKey", "bool ChaosetTIP::handleKey(WPARAM vk, ITfContext* pic)"},
		// 异步引擎管线（issue #149）的结果应用同样在宿主 UI 线程执行：只允许内存
		// 操作与 TSF 编辑会话，绝不再发 IPC/等待。
		{"applyEngineResults", "void ChaosetTIP::applyEngineResults()"},
		{"applyEngineResult", "void ChaosetTIP::applyEngineResult(const EngineResult& r)"},
		{"showSettingsWindow", "void ChaosetTIP::showSettingsWindow()"},
		{"onForegroundChanged", "void ChaosetTIP::onForegroundChanged(HWND fg)"},
		{"selectCandidateByIndex", "void ChaosetTIP::selectCandidateByIndex(int index)"},
		{"deleteCandidateByIndex", "void ChaosetTIP::deleteCandidateByIndex(int index)"},
		{"flipPage", "void ChaosetTIP::flipPage(bool next)"},
		{"CandidateWindow::show",
			"void CandidateWindow::show(HINSTANCE hinst, POINT pt, int lineH, const chaoset::Comp& comp, CandidateWindowHost* host)"},
	}
	banned := []string{
		"Sleep(", "WaitNamedPipeW", "WaitForSingleObject", "CreateProcessW",
		"CreateFileW", "WriteFile(", "MessageBoxW", "GetOpenFileNameW",
		"RegSetValueExW", "ensureDaemonConnected(",
	}
	for _, cb := range callbacks {
		body, line, ok := cppFunctionBody(src, cb.sig)
		if !ok {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 找不到 %s 的函数体（签名变了？）", group, winShell, cb.name))
			continue
		}
		code := stripCppComments(body)
		for _, bad := range banned {
			if strings.Contains(code, bad) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 %s（约第 %d 行）函数体出现 %q——TSF 回调不得跨进程等待/"+
						"建进程/同步写盘（应入队 ShellWorker）", group, winShell, cb.name, line, bad))
			}
		}
	}

	// a2) tsf.log 必须异步：diagPrintf 对 tsf.log 只 enqueueLogLine；同步写盘只
	// 留给崩溃路径的 diagWrite（crash.log）。
	if body, line, ok := cppFunctionBody(src, "void diagPrintf(const wchar_t* name, const char* fmt, ...)"); ok {
		code := stripCppComments(body)
		for _, need := range []string{"enqueueLogLine(", `wcscmp(name, L"tsf.log")`} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 diagPrintf（约第 %d 行）缺少 %q——tsf.log 必须走 AsyncLog", group, winShell, line, need))
			}
		}
		if strings.Contains(code, "WriteFile(") || strings.Contains(code, "CreateFileW") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 diagPrintf（约第 %d 行）出现同步写盘——TSF 线程不得写盘（崩溃路径另有 diagWrite）",
				group, winShell, line))
		}
	} else {
		*problems = append(*problems, fmt.Sprintf("%s：%s 找不到 diagPrintf 定义", group, winShell))
	}

	// b) 零阻塞基础设施必须存在（worker 任务队列 / AsyncLog / message-only 窗口 /
	// overlapped 管道 + 截止时间 / 熔断）。
	checkContains(fsys, problems, group, winShell,
		"class ShellWorker", "ShellTask", "enqueueLogLine", "kTipForegroundMsg",
		"HWND_MESSAGE", "FILE_FLAG_OVERLAPPED", "circuitOpen", "setDeadlineMs",
	)

	// c) 慢连接 ensureDaemonConnected 只允许 worker；TSF 线程不直连引擎——按键只入队、
	// 由每 TIP 的 EnginePump 线程执行（issue #149）。直连/慢连接的拦截由上面的禁止
	// API 列表逐回调覆盖，这里锁住异步管线入口存在，防止按键路径整体回退到同步。
	checkContains(fsys, problems, group, winShell,
		"submitEngineOp(", "optimisticComp(", "class EnginePump", "kTipEngineResultMsg")

	// d) 前台钩子：系统级回调体内只 PostMessage（不 hide、不写盘、不等待）；
	// TIP 线程处理前台变化时日志必须限流（前台风暴不能每事件刷盘）。
	if body, line, ok := cppFunctionBody(src, "void CALLBACK ChaosetTIP::fgHookProc(HWINEVENTHOOK /*hook*/"); ok {
		code := stripCppComments(body)
		for _, need := range []string{"PostMessageW(", "kTipForegroundMsg"} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的前台钩子回调（约第 %d 行）缺少 %q——钩子回调只能 PostMessage",
					group, winShell, line, need))
			}
		}
		for _, bad := range banned {
			if strings.Contains(code, bad) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的前台钩子回调（约第 %d 行）出现 %q（回调体内只许 PostMessage）",
					group, winShell, line, bad))
			}
		}
		if strings.Contains(code, "diagPrintf") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的前台钩子回调（约第 %d 行）出现 diagPrintf（不得每事件写盘）",
				group, winShell, line))
		}
	} else {
		*problems = append(*problems, fmt.Sprintf("%s：%s 找不到 fgHookProc 定义", group, winShell))
	}
	if body, line, ok := cppFunctionBody(src, "void ChaosetTIP::onForegroundChanged(HWND fg)"); ok {
		code := stripCppComments(body)
		if strings.Contains(code, "diagPrintf") && !strings.Contains(code, "lastLog") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 onForegroundChanged（约第 %d 行）写诊断日志但没有限流（前台风暴会刷盘）",
				group, winShell, line))
		}
	}

	// e) DLL 卸载：worker 线程与 message-only 窗口活着时不得卸载 DLL。
	if body, line, ok := cppFunctionBody(src, "STDAPI DllCanUnloadNow()"); ok {
		code := stripCppComments(body)
		for _, need := range []string{"g_liveTipMsgWindows", "shellWorkerAlive()", "shellWorkerStop()"} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 DllCanUnloadNow（约第 %d 行）缺少 %q——worker/消息窗口活着时不得卸载",
					group, winShell, line, need))
			}
		}
	} else {
		*problems = append(*problems, fmt.Sprintf("%s：%s 找不到 DllCanUnloadNow", group, winShell))
	}

	// 文档必须记录契约（防止实现与 docs/ui-parity.md 脱节）。
	checkContains(fsys, problems, group, uiParityDoc,
		"## 零阻塞契约", "TSF 回调", "ShellWorker", "fail-open",
		"FILE_FLAG_OVERLAPPED", "DllCanUnloadNow", "checkuiparity")
}

// checkWindowsInstallSafety 固定安装器的两个用户可见契约（2026-11-03）：
//  1. 安装/升级不得强杀加载旧 DLL 的用户程序或系统输入宿主——用户未保存的
//     工作不能因为装输入法丢失；被占用文件由 InstallRobustFile/重启替换兜底。
//  2. daemon 不能由提升后的安装器以管理员身份启动（LOCALAPPDATA/管道 ACL
//     可能属于另一个账户，用户侧因此打不出拼音）；改为 Run 项（REG_EXPAND_SZ
//     + %LOCALAPPDATA%）与 TSF 首次输入懒启动（-pipe + -seeddict）。
func checkWindowsInstallSafety(fsys fs.FS, problems *[]string) {
	const group = groupWindowsInstall
	// 禁止任何按模块名批量杀进程或强停系统输入宿主的执行语句；注释里提到
	// 历史行为不算（只匹配实际执行片段）。
	for _, path := range []string{winInstaller, winInstallBat} {
		checkExcludes(fsys, problems, group, path,
			"Stop-Process -Id $_",
			"taskkill /F /IM ctfmon.exe",
			"taskkill /F /IM TextInputHost.exe",
			"taskkill /F /IM SearchHost.exe",
			"taskkill /F /IM StartMenuExperienceHost.exe",
			"taskkill /F /IM SearchApp.exe",
			"taskkill /F /IM SearchUI.exe",
		)
	}
	// Run 项必须按用户展开 LOCALAPPDATA，并交给 daemon 首次初始化种子词库。
	checkContains(fsys, problems, group, winInstaller,
		"WriteRegExpandStr", "%LOCALAPPDATA%\\Chaoset\\dict.tsv",
		"-pipe", "-seeddict")
	// TSF 壳必须在当前用户上下文懒启动（-seeddict 首次初始化用户词库）。
	checkContains(fsys, problems, group, winShell,
		"ensureDaemonStarted", "ensureDaemonConnected", "-seeddict")
	// 设置中心/daemon 重启由 Slint bridge 承担（壳内不再有设置窗进程逻辑）。
	// 词库刷新必须走 Rust chaosetctl 的 import 子命令（保留用户导入词 + 备份 +
	// 原子替换），不能用 CopyFiles 直接覆盖用户词库；Go chaoset-import.exe 已删除。
	checkContains(fsys, problems, group, winInstaller,
		"chaosetctl.exe", " import ", "-seed", "-backup")
	checkContains(fsys, problems, group, winInstallBat, "chaosetctl.exe", " import ")
	checkExcludes(fsys, problems, group, winInstaller,
		`CopyFiles /SILENT "$INSTDIR\dict.tsv"`)
	// 安装器不得自己启动 daemon（管理员上下文会写错用户数据/管道）。
	checkExcludes(fsys, problems, group, winInstaller,
		`Exec '"$INSTDIR\chaosetd.exe"`)
	// UI 宿主（托盘/设置窗）同样不能在提升后的安装器里启动：它必须是当前登录
	// 用户的普通完整性进程，否则托盘图标与设置窗落在错误的会话/权限上下文。
	checkExcludes(fsys, problems, group, winInstaller,
		`Exec '"$INSTDIR\chaoset-ui.exe"`)
	// 升级/卸载必须结束本输入法自己的旧 UI 宿主，否则单例互斥体与命令管道
	// 仍被旧进程占用，新版本托盘/设置窗行为不生效。
	checkContains(fsys, problems, group, winInstaller, "taskkill /IM chaoset-ui.exe")

	// 三端都必须有「发现 daemon 没起来就拉起它」的懒启动路径：自启动（Run 项 /
	// LaunchAgent）是常态，但被用户关掉、被安全软件拦截、安装后未重新登录等
	// 情况都要能自愈。Windows/Linux 早就有了，macOS 曾缺失（只依赖
	// LaunchAgent），这里固定三端都存在。
	checkContains(fsys, problems, group, winShell,
		"ensureDaemonStarted", "CreateProcessW")
	checkContains(fsys, problems, group, linuxEngineMain, "spawnDaemon")
	checkContains(fsys, problems, group, macEngineClient, "Process()", "chaosetd")
}

// checkInactiveZeroSideEffects 锁住 2026-11-07 用户要求「输入法没激活时不做任何
// 操作、不拦截按键、不获取鼠标事件」：
//  1. bailOutIfInactive 是唯一闸门且体内零副作用（不清理/不查询/不写盘/不动钩子）；
//  2. 四个按键入口在闸门后立即 return，修饰键永不消费（KeyUp 恒 FALSE）；
//  3. 整个 Windows 壳不得安装键盘/鼠标钩子或注入输入；TSF 回调里不得读鼠标；
//  4. active 上报与 worker 前台校验必须存在；daemon/UI 副作用只在 worker +
//     非 AppContainer 时发生。
func checkInactiveZeroSideEffects(fsys fs.FS, problems *[]string) {
	const group = groupInactiveZeroSide
	data, err := fs.ReadFile(fsys, winShell)
	if err != nil {
		*problems = append(*problems, fmt.Sprintf("%s：读取 %s 失败：%v", group, winShell, err))
		return
	}
	src := string(data)
	if body, line, ok := cppFunctionBody(src, "bool ChaosetTIP::bailOutIfInactive()"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 bailOutIfInactive()", group, winShell))
	} else {
		code := stripCppComments(body)
		if !strings.Contains(code, "inputActive_") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 bailOutIfInactive（约第 %d 行）未判 inputActive_（激活闸门失效）",
				group, winShell, line))
		}
		// 激活状态迁移只由 TSF 档案信号驱动（2026-11-13 用户决策：用对的通知）：
		// 按键热路径只读本地 inputActive_，不得每键查询激活档案（GetActiveProfile）。
		if strings.Contains(code, "isActiveTip()") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 bailOutIfInactive（约第 %d 行）出现 isActiveTip()——按键热路径不得查询激活档案（状态迁移只由 TSF 档案信号驱动）",
				group, winShell, line))
		}
		// 托盘显示上报只放在 Activate/OnActivated/OnSetFocus 等事件入口，绝不放进
		// 非激活按键闸门（Issue #3 后 inputActive_ 仍只管按键/候选窗，不管托盘）。
		for _, bad := range []string{
			"retireUiCompletely", "candidateWnd_.hide", "toast_.hide",
			"resetShiftTracking", "GetForegroundWindow",
			"GetAsyncKeyState", "GetCursorPos", "PostMessageW", "postActiveReport",
			"switchToInactiveProfile",
		} {
			if strings.Contains(code, bad) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 bailOutIfInactive（约第 %d 行）出现 %q——非激活必须零动作（清理只在 active→inactive 迁移时做）",
					group, winShell, line, bad))
			}
		}
	}
	// 修饰键的抬起永不消费（否则 OS/宿主会认为修饰键仍按着）。
	callbacks := []struct{ name, sig string }{
		{"OnTestKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
	}
	for _, cb := range callbacks {
		body, line, ok := cppFunctionBody(src, cb.sig)
		if !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 %s", group, winShell, cb.name))
			continue
		}
		code := stripCppComments(body)
		if !strings.Contains(code, "*pfEaten = FALSE;") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 %s（约第 %d 行）未显式放行（修饰键 KeyUp 必须恒 FALSE）", group, winShell, cb.name, line))
		}
		if strings.Contains(code, "*pfEaten = TRUE;") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 %s（约第 %d 行）出现 *pfEaten = TRUE——KeyUp 绝不许消费（会造成 OS 修饰键卡住）",
				group, winShell, cb.name, line))
		}
	}
	// 全壳：禁止安装键盘/鼠标钩子、禁止注入输入（用户 2026-11-07 明确要求）。
	full := stripCppComments(src)
	for _, bad := range []string{
		"SetWindowsHookEx(", "SetWindowsHookExW(", "WH_MOUSE", "WH_KEYBOARD",
		"SendInput(", "keybd_event(", "SetKeyboardState(", "BlockInput(",
		"SetCapture(", "AttachThreadInput(",
	} {
		if strings.Contains(full, bad) {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 出现 %q——输入法不得安装键鼠钩子或注入输入（只用 TSF 回调）",
				group, winShell, bad))
		}
	}
	// TSF 回调体内不得读鼠标 / 全局键盘状态（GetKeyState 只在 handleKey 等激活路径用）。
	for _, cb := range []struct{ name, sig string }{
		{"Activate", "HRESULT STDMETHODCALLTYPE ChaosetTIP::Activate(ITfThreadMgr* ptim, TfClientId tid)"},
		{"OnSetFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground)"},
		{"OnTestKeyDown", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnKeyDown", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnTestKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
		{"OnKeyUp", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM"},
	} {
		body, line, ok := cppFunctionBody(src, cb.sig)
		if !ok {
			continue
		}
		code := stripCppComments(body)
		for _, bad := range []string{"GetCursorPos(", "GetAsyncKeyState(", "GetKeyState("} {
			if strings.Contains(code, bad) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 %s（约第 %d 行）出现 %q——TSF 回调不得读鼠标/全局键态",
					group, winShell, cb.name, line, bad))
			}
		}
	}
	// active 生命周期（issue #3：显示＝本输入法被系统选中，隐藏＝切到其它输入法）：
	// 命令带 pid + 当前模式，且不带旧的前台窗口 pid 门限（UWP/ApplicationFrameHost
	// 宿主会误判）。纯 TSF 信号事件驱动：不允许回退到轮询定时器/心跳。
	checkContains(fsys, problems, group, winShell,
		"case ShellTask::Kind::kReportActive:",
		`"active 1 %d %lu"`, `"active 0 %lu"`, "postActiveReport(",
		"updateInputActive(", "inputActive_", "GetCurrentProcessId()",
		// 输入法之间切换：宿主常不调 Deactivate，靠 TSF 通知立即收口。
		"ITfActiveLanguageProfileNotifySink", "OnActivated")
	checkExcludes(fsys, problems, group, winShell,
		"workerWaitForegroundSelf", "kActiveWatchTimerId", "onActiveWatchTimer",
		"refreshActiveWatchTimer", "kUiPruneTimerId")
	// daemon spawn 只在 worker 且非 AppContainer（修 2026-11-07 重复 spawn）。
	checkContains(fsys, problems, group, winShell,
		"const bool canSpawn = !isAppContainer() && !daemonMutexPresent();",
		"if (!isAppContainer() && !daemonMutexPresent()) ensureDaemonStarted();")
}

// checkTrayActiveLifecycle 锁住 issue #3 的托盘可见性契约（2026-11-12 修订）：
//  1. 可见性语义＝「系统当前选中的输入法是不是本输入法」，与输入焦点解耦：
//     active 1 <0|1> <pid> 设 owner 并显示；active 0 <pid> 是**唯一隐藏入口**
//     （用户切到其它输入法），300ms 防抖、active 1 取消；mode 命令只更新 owner
//     的图标、绝不显示；
//  2. 失焦/停用/前台离开**不得上报 active 0**（updateInputActive 失活分支 /
//     OnSetFocus(FALSE) / OnKillThreadFocus / onForegroundChanged / Deactivate
//     只退场）；OnActivated(CLSID_ChaosetTIP, FALSE) 与 switchToInactiveProfile
//     必须上报 active 0；显示上报点（Activate/OnActivated(TRUE)/OnSetFocus(TRUE)/
//     OnSetThreadFocus/前台回到本进程）必须带「激活档案是本输入法 + 本进程在前台」
//     判据，防 TSF 后台预激活实例误点亮托盘；
//  3. 启动参数 --mode 不得点亮托盘（开机不显示）；
//  4. Process 档托盘跟随当前进程（mode 命令不写 HKCU），System 档托盘是权威
//     （写 HKCU）；Process 档托盘左键不反向改进程状态；
//  5. owner 进程崩溃用 OpenProcess+RegisterWaitForSingleObject 事件清理
//     （不是定时器 prune），且**只清 owner、不隐藏托盘**；
//  6. 没有任何轮询定时器/心跳——切走信号只来自 TSF 档案信号（激活/失活 sink 与 Deactivate 生命周期）；
//  7. 文档必须记录新语义与边界（逐应用输入法/无 TSF 切走事件不轮询）。
func checkTrayActiveLifecycle(fsys fs.FS, problems *[]string) {
	const group = groupTrayActive
	data, err := fs.ReadFile(fsys, winShell)
	if err != nil {
		*problems = append(*problems, fmt.Sprintf("%s：读取 %s 失败：%v", group, winShell, err))
		return
	}
	src := string(data)
	checkContains(fsys, problems, group, winShell,
		"kUiActiveMsg", "kUiHideTimerId", "void setMode(bool english)", "NIM_DELETE",
		"switchToInactiveProfile", "postActiveReport", "updateInputActive(",
		// 单活跃 owner（无心跳/轮询）+ owner 进程退出事件清理。
		"g_uiOwnerPid", "g_uiOwnerEnglish", "uiCommandPid(", "uiDisplayEnglish()",
		"kUiOwnerExitedMsg", "uiOwnerExitedCallback",
		"OpenProcess(SYNCHRONIZE", "RegisterWaitForSingleObject",
		"UnregisterWaitEx", "uiSetOwnerProcess(", "uiClearOwner()")
	// 两档枚举必须精确（防止加回第三档）；300ms 防抖数值与 owner 退出清理必须
	// 是真实代码（纯 checkContains 可被注释满足，下面补 body 级断言）。
	checkContains(fsys, problems, group, winShell,
		"enum class ModeScope { System, Process };",
		"static constexpr UINT kUiHideDelayMs = 300;")
	if body, line, ok := cppFunctionBody(src, "static void uiSetOwnerProcess(DWORD pid, HWND wnd)"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 uiSetOwnerProcess 定义", group, winShell))
	} else {
		code := stripCppComments(body)
		for _, need := range []string{"OpenProcess(SYNCHRONIZE", "RegisterWaitForSingleObject", "uiOwnerExitedCallback"} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 uiSetOwnerProcess（约第 %d 行）缺少 %q（owner 崩溃清理必须事件驱动）",
					group, winShell, line, need))
			}
		}
	}
	if body, line, ok := cppFunctionBody(src, "static void uiClearOwner()"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 uiClearOwner 定义", group, winShell))
	} else {
		code := stripCppComments(body)
		for _, need := range []string{"UnregisterWaitEx", "CloseHandle"} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 uiClearOwner（约第 %d 行）缺少 %q（wait/进程句柄必须成对释放）",
					group, winShell, line, need))
			}
		}
	}
	// 事件驱动的 active 命令必须带 pid 与当前模式。
	checkContains(fsys, problems, group, winShell,
		`"active 1 %d %lu"`, `"active 0 %lu"`,
		"postActiveReport(true, mode, true)")
	// 上报入口必须按需启动 worker：显示可能来自「切回本输入法但窗口没有 TSF 文本
	// 焦点」（inputActive_ 仍 false），隐藏可能落在「从未输入过的预激活实例」——
	// 只入队不启动就永远发不出去（托盘不出现 / 切走后不隐藏）。
	if body, line, ok := cppFunctionBody(src, "void postActiveReport(bool active, bool english, bool allowSpawn)"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 postActiveReport 定义", group, winShell))
	} else if !strings.Contains(stripCppComments(body), "if (!shellWorkerAlive()) shellWorkerStart();") {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 的 postActiveReport（约第 %d 行）未按需启动 worker（未激活迁移过的实例上报会被静默丢弃）",
			group, winShell, line))
	}
	// 线程池 wait 回调只能 PostMessage（UI 状态/托盘只能由主线程修改）。
	if body, line, ok := cppFunctionBody(src, "static VOID CALLBACK uiOwnerExitedCallback("); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 owner 进程退出回调", group, winShell))
	} else {
		code := stripCppComments(body)
		if !strings.Contains(code, "PostMessageW(") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 owner 进程退出回调（约第 %d 行）未 PostMessage（跨线程不得碰 UI 状态）",
				group, winShell, line))
		}
		for _, bad := range []string{"g_uiTray", "->hide(", "->show(", "Shell_NotifyIcon"} {
			if strings.Contains(code, bad) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 owner 进程退出回调（约第 %d 行）出现 %q——线程池回调只能 PostMessage",
					group, winShell, line, bad))
			}
		}
	}
	// 托盘可见性只能由 active 分支 show：mode/启动路径必须只调 setMode。
	if body, line, ok := cppFunctionBody(src, "static void uiApplyEnglish(bool english)"); ok {
		code := stripCppComments(body)
		if strings.Contains(code, "->show(") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 uiApplyEnglish（约第 %d 行）仍调用 ->show(（mode 命令不得显示托盘）",
				group, winShell, line))
		}
		if !strings.Contains(code, "setMode(") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 uiApplyEnglish（约第 %d 行）未调 setMode（只更新图标）", group, winShell, line))
		}
	}
	// active 1 必须设 owner 并 show（取消隐藏定时器）；active 0 防抖 hide；
	// owner 退出只清 owner/句柄、不隐藏托盘（issue #3）。
	if body, line, ok := cppFunctionBody(src, "static LRESULT CALLBACK uiHostWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)"); ok {
		code := stripCppComments(body)
		for _, need := range []string{
			"kUiActiveMsg", "SetTimer(hwnd, kUiHideTimerId", "->show(", "->hide()",
			"g_uiOwnerPid", "uiSetOwnerProcess(pid, hwnd)",
			"uiClearOwner()", "kUiOwnerExitedMsg",
		} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 uiHostWndProc（约第 %d 行）缺少 %q（active 事件显示/隐藏/单 owner 契约）",
					group, winShell, line, need))
			}
		}
	}
	// ---- issue #3：托盘可见性＝本输入法被系统选中，与输入焦点解耦 ----
	// 失焦/停用/前台离开只退场，**不得上报 active 0**（否则又回到「切到没有输入
	// 焦点的进程托盘消失」的原 bug）。
	// （Deactivate 不在此列：2026-11-13 起它按激活档案复核，切走型 Deactivate
	// 必须上报 active 0，见下方专项断言。）
	for _, cb := range []struct{ name, sig string }{
		{"updateInputActive", "void ChaosetTIP::updateInputActive(bool fromFocusEvent)"},
		{"OnSetFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground)"},
		{"OnKillThreadFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnKillThreadFocus()"},
		{"onForegroundChanged", "void ChaosetTIP::onForegroundChanged(HWND fg)"},
	} {
		body, line, ok := cppFunctionBody(src, cb.sig)
		if !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 %s 定义", group, winShell, cb.name))
			continue
		}
		if strings.Contains(stripCppComments(body), "postActiveReport(false") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 %s（约第 %d 行）上报了 active 0——失焦/停用/前台离开只退场，托盘可见性与输入焦点解耦（issue #3）",
				group, winShell, cb.name, line))
		}
	}
	// 失焦路径必须仍然彻底退场（候选窗/钩子/闸门收口），不能只隐藏。
	for _, cb := range []struct{ name, sig, need string }{
		{"updateInputActive", "void ChaosetTIP::updateInputActive(bool fromFocusEvent)", "retireUiCompletely()"},
		{"OnSetFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground)", "updateInputActive(false)"},
		{"onForegroundChanged", "void ChaosetTIP::onForegroundChanged(HWND fg)", "retireUiCompletely()"},
		{"Deactivate", "HRESULT STDMETHODCALLTYPE ChaosetTIP::Deactivate()", "retireUiCompletely()"},
	} {
		body, line, ok := cppFunctionBody(src, cb.sig)
		if !ok {
			continue
		}
		if !strings.Contains(stripCppComments(body), cb.need) {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 %s（约第 %d 行）缺少 %q（失焦/停用只隐藏不清理会残留浮窗/钩子）",
				group, winShell, cb.name, line, cb.need))
		}
	}
	// 隐藏入口（2026-11-13 托盘常显收口后共三条，最终都必须上报 active 0）：
	//   OnActivated(CLSID_ChaosetTIP, FALSE)（TSF 输入法失活通知，权威事件）
	//   OnActivated(DWORD…)（ITfInputProcessorProfileActivationSink：键盘布局切换
	//     只有它通知——ITfActiveLanguageProfileNotifySink 不覆盖布局，是托盘常显根因）
	//   switchToInactiveProfile（档案 sink 确认切走的统一收口，前两条与
	//     Deactivate 的档案复核都汇到这里）
	if body, line, ok := cppFunctionBody(src, "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated("); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 OnActivated 定义", group, winShell))
	} else if !strings.Contains(stripCppComments(body), "switchToInactiveProfile()") {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 的 OnActivated（约第 %d 行）未收口到 switchToInactiveProfile（切到其它输入法必须隐藏托盘）",
			group, winShell, line))
	}
	if body, line, ok := cppFunctionBody(src, "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated(DWORD dwProfileType,"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少激活档案 sink 的 OnActivated 定义", group, winShell))
	} else if !strings.Contains(stripCppComments(body), "switchToInactiveProfile()") {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 的激活档案 sink OnActivated（约第 %d 行）未收口到 switchToInactiveProfile"+
				"（键盘布局切换是托盘常显根因，2026-11-13）",
			group, winShell, line))
	}
	if body, line, ok := cppFunctionBody(src, "void ChaosetTIP::switchToInactiveProfile()"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 switchToInactiveProfile 定义", group, winShell))
	} else if !strings.Contains(stripCppComments(body), "postActiveReport(false") {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 的 switchToInactiveProfile（约第 %d 行）未上报 active 0（宿主不投递失活通知时的兜底隐藏）",
			group, winShell, line))
	}
	// 显示上报点：五个 TSF 事件入口都必须带「激活档案是本输入法 + 本进程在前台」
	// 判据（TSF 会把 TIP 预激活进后台宿主，后台实例不得点亮托盘）。
	for _, cb := range []struct{ name, sig string }{
		{"Activate", "HRESULT STDMETHODCALLTYPE ChaosetTIP::Activate(ITfThreadMgr* ptim, TfClientId tid)"},
		{"OnActivated", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnActivated(REFCLSID clsid,"},
		{"OnSetFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground)"},
		{"OnSetThreadFocus", "HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetThreadFocus()"},
		{"onForegroundChanged", "void ChaosetTIP::onForegroundChanged(HWND fg)"},
	} {
		body, line, ok := cppFunctionBody(src, cb.sig)
		if !ok {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 %s 定义", group, winShell, cb.name))
			continue
		}
		code := stripCppComments(body)
		for _, need := range []string{"postActiveReport(true", "isActiveTip()", "foregroundIsSelf()"} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 %s（约第 %d 行）缺少 %q（显示上报必须带「本输入法被选中 + 本进程在前台」判据）",
					group, winShell, cb.name, line, need))
			}
		}
	}
	// 按「分支到下一个 return 0;」截取 switch 分支，避免把相邻分支的代码算进来。
	branchUntilReturn := func(needle string) (string, bool) {
		i := strings.Index(src, needle)
		if i < 0 {
			return "", false
		}
		rest := src[i:]
		j := strings.Index(rest, "return 0;")
		if j < 0 {
			return "", false
		}
		return stripCppComments(rest[:j+len("return 0;")]), true
	}
	// UI 宿主：owner 进程退出只清 owner/句柄，绝不隐藏托盘（issue #3：关掉应用
	// 不等于用户切走输入法）。
	if branch, ok := branchUntilReturn("case kUiOwnerExitedMsg:"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 kUiOwnerExitedMsg 分支", group, winShell))
	} else {
		if !strings.Contains(branch, "uiClearOwner()") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 kUiOwnerExitedMsg 分支未清 owner/句柄（uiClearOwner）", group, winShell))
		}
		for _, bad := range []string{"->hide()", "kUiHideTimerId"} {
			if strings.Contains(branch, bad) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 kUiOwnerExitedMsg 分支出现 %q——owner 进程退出不得隐藏托盘（只清 owner）",
					group, winShell, bad))
			}
		}
	}
	// UI 宿主：active 0 是唯一隐藏入口，且不再按 owner 门限过滤（owner 刚退出/
	// 不是当前前台进程时，切走的 active 0 也必须能隐藏托盘）。
	if branch, ok := branchUntilReturn("} else if (pid != 0"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 的 kUiActiveMsg 缺少 active 0 分支", group, winShell))
	} else {
		for _, need := range []string{"SetTimer(hwnd, kUiHideTimerId", "g_uiTray->hide()"} {
			if !strings.Contains(branch, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 active 0 分支缺少 %q（切走输入法必须在防抖后隐藏托盘）", group, winShell, need))
			}
		}
		if strings.Contains(branch, "== g_uiOwnerPid") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 active 0 分支仍按 owner 门限过滤——owner 刚退出/不是前台进程时切走无法隐藏（issue #3）",
				group, winShell))
		}
	}
	// mode 命令分支只走 setMode（不显示）。
	if body, line, ok := cppFunctionBody(src, "static LRESULT CALLBACK uiHostWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)"); ok {
		code := stripCppComments(body)
		if !strings.Contains(code, "kUiSetModeMsg") || !strings.Contains(code, "setMode(") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 uiHostWndProc（约第 %d 行）mode 分支未走 setMode（不得显示托盘）",
				group, winShell, line))
		}
	}
	// 托盘图标取值：System 档用权威 g_uiEnglish，Process 档用当前 pid 条目。
	if body, line, ok := cppFunctionBody(src, "static bool uiDisplayEnglish()"); !ok {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 uiDisplayEnglish()（两档显示取值）", group, winShell))
	} else {
		code := stripCppComments(body)
		for _, need := range []string{"ModeScope::System", "g_uiEnglish", "g_uiOwnerEnglish"} {
			if !strings.Contains(code, need) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 uiDisplayEnglish（约第 %d 行）缺少 %q（System 权威 / Process 取 owner 上报值）",
					group, winShell, line, need))
			}
		}
	}
	// Process 档托盘左键不得反向改进程状态：toggle 分支必须只在 System 档生效。
	if i := strings.Index(src, "case kUiToggleModeMsg:"); i < 0 {
		*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 kUiToggleModeMsg 分支", group, winShell))
	} else {
		end := i + 600
		if end > len(src) {
			end = len(src)
		}
		branch := stripCppComments(src[i:end])
		if !strings.Contains(branch, "ModeScope::System") || !strings.Contains(branch, "uiApplyEnglish(!g_uiEnglish)") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的托盘左键 toggle 分支未限定 System 档（Process 档只显示、不切换）", group, winShell))
		}
	}
	// 防回潮：用户明确要求「有 TSF 信号就不要定时器轮询」——禁止再引入激活
	// 档案轮询定时器 / 托盘心跳 prune 定时器。
	checkExcludes(fsys, problems, group, winShell,
		"kActiveWatchTimerId", "onActiveWatchTimer", "refreshActiveWatchTimer",
		"kUiPruneTimerId", "kUiActiveStaleMs", "g_uiActivePids", "g_uiLastActivePid")
	// 文档必须记录新可见性语义（issue #3：失焦不隐藏、只有切走才隐藏）与边界。
	checkContains(fsys, problems, group, uiParityDoc,
		"active 1", "active 0",
		"只要系统当前选中的输入法是本输入法就显示", "切到其它输入法才隐藏")
}

// checkDaemonSpawnGuard 锁住 2026-11-07 审计确认的「重复 spawn chaosetd」根因修复：
//  1. 管道探测三态：ERROR_PIPE_BUSY/ERROR_ACCESS_DENIED 说明 daemon 在，只有
//     真正没有管道才算不存在（go-winio 同一时刻只有一个监听实例，实测 80% busy）；
//  2. spawn 前先查 Local\\ChaosetDaemon 互斥体；
//  3. chaosed 先把单实例锁放在词库加载之前（重复实例不再白载 65k 词典）；
//  4. 后台预激活实例不创建 worker/消息窗口（延迟到真正激活）。
func checkDaemonSpawnGuard(fsys fs.FS, problems *[]string) {
	const group = groupDaemonSpawnGuard
	data, err := fs.ReadFile(fsys, winShell)
	if err != nil {
		*problems = append(*problems, fmt.Sprintf("%s：读取 %s 失败：%v", group, winShell, err))
		return
	}
	src := string(data)
	checkContains(fsys, problems, group, "shims/windows/src/transport.cpp",
		"ERROR_PIPE_BUSY", "ERROR_ACCESS_DENIED",
		"只有「根本没有这个管道」才算不存在")
	checkContains(fsys, problems, group, winShell,
		"daemonMutexPresent()", "OpenMutexW(SYNCHRONIZE, FALSE, L\"Local\\\\ChaosetDaemon\")",
		"const bool canSpawn = !isAppContainer() && !daemonMutexPresent();")
	// daemon 已由 Rust 实现：单实例锁（Windows 互斥体）必须先于词库加载，
	// 重复实例不再白载 20 万词条。
	if data, err := fs.ReadFile(fsys, "crates/chaosetd/src/main.rs"); err == nil {
		text := string(data)
		early := strings.Index(text, "LockHandle::acquire")
		load := strings.Index(text, "let (dict, line_count) = load_dict_lenient")
		if early < 0 || load < 0 || early > load {
			*problems = append(*problems, fmt.Sprintf(
				"%s：crates/chaosetd/src/main.rs 的 Windows 单实例锁必须先于词库加载（early=%d load=%d）",
				group, early, load))
		}
	} else {
		*problems = append(*problems, fmt.Sprintf("%s：读取 crates/chaosetd/src/main.rs 失败：%v", group, err))
	}
	// 后台预激活实例不建 worker/窗口：Activate 体里不得直接 shellWorkerStart。
	if body, line, ok := cppFunctionBody(src, "HRESULT STDMETHODCALLTYPE ChaosetTIP::Activate(ITfThreadMgr* ptim, TfClientId tid)"); ok {
		code := stripCppComments(body)
		if strings.Contains(code, "shellWorkerStart()") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 Activate（约第 %d 行）仍无条件创建 worker 线程（延迟到 updateInputActive 激活时）",
				group, winShell, line))
		}
	}
}

// checkDllUnloadSafety 锁住 2026-11-07 排查到的宿主进程崩溃根因：
// 本 DLL 在宿主进程里注册了 VEH（崩溃取证）与若干窗口类；TSF 动态卸载 DLL 时
// 若不清掉 VEH，宿主下一次任意异常会跳进已卸载内存（WER: ChaosetIME.dll_unloaded）。
// 因此 DllMain(DLL_PROCESS_DETACH) 必须先 removeCrashHandler() 再卸载。
func checkDllUnloadSafety(fsys fs.FS, problems *[]string) {
	const group = groupDllUnload
	checkContains(fsys, problems, group, "shims/windows/src/diagnostics.cpp",
		"RemoveVectoredExceptionHandler", "void removeCrashHandler()", "g_vehHandle")
	// VEH 只允许在 UI 宿主进程安装（我们拥有其生命周期，不会 FreeLibrary）。
	if data, err := fs.ReadFile(fsys, "shims/windows/src/ui_host.cpp"); err == nil {
		if !strings.Contains(string(data), "ensureCrashHandler()") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：UI 宿主未安装 VEH（crash.log 诊断会丢失；TSF 宿主禁止安装）", group))
		}
	} else {
		*problems = append(*problems, fmt.Sprintf("%s：读取 ui_host.cpp 失败：%v", group, err))
	}
	checkContains(fsys, problems, group, "shims/windows/src/diagnostics.hpp",
		"void removeCrashHandler();")
	// TSF 宿主进程不得安装 VEH（只有 UI 宿主可以）：宿主里注册的 VEH 在 DLL
	// 卸载后会悬空，也会给宿主每个 first-chance 异常增加回调开销。
	if data, err := fs.ReadFile(fsys, winShell); err == nil {
		src := string(data)
		if body, line, ok := cppFunctionBody(src, "HRESULT STDMETHODCALLTYPE ChaosetTIP::Activate(ITfThreadMgr* ptim, TfClientId tid)"); ok {
			if strings.Contains(stripCppComments(body), "ensureCrashHandler()") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 Activate（约第 %d 行）仍安装 VEH——TSF 宿主进程不得注册全局异常回调（会悬空/增负担）",
					group, winShell, line))
			}
		}
		if body, line, ok := cppFunctionBody(src, "void runUiHost(LPWSTR cmdLine)"); ok {
			_ = body
			_ = line
		}
		// 析构必须幂等摘除线程注册表：宿主不调 Deactivate 直接 Release 时，
		// g_tlFgTips 会留下悬垂指针（500ms 定时器/前台消息解引用 → 宿主崩溃），
		// message-only 窗口也会因计数不归零让 DllCanUnloadNow 恒 S_FALSE。
		// 该断言锁住 2026-11-08 生命周期修复，禁止回退。
		if body, line, ok := cppFunctionBody(src, "~ChaosetTIP()"); ok {
			if !strings.Contains(stripCppComments(body), "unregisterTipFromThread(this)") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 ~ChaosetTIP（约第 %d 行）未调用 unregisterTipFromThread（宿主未调 Deactivate 直接 Release 会留悬垂指针/窗口不注销）",
					group, winShell, line))
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 ~ChaosetTIP 析构定义", group, winShell))
		}
		if body, line, ok := cppFunctionBody(src, "BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID reserved)"); ok {
			code := stripCppComments(body)
			if !strings.Contains(code, "removeCrashHandler()") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 DllMain（约第 %d 行）动态卸载分支未撤 VEH（removeCrashHandler）",
					group, winShell, line))
			}
			if !strings.Contains(code, "UnregisterClassW(") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 DllMain（约第 %d 行）未注销窗口类（回调会指向已卸载内存）",
					group, winShell, line))
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 DllMain", group, winShell))
		}

		// worker 线程的卸载判定以线程句柄为准：loop() 末尾先清 alive_ 再返回，线程
		// 在 DLL 代码内仍存活一小段时间；只读 alive_ 会让 DllCanUnloadNow 过早 S_OK，
		// FreeLibrary 后线程返回地址落在已卸载内存（宿主崩溃）。因此线程句柄保留为
		// 成员、start() 在旧线程退出期内有界等待（绝不在 UI 线程长等）再建新线程、
		// 不与退出中的线程并存；flushLogs 丢弃非日志任务时记一次日志（否则托盘/
		// 设置窗「没反应」在 tsf.log 里毫无痕迹）。
		code := stripCppComments(src)
		if body, line, ok := cppFunctionBody(code, "STDAPI DllCanUnloadNow()"); ok {
			if !strings.Contains(body, "shellWorkerThreadExited()") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 DllCanUnloadNow（约第 %d 行）没有按线程句柄 signaled 判定（shellWorkerThreadExited）——alive_ 清零后线程仍在 DLL 代码内返回，只读 shellWorkerAlive 会过早 S_OK",
					group, winShell, line))
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 DllCanUnloadNow", group, winShell))
		}
		if !strings.Contains(code, "bool shellWorkerThreadExited();") {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 shellWorkerThreadExited 声明", group, winShell))
		}
		if body, line, ok := cppFunctionBody(code, "bool threadExited()"); ok {
			for _, need := range []string{
				"std::lock_guard<std::mutex> lk(lifecycleMu_);",
				"thread_ == nullptr ||",
				"WaitForSingleObject(thread_, 0) == WAIT_OBJECT_0",
			} {
				if !strings.Contains(body, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 ShellWorker::threadExited（约第 %d 行）缺少 %q——必须以线程句柄是否 signaled 为准",
						group, winShell, line, need))
				}
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 ShellWorker::threadExited 定义", group, winShell))
		}
		if body, line, ok := cppFunctionBody(code, "void start()"); ok {
			for _, need := range []string{
				"thread_ = CreateThread(nullptr, 0, &ShellWorker::threadProc, this, 0, nullptr);",
				"WaitForSingleObject(thread_, kWorkerExitWaitMs)",
				"CloseHandle(thread_);",
			} {
				if !strings.Contains(body, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 ShellWorker::start（约第 %d 行）缺少 %q——线程句柄必须保留为成员并在旧线程退出期内有界等待后再建新线程",
						group, winShell, line, need))
				}
			}
			if strings.Contains(body, "CloseHandle(th);") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 ShellWorker::start（约第 %d 行）创建线程后立即关闭句柄——DllCanUnloadNow 将无法确认线程真正退出",
					group, winShell, line))
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 ShellWorker::start 定义", group, winShell))
		}
		if n, ok := firstInt(code, "kWorkerExitWaitMs = (\\d+)"); !ok || n > 50 {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 kWorkerExitWaitMs 必须存在且 ≤ 50ms（start() 跑在宿主 UI 线程，绝不能长等），实测 %d",
				group, winShell, n))
		}
		if body, line, ok := cppFunctionBody(code, "void loop()"); ok {
			// alive_ 清零必须是 loop() 的最后一条语句：之后线程只剩返回，start()
			// 的有界等待才会成功；若在其后还有慢工作，start() 会在 50ms 内等不到
			// 退出而静默放弃启动。
			if !strings.HasSuffix(strings.TrimSpace(body), "alive_.store(false);") {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 ShellWorker::loop（约第 %d 行）清 alive_ 之后不得再有工作——它必须是最后一条语句",
					group, winShell, line))
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 ShellWorker::loop 定义", group, winShell))
		}
		if body, line, ok := cppFunctionBody(code, "void flushLogs()"); ok {
			for _, need := range []string{"diagBudget()", "diagPrintf("} {
				if !strings.Contains(body, need) {
					*problems = append(*problems, fmt.Sprintf(
						"%s：%s 的 ShellWorker::flushLogs（约第 %d 行）丢弃非日志任务时缺少 %q——必须用 diagBudget 记一次日志",
						group, winShell, line, need))
				}
			}
		} else {
			*problems = append(*problems, fmt.Sprintf("%s：%s 缺少 ShellWorker::flushLogs 定义", group, winShell))
		}
	} else {
		*problems = append(*problems, fmt.Sprintf("%s：读取 %s 失败：%v", group, winShell, err))
	}
	if data, err := fs.ReadFile(fsys, "shims/windows/src/diagnostics.cpp"); err == nil {
		_ = data
	}
}
