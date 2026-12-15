// checks_focus_loss.go：候选窗无特权——焦点离开即关闭、清空候选与输入（三端契约）。
//
// 用户原则：候选窗只是一个普通弹出窗口，不得留在他处截走鼠标。IMK 只在客户端
// 文本焦点变化时回调 commitComposition/deactivateServer，应用切换、Space 切换、
// 联想态（无 marked text）都不会触发；Windows OnSetFocus(FALSE) 与 Linux focus_out
// 则本来就按「会话结束」收尾。macOS 用进程级 NSWorkspace 通知 + 面板失键通知补齐，
// 三端语义一致：已确认段落盘、剩余拼音丢弃、联想退出、面板与提示收起。
package main

import (
	"fmt"
	"io/fs"
	"strings"
)

func checkCandidateNoPrivilege(fsys fs.FS, problems *[]string) {
	const group = groupCandidateNoPrivilege
	fail := func(format string, args ...any) {
		*problems = append(*problems, fmt.Sprintf("%s：%s", group, fmt.Sprintf(format, args...)))
	}
	// macOS：进程级焦点守卫（应用激活 / Space 切换）+ 面板失键钩子，收尾走统一入口。
	checkContains(fsys, problems, group, macController,
		"NSWorkspace.didActivateApplicationNotification", "NSWorkspace.activeSpaceDidChangeNotification",
		"func abandonSessionOnFocusLoss()", "static func handleFocusLossSignal(pid: pid_t?)",
		"CandidatePanelController.onResignKey", "refresh(lastClient)")
	// 切换到本输入法时显示当前中英状态（用户反馈：切过来不知道当前模式）：
	// macOS 无托盘指示器，activateServer 在真切换（离开超阈值回来/首次激活）
	// 时弹模式 toast，文本框间毫秒级点转不弹；Linux 在 ibus enable+focus 时
	// 用辅助文本提示同一状态。Windows 由托盘图标承担（既有决策不变）。
	checkContains(fsys, problems, group, macController,
		"static func noteSwitchAway()",
		"static func shouldShowModeToastOnActivate(now: TimeInterval) -> Bool",
		"showToast(enMode ? \"英文模式\" : \"中文模式\",")
	checkContains(fsys, problems, group, linuxEngine,
		"engine_class->enable = on_enable", "engine_class->disable = on_disable",
		"focused_ = true; maybeShowActivationToast();")
	checkContains(fsys, problems, group, "shims/linux/engine/engine_state.hpp",
		"void maybeShowActivationToast() {", "void engineEnabled() {")
	checkContains(fsys, problems, group, macKeyTest,
		"首次切换到本输入法显示中文模式提示", "切走超过阈值再切回显示模式提示")
	// 候选窗/联想面板的鼠标、翻页、右键菜单是 AppKit 回调，不是 IMK 回调：
	// 会话结束后向 IMK 要 client 可能 EXC_BAD_ACCESS，必须统一用 lastClient。
	for _, sig := range []string{
		"func showNativePanel(client: (any IMKTextInput)?) -> Bool",
		"func showAssociatePanel(client: (any IMKTextInput)?, candidates: [Candidate]) -> Bool",
	} {
		body, ok := swiftFunctionBody(mustRead(fsys, macController), sig)
		if !ok {
			fail("找不到 %s 定义", sig)
			continue
		}
		if strings.Contains(body, "self.client()") {
			fail("%s 的 AppKit 回调仍调用 self.client()——必须用 lastClient", sig)
		}
		if !strings.Contains(body, "lastClient") {
			fail("%s 没有使用 lastClient", sig)
		}
	}
	checkContains(fsys, problems, group, macPanel,
		"NSWindow.didResignKeyNotification", "static var onResignKey")
	checkContains(fsys, problems, group, macKeyTest, "handleFocusLossSignal")
	// Windows：OnSetFocus(FALSE) 必须重置会话并收候选窗（不是只关按键闸门）。
	if body, line, ok := cppFunctionBody(stripCppComments(mustRead(fsys, winShell)),
		"HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground)"); ok {
		for _, needle := range []string{"resetSession()", "endComposition()"} {
			if !strings.Contains(body, needle) {
				fail("%s 的 OnSetFocus（约第 %d 行）缺少 %s——失焦必须结束会话并收候选窗", winShell, line, needle)
			}
		}
	} else {
		fail("%s 找不到 ChaosetTIP::OnSetFocus 定义", winShell)
	}
	// Windows：候选窗右键菜单模态期间（候选窗是菜单 owner，不能销毁）被吞的退场必须在
	// 菜单关闭后按当前状态补做，否则 Win+Space/Alt+Tab 切走后 TOPMOST 候选窗残留。
	checkContains(fsys, problems, group, winTipCands, "if (!active && menuRetirePending_)")
	checkContains(fsys, problems, group, winShell, "menuRetirePending_ = true;")
	if body, line, ok := cppFunctionBody(stripCppComments(mustRead(fsys, winTipCands)), "void ChaosetTIP::setContextMenuTracking(bool active)"); ok {
		for _, needle := range []string{"menuRetirePending_ = false;", "retireUiCompletely()", "OnSetFocus(FALSE)", "onForegroundChanged(GetForegroundWindow())"} {
			if !strings.Contains(body, needle) {
				fail("%s 的 setContextMenuTracking（约第 %d 行）缺少 %s——菜单关闭后必须按当前状态补做退场", winTipCands, line, needle)
			}
		}
	} else {
		fail("%s 找不到 ChaosetTIP::setContextMenuTracking 定义", winTipCands)
	}
	// macOS：焦点守卫还要看在飞操作与失联态——乐观输入可能已被退格回放删空，但
	// pendingOps 里的退格/重建还没回来，不看就会留下面板与定时器；收尾必须清客户端 marked 区。
	if body := swiftBraceBlock(stripCppComments(mustRead(fsys, macController)), "func abandonSessionOnFocusLoss() {"); body == "" ||
		!strings.Contains(body, "!pendingOps.isEmpty || engineLost") {
		fail("%s 的 abandonSessionOnFocusLoss 守卫没有包含在飞操作/失联态（!pendingOps.isEmpty || engineLost）", macController)
	} else if !strings.Contains(body, "refresh(lastClient)") {
		fail("%s 的 abandonSessionOnFocusLoss 收尾不再 refresh(lastClient)——客户端里的 marked 区会残留", macController)
	}
	// Linux：focus_out 回调必须绑定，且 focusOut() 函数体本身要重置会话并收 lookup table
	// （文件里别处也有 hideLookupTable()，按函数体判，不能整文件找）。
	checkContains(fsys, problems, group, linuxEngine, "focus_out = on_focus_out", "void IbusEngineState::focusOut()")
	if body, line, ok := cppFunctionBody(stripCppComments(mustRead(fsys, linuxEngine)), "void IbusEngineState::focusOut()"); ok {
		for _, needle := range []string{"sessionReset()", "hideLookupTable()"} {
			if !strings.Contains(body, needle) {
				fail("%s 的 focusOut（约第 %d 行）缺少 %s——失焦必须结束会话并收候选表", linuxEngine, line, needle)
			}
		}
	} else {
		fail("%s 找不到 focusOut() 定义", linuxEngine)
	}
	// 文档记录契约。
	checkContains(fsys, problems, group, uiParityDoc, "候选窗没有特权", "焦点守卫")
}
