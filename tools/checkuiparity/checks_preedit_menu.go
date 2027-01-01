// checks_preedit_menu.go：预编辑分层样式（macOS 富文本 / Windows TSF display attribute）
// 与 macOS 标准输入法菜单（IMKInputController.menu()）契约。

package main

import (
	"fmt"
	"io/fs"
	"strings"
)

// checkPreeditStyle 锁住三端预编辑的视觉分层（docs/ui-parity.md「预编辑分层样式」）：
//   - macOS：setMarkedText 传 NSAttributedString，剩余拼音品牌蓝 #0066EB + 点状
//     下划线（single | patternDot），已确认段宿主正文色 + 品牌蓝实线下划线；
//   - Windows：TIP 实现 ITfDisplayAttributeProvider / ITfDisplayAttributeInfo /
//     IEnumTfDisplayAttributeInfo，经 ITfCategoryMgr::RegisterGUID 取 atom，对合成
//     范围设 GUID_PROP_ATTRIBUTE（TF_LS_DOT / TF_LS_SOLID、品牌蓝），提交/取消/
//     外部终止前清除；
//   - key_routing 回归与文档同步。
func checkPreeditStyle(fsys fs.FS, problems *[]string) {
	const group = groupPreeditStyle
	// Windows TSF：provider 接口 + QI 分支 + 类别注册 + atom + 属性应用/清理 + 两档样式值。
	checkContains(fsys, problems, group, winShell,
		"public ITfDisplayAttributeProvider",
		"EnumDisplayAttributeInfo",
		"GetDisplayAttributeInfo",
		"IID_ITfDisplayAttributeProvider",
		"GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER",
		"ITfCategoryMgr",
		"RegisterGUID(",
		"GUID_PROP_ATTRIBUTE",
		"SetValue(ec, target, &var)",
		"ShiftStart(ec, static_cast<LONG>(confirmedUnits)",
		"da.lsStyle = TF_LS_DOT",
		"da.lsStyle = TF_LS_SOLID",
		"da.crText = colorRef(kBrandBlue)",
		"da.crText = noneColor()",
		"TF_CT_COLORREF",
		"TF_ATTR_INPUT",
		"TF_ATTR_TARGET_CONVERTED",
		"RGB(0, 102, 235)",
		"clearPreeditDisplayAttributes(ctx, ec, range)",
		"clearPreeditDisplayAttributes(nullptr, ec, range)",
		"prop->Clear(ec, range)",
	)
	// 已有合成与新建合成两条 applyPreedit 分支都必须设属性（否则新建合成首帧
	// 永远没有分层样式）。
	const call = "applyPreeditDisplayAttributes(ctx, ec, range, confirmedUnits, wide.size())"
	if n := strings.Count(mustRead(fsys, winShell), call); n < 2 {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 仅在 %d 处调用 %s（已有合成与新建合成两条路径都要应用显示属性）",
			group, winShell, n, call))
	}
	// macOS：富文本预编辑（不再把纯 String 交给 setMarkedText）。
	checkContains(fsys, problems, group, macController,
		"static func preeditAttributedString(confirmed: String, pinyin: String) -> NSAttributedString",
		"Self.preeditAttributedString(confirmed: confirmedText, pinyin: remaining)",
		"static let preeditAccent = NSColor(srgbRed: 0, green: 102.0 / 255.0, blue: 235.0 / 255.0, alpha: 1)",
		".foregroundColor: preeditAccent",
		".underlineColor: preeditAccent",
		"NSUnderlineStyle.single.rawValue | NSUnderlineStyle.patternDot.rawValue",
	)
	// refresh 内必须把富文本对象传给 setMarkedText；防止回退成 plain String。
	if body, ok := swiftFunctionBody(mustRead(fsys, macController),
		"func refresh(_ client: (any IMKTextInput)?)"); !ok {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 缺少 refresh(_:) 定义", group, macController))
	} else {
		if !strings.Contains(body, "Self.preeditAttributedString(confirmed: confirmedText, pinyin: remaining)") ||
			!strings.Contains(body, "client?.setMarkedText(") {
			*problems = append(*problems, fmt.Sprintf(
				"%s：%s 的 refresh 未把 preeditAttributedString 结果传给 setMarkedText（预编辑分层丢失）",
				group, macController))
		}
	}
	// 回归与文档契约。
	checkContains(fsys, problems, group, macKeyTest,
		"markedAttributed",
		"isBrandBlue",
		"预编辑分层：已确认段实线下划线 + 宿主正文色，剩余拼音品牌蓝点状下划线",
		"预编辑样式：剩余拼音为品牌蓝文字 + 点状下划线",
	)
	checkContains(fsys, problems, group, uiParityDoc,
		"预编辑分层样式",
		"TF_LS_DOT",
		"TF_LS_SOLID",
		"patternDot",
		"GUID_PROP_ATTRIBUTE",
	)
}

