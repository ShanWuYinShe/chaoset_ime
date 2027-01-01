// groups.go：检查组名称的唯一表。
//
// 组名只在这里定义：检查函数内部用 "const group = groupXxx" 引用，run.go 的注册表
// 也用同一个常量。这样「实际运行的组」与「成功输出打印的组」不会出现两份清单漂移
// （旧实现把组清单硬编码在成功信息里，漏掉了 11 个实际运行的组）。
package main

const (
	// 设置窗、学习数据与设置核心（方案 A）。
	groupSettingsSharedText    = "设置窗共享文案"
	groupLearningGUI           = "学习数据 GUI"
	groupNoGoEngine            = "Go 引擎已移除"
	groupImportEntries         = "词库导入入口"
	groupImportSafety          = "词库导入安全"
	groupAssociateImmediacy    = "关闭联想即时性"
	groupBackspaceSemantics    = "退格键语义"
	groupModifierMapping       = "修饰键映射"
	groupShiftAccounting       = "Shift 记账"
	groupResetSemantics        = "reset 语义"
	groupLetterCaseComposition = "字母入组词大小写"
	groupSettingsContract      = "设置窗契约"
	groupSettingsVisual        = "设置窗视觉令牌"
	groupIconRules             = "图标规范"
	groupSettingsCore          = "设置核心（Rust 单一真源）"

	// Windows 壳专属契约。
	groupUILess             = "UILess 能力"
	groupForegroundFallback = "焦点兜底"
	groupActiveGate         = "输入法激活判据"
	groupCrashLog           = "崩溃日志"
	groupModeIndicator      = "模式指示器/UI 宿主"
	groupPopupOwner         = "浮窗 owner"
	groupInactiveNoAction   = "非激活零动作"
	groupInactiveZeroSide   = "非激活零副作用"
	groupDaemonSpawnGuard   = "daemon 懒启动去抖"
	groupDllUnload          = "DLL 卸载安全"
	groupTrayModeScope      = "托盘与中英作用域"
	groupTrayLifecycle      = "托盘生命周期"
	groupTrayActive         = "托盘可见性（active）"
	groupToggleModeHotkey   = "无焦点中英切换热键"
	groupTrayPalette        = "托盘配色"
	groupTsfZeroBlock       = "TSF 回调零跨进程等待"
	groupAsyncEngine        = "异步引擎管线"
	groupWindowsInstall     = "Windows 安装安全"
	groupWindowsVersionInfo = "Windows 版本信息"

	// 构建/打包/CI/文档。
	groupPackaging = "打包安装"
	// 发行面 Rust 化：构建/打包链只从 crates/chaosetctl 产出 chaosetctl，三分发
	// 入口统一 chaosetctl import，已删除的 Go 工具路径不得回归。
	groupRustCLIShipping = "Rust CLI 发行面"
	groupVersionSource   = "版本号来源"
	groupCICoverage      = "CI 覆盖"
	groupDocParity       = "文档对照"
	groupModuleLayout    = "模块布局与文件预算"
	groupArchitectureDoc = "架构文档"

	// 候选窗与候选点选。
	groupCandidateGeometry    = "候选窗几何"
	groupCandidateGear        = "候选窗齿轮"
	groupCandidateDivider     = "候选窗分割线"
	groupCandidateTheme       = "候选窗配色"
	groupCandidatePageSize    = "候选每页数量"
	groupCandidateMouseUp     = "候选点选（mouseup）"
	groupCandidateClick       = "候选点选"
	groupCandidateNoPrivilege = "候选窗无特权（失焦即收）"
	groupCandidateDelete      = "候选右键删除"
	groupCandidateGearMouseUp = "候选窗齿轮 mouseUp"
	// issue#2：方向键页内预选与上下双翻页箭头（Windows/macOS/Linux 按键语义）。
	groupCandidatePageArrows    = "候选窗翻页箭头"
	groupCandidateDirectionKeys = "候选窗方向键预选"

	// 浮窗模式 Toast 配色（docs/ui-parity.md「Toast 配色」；mac 侧由
	// shims/macos/tests/visual-parity.sh F 段逐色断言）。
	groupToastTheme = "Toast 配色"

	// 跨端行为与 daemon 生命周期。
	groupDaemonSingleton = "daemon 单实例"
	groupShellEscaping   = "shell 变量转义"

	// macOS 安装/升级：TIS 输入源登记必须幂等（重复注册会累积重复条目）。
	groupMacTisIdempotent = "macOS 输入源登记幂等"

	// 预编辑分层样式（macOS 富文本 / Windows TSF display attribute）与 macOS
	// 标准输入法菜单（IMKInputController.menu()）。
	groupPreeditStyle = "预编辑分层样式"
	groupMacMenu      = "macOS 输入法菜单"
)