// checkMacInputMenu 锁住 macOS 标准输入法菜单（IMKInputController.menu()）：
// 中英切换 / 打开设置… / 关于 Chaoset 输入法；menu() 只构建菜单（零阻塞），动作在
// 点击后执行；设置中心支持 --page input|dict|about 直达页面；key_routing 与文档同步。
func checkMacInputMenu(fsys fs.FS, problems *[]string) {
	const group = groupMacMenu
	checkContains(fsys, problems, group, macController,
		"override func menu() -> NSMenu!",
		"#selector(toggleModeFromMenu(_:))",
		"#selector(openSettingsFromMenu(_:))",
		"#selector(openAboutFromMenu(_:))",
		"切换到中文模式",
		"切换到英文模式",
		"打开设置…",
		"关于 Chaoset 输入法",
		"SettingsLauncher.open(page: .input)",
		"SettingsLauncher.open(page: .about)",
		"ModeState.toggle(bundleId: currentBundleId)",
		`showToast(nextEnglish ? "英文模式" : "中文模式", client: client)`,
	)
	// menu() 只构建菜单：不得在 menu() 内拉起设置中心/访问 client/请求引擎（菜单
	// 绘制期间系统随时会调用它，任何耗时或悬空 client 访问都会拖慢/崩溃输入法）。
	if body, ok := swiftFunctionBody(mustRead(fsys, macController),
		"override func menu() -> NSMenu!"); !ok {
		*problems = append(*problems, fmt.Sprintf(
			"%s：%s 缺少 menu() 实现", group, macController))
	} else {
		for _, forbidden := range []string{
			"SettingsLauncher.open", "self.client()", "resetEnginePipeline(", "flushConfirmed(",
		} {
			if strings.Contains(body, forbidden) {
				*problems = append(*problems, fmt.Sprintf(
					"%s：%s 的 menu() 不得直接执行 %s（菜单绘制只构建条目，动作放点击后）",
					group, macController, forbidden))
			}
		}
	}
	// 设置中心页参数（--page input|dict|about）：打开关于必须直达关于页。
	checkContains(fsys, problems, group, macLauncher,
		"enum Page: String",
		"case input",
		"case dict",
		"case about",
		`["--page", page.rawValue]`,
		"configuration.arguments = pageArguments(page)",
		"configuration.createsNewApplicationInstance = true",
		"process.arguments = pageArguments(page)",
	)
	checkContains(fsys, problems, group, macKeyTest,
		"输入法菜单：随当前模式显示切换到中文 + 设置/关于且动作接线",
		"输入法菜单：打开设置与关于落到设置中心对应页",
		"输入法菜单：中英切换立即生效并提示模式",
		"输入法菜单：切回中文后条目变为切换到英文模式",
		"SettingsLauncher.openHandlerForTests",
	)
	checkContains(fsys, problems, group, uiParityDoc,
		"IMKInputController.menu()",
		"标准输入法菜单",
		"关于 Chaoset 输入法",
	)
}
