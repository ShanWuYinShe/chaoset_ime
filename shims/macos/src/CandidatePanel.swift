// CandidatePanel.swift：macOS 原生候选窗（AppKit 自绘）。
//
// 架构决策（2026-10-25，用户拍板）：macOS 壳从「daemon 渲染 PNG 贴图」
// 切换到壳内原生绘制。理由：
//   1. 消除跨进程像素管线（daemon 栅格化+PNG+base64+JSON+socket+壳解码
//      ≈5ms/帧 → NSView 直接绘制，Retina 由系统自动处理，无需 scale 逻辑）；
//   2. 系统原生能力回归：NSColor 动态色自动跟随深浅色、系统字体渲染、
//      辅助功能（VoiceOver 可读候选）、鼠标点选候选（贴图方案的
//      ignoresMouseEvents=true 曾是功能缺口）；
//   3. daemon 渲染管线的一处皮肤状态机缺陷（WithDarkMode 漏拷配色）曾
//      导致深色键帽全坏且单测未拦——原生方案不存在跨进程皮肤状态机。
// 代价：macOS 与 Windows/Linux 的候选窗视觉从此分叉（各自原生自绘），
// 视觉改动需要双端同步。三端壳都不再使用 daemon 贴图后，daemon 侧的
// PNG 渲染链路（renderer 包 + candidateImage IPC）已于 2026-10-27 删除。
//
// 视觉复刻 skin.DefaultSkinFor 的设计（键帽序号 + 首选蓝胶囊 + 学习标记），
// 色值与 skin/skin.go 保持一致；浅/深是两套**静态 sRGB NSColor**，每次 draw
// 按 effectiveAppearance 选择（不是 NSColor 动态色——机制描述以代码为准，
// 2026-10-30 审计 A16 修正过期注释）。

import AppKit
import os

// 2026-11-06 架构拆分：本文件只保留对外 API 薄壳（单例/show/hide/回调装配）与
// 模式提示；视图在 CandidatePanelView.swift，NSPanel 构造在 CandidatePanelWindow.swift，
// 主题/布局常量在 CandidateTheme.swift，设置模型在 CandidateSettings.swift。

// MARK: - 面板单例管理

/// 全进程共用一个候选窗面板（同旧 imagePanel 的理由：IMK 每个输入上下文
/// 建一个 Controller 实例，实例各自持面板会残留；任何时刻最多一个可见）。
enum CandidatePanelController {
    private static let logger = Logger(subsystem: "ime.chaoset.inputmethod", category: "candidate")

    private static var panel: NSPanel?
    private static var view: CandidatePanelView?
    /// 点击候选的回调，由 Controller 在显示时设置（weak self 由调用方保证）。
    static var onSelect: ((Int) -> Void)?
    /// 点击折叠区翻下一页的回调，与 onSelect 同约定。
    static var onPageDown: (() -> Void)?
    /// 末页时折叠区箭头变 ⌃，点击翻上一页。
    static var onPageUp: (() -> Void)?
    /// 候选栏齿轮点击（mouseUp 且仍在齿轮区才打开设置窗口）。
    static var onSettings: (() -> Void)?
    /// 右键候选「删除该词」回调，与 onSelect 同约定。
    static var onDelete: ((Int) -> Void)?
    /// 面板失去 key 状态时的回调（控制器用它结束会话；候选窗没有特权，失键即收）。
    /// 由控制器在装焦点守卫时设置一次，hide() 不清。
    static var onResignKey: (() -> Void)?
    /// 页内预选序号（0 起，当前页切片内）。方向键移动、空格确认与高亮 pill
    /// 共用；show()（新输入/翻页/选词刷新）时归零。
    static var selectedIndex = 0
    /// 上一次实际候选展示的尺寸（pt），loading `"..."` 复用以避免面板边界跳动。
    private static var lastRealWidth: CGFloat = 0
    private static var lastRealHeight: CGFloat = 0
    /// 上次展示候选对应的上下文标识（组词 input + page 或联想来源+页码）。
    /// 仅上下文标识未变的结果晚到刷新才保留页内预选；新输入/翻页仍归零。
    private static var lastContextKey: String = ""

    /// 已布局（可见）候选数：方向键只在可见项内移动。
    static var itemCount: Int { view?.itemCount ?? 0 }

    /// 页内移动预选：成功返回 true；已在页首/页尾返回 false（调用方据此翻页）。
    static func moveSelection(_ delta: Int) -> Bool {
        let count = itemCount
        guard count > 0 else { return false }
        let next = selectedIndex + delta
        guard next >= 0, next < count else { return false }
        setSelectedIndex(next)
        return true
    }

    /// 指定页内预选（内部钳制到可见候选范围），立即重绘高亮 pill。
    static func setSelectedIndex(_ index: Int) {
        let count = itemCount
        let clamped = count <= 0 ? 0 : min(max(index, 0), count - 1)
        selectedIndex = clamped
        guard let v = view else { return }
        v.selectedIndex = clamped
        v.needsDisplay = true
    }

    /// 显示候选窗。originProvider 在内容尺寸确定后被调用，返回面板左上角
    /// 屏幕坐标（Controller 用它把候选窗钉在光标下方）。
    static func show(candidates: [CandidatePanelView.Item], page: Int, pageCount: Int,
                     contextKey: String,
                     originProvider: (NSSize) -> NSPoint) -> Bool {
        guard !candidates.isEmpty else {
            hide()
            return false
        }
        let p = ensurePanel()
        guard let v = view else {
            // 候选窗创建失败时没有系统错误弹窗；写统一日志，配合
            // log show --predicate 'subsystem == "ime.chaoset.inputmethod"' 排障。
            logger.error("候选窗 view 创建失败，本次不显示候选")
            return false
        }
        v.onSelect = { onSelect?($0) }
        v.onPageDown = { onPageDown?() }
        v.onPageUp = { onPageUp?() }
        v.onSettings = { onSettings?() }
        v.onDelete = { onDelete?($0) }
        v.onDismiss = { CandidatePanelController.hide() }
        // 页内预选：新输入/翻页/选词（contextKey 变化）归零；仅同一上下文的结果
        // 晚到刷新保留当前预选，避免异步回包把方向键刚移到的预选跳回第 1 项。
        let keepSel = (contextKey == lastContextKey)
        lastContextKey = contextKey
        if !keepSel { selectedIndex = 0 }
        v.selectedIndex = selectedIndex
        let size = v.layout(candidates: candidates, page: page, pageCount: pageCount)
        lastRealWidth = size.width
        lastRealHeight = size.height
        p.setContentSize(size)
        p.setFrameTopLeftPoint(originProvider(size))
        p.orderFront(nil)
        return true
    }

    /// 异步请求在飞时显示单条平静 `"..."` 占位：无高亮、无序号键帽，且延续此前真实宽度。
    static func showLoading(originProvider: (NSSize) -> NSPoint) -> Bool {
        let p = ensurePanel()
        guard let v = view else {
            logger.error("候选窗 view 创建失败，本次不显示加载占位")
            return false
        }
        v.onSelect = nil
        v.onPageDown = nil
        v.onPageUp = nil
        v.onSettings = { onSettings?() }
        v.onDelete = nil
        // loading 占位期间点空白区也要收起面板：此前 onDismiss=nil 且
        // mouseUp 明确跳过 isLoading，点击被静默吞掉（2026-11-30 体验审查）。
        v.onDismiss = { CandidatePanelController.hide() }
        selectedIndex = 0
        v.selectedIndex = 0
        lastContextKey = ""
        let preserveW = p.isVisible ? lastRealWidth : 0
        let preserveH = p.isVisible ? lastRealHeight : 0
        let size = v.layoutLoading(preserveWidth: preserveW, preserveHeight: preserveH)
        p.setContentSize(size)
        p.setFrameTopLeftPoint(originProvider(size))
        p.orderFront(nil)
        return true
    }

    static func hide() {
        panel?.orderOut(nil)
        lastRealWidth = 0
        lastRealHeight = 0
        lastContextKey = ""
        selectedIndex = 0
        onSelect = nil
        onPageDown = nil
        onPageUp = nil
        onSettings = nil
        onDelete = nil
        view?.onDismiss = nil
    }

    private static func ensurePanel() -> NSPanel {
        if let panel, let view = panel.contentView as? CandidatePanelView {
            _ = view
            return panel
        }
        // NSPanel 的构造与窗口级配置细节见 CandidatePanelWindow.swift。
        let built = CandidatePanelWindow.make()
        panel = built.panel
        view = built.view
        NotificationCenter.default.addObserver(
            forName: NSWindow.didResignKeyNotification, object: built.panel, queue: .main
        ) { _ in onResignKey?() }
        return built.panel
    }

    /// 面板当前是否可见（单测断言「失焦后候选窗已收起」用）。
    static var isVisible: Bool { panel?.isVisible ?? false }
    static var isLoadingPlaceholderForTests: Bool { view?.isLoadingPlaceholder ?? false }
}

// MARK: - 模式切换提示（短暂 toast）

// 中英模式切换此前零反馈，用户只能靠打字试探才知道当前模式
// （2026-10-27 审查，三端统一补齐）。与候选窗同等层级的小胶囊，
// 短暂显示后自动消失；连续切换时旧定时器作废，不会提前收起新提示。

/// 模式提示的展示时长（秒）。
private let modeToastDuration: TimeInterval = 1.2

final class ModeToastView: NSView {
    var text: String = "" { didSet { needsDisplay = true } }

    // 2026-12 视觉重做：模式切换用「状态徽章 + 文案」的胶囊，
    // 中文模式 = 品牌蓝徽章（#0066EB + 白字），英文模式 = 中性徽章
    // （蓝白控件家族 controlBg #F0F5FB/#223353 + controlBorder #C9D9EB/#3A5074
    // 1pt 描边 + 主文字色，不用偏灰的描边色当底）；错误/提示类文本无徽章，居中排版。
    // 字体 13pt semibold、高度 36pt、圆角 12pt（Windows mode_toast.cpp 同值）。
    static let height: CGFloat = 36
    static let badgeSize: CGFloat = 22
    static let textFont = NSFont.systemFont(ofSize: 13, weight: .semibold)
    static let badgeFont = NSFont.systemFont(ofSize: 11, weight: .semibold)
    static let accentBadge = NSColor(srgbRed: 0x00 / 255.0, green: 0x66 / 255.0, blue: 0xEB / 255.0, alpha: 1)
    static let neutralBadgeLight = NSColor(srgbRed: 0xF0 / 255.0, green: 0xF5 / 255.0, blue: 0xFB / 255.0, alpha: 1)
    static let neutralBadgeBorderLight = NSColor(srgbRed: 0xC9 / 255.0, green: 0xD9 / 255.0, blue: 0xEB / 255.0, alpha: 1)
    static let neutralBadgeDark = NSColor(srgbRed: 0x22 / 255.0, green: 0x33 / 255.0, blue: 0x53 / 255.0, alpha: 1)
    static let neutralBadgeBorderDark = NSColor(srgbRed: 0x3A / 255.0, green: 0x50 / 255.0, blue: 0x74 / 255.0, alpha: 1)

    struct Badge {
        let glyph: String
        let accent: Bool
    }

    /// 模式类提示映射到徽章；其余文本（错误/状态提示）返回 nil 走纯文字居中排版。
    static func badge(for text: String) -> Badge? {
        switch text {
        case "中文模式": return Badge(glyph: "中", accent: true)
        case "英文模式": return Badge(glyph: "英", accent: false)
        default: return nil
        }
    }

    /// 浅/深 Toast 配色（与候选窗面板同族，两端同值）：draw 与 panel_metrics
    /// （visual-parity.sh「Toast 配色」逐色断言）共用这一单一出口，
    /// docs/ui-parity.md「Toast 配色」是文档事实源。
    static func palette(isDark: Bool) -> (bg: NSColor, text: NSColor, stroke: NSColor) {
        if isDark {
            return (
                bg: NSColor(srgbRed: 0x1A / 255.0, green: 0x27 / 255.0, blue: 0x40 / 255.0, alpha: 0xEB / 255.0),
                text: NSColor(srgbRed: 0xF2 / 255.0, green: 0xF6 / 255.0, blue: 0xFC / 255.0, alpha: 1),
                stroke: NSColor(white: 1, alpha: 0x24 / 255.0)
            )
        }
        return (
            bg: NSColor(srgbRed: 1, green: 1, blue: 1, alpha: 0xF2 / 255.0),
            text: NSColor(srgbRed: 0x1D / 255.0, green: 0x1D / 255.0, blue: 0x1F / 255.0, alpha: 1),
            stroke: NSColor(white: 0, alpha: 0x1A / 255.0)
        )
    }

    override func draw(_ dirtyRect: NSRect) {
        // 与候选窗一致：用户主题优先（system 跟随系统，light/dark 强制）。
        let isDark = CandidateAppearance.isDark(effectiveAppearance: effectiveAppearance)
        let p = ModeToastView.palette(isDark: isDark)
        let path = NSBezierPath(roundedRect: bounds, xRadius: 12, yRadius: 12)
        p.bg.setFill()
        path.fill()
        p.stroke.setStroke()
        path.lineWidth = 1
        path.stroke()
        let attrs: [NSAttributedString.Key: Any] = [
            .font: ModeToastView.textFont,
            .foregroundColor: p.text,
        ]
        let size = (text as NSString).size(withAttributes: attrs)
        if let badge = ModeToastView.badge(for: text) {
            let badgeRect = NSRect(x: 8, y: (bounds.height - ModeToastView.badgeSize) / 2,
                                   width: ModeToastView.badgeSize, height: ModeToastView.badgeSize)
            let badgePath = NSBezierPath(roundedRect: badgeRect, xRadius: 7, yRadius: 7)
            let badgeFill = badge.accent ? ModeToastView.accentBadge
                : (isDark ? ModeToastView.neutralBadgeDark : ModeToastView.neutralBadgeLight)
            let badgeBorder = badge.accent ? ModeToastView.accentBadge
                : (isDark ? ModeToastView.neutralBadgeBorderDark : ModeToastView.neutralBadgeBorderLight)
            badgeFill.setFill()
            badgePath.fill()
            badgeBorder.setStroke()
            badgePath.lineWidth = 1
            badgePath.stroke()
            let glyphAttrs: [NSAttributedString.Key: Any] = [
                .font: ModeToastView.badgeFont,
                .foregroundColor: badge.accent ? NSColor.white : p.text,
            ]
            let glyphSize = (badge.glyph as NSString).size(withAttributes: glyphAttrs)
            (badge.glyph as NSString).draw(
                at: NSPoint(x: badgeRect.midX - glyphSize.width / 2,
                            y: badgeRect.midY - glyphSize.height / 2),
                withAttributes: glyphAttrs)
            (text as NSString).draw(
                at: NSPoint(x: 38, y: (bounds.height - size.height) / 2),
                withAttributes: attrs)
        } else {
            (text as NSString).draw(
                at: NSPoint(x: (bounds.width - size.width) / 2, y: (bounds.height - size.height) / 2),
                withAttributes: attrs)
        }
    }

    /// 按文本内容计算胶囊尺寸（模式类左侧含 22×22 徽章，其余纯文字居中）。
    static func size(for text: String) -> NSSize {
        let attrs: [NSAttributedString.Key: Any] = [.font: ModeToastView.textFont]
        let s = (text as NSString).size(withAttributes: attrs)
        if badge(for: text) != nil {
            return NSSize(width: ceil(8 + badgeSize + 8 + ceil(s.width) + 14), height: height)
        }
        return NSSize(width: ceil(ceil(s.width) + 28), height: height)
    }
}

enum ModeToastController {
    private static var panel: NSPanel?
    private static var hideWork: DispatchWorkItem?

    /// 在给定左上角坐标显示提示，约 1.2 秒后自动消失。
    static func show(text: String, topLeft: NSPoint) {
        let p = ensurePanel()
        guard let v = p.contentView as? ModeToastView else { return }
        v.text = text
        let size = ModeToastView.size(for: text)
        p.setContentSize(size)
        p.setFrameTopLeftPoint(topLeft)
        p.orderFront(nil)
        hideWork?.cancel()
        let work = DispatchWorkItem { [weak p] in p?.orderOut(nil) }
        hideWork = work
        DispatchQueue.main.asyncAfter(deadline: .now() + modeToastDuration, execute: work)
    }

    /// 立即收起（会话结束/切换输入法时调用，不等定时器）。
    static func hide() {
        hideWork?.cancel()
        panel?.orderOut(nil)
    }

    private static func ensurePanel() -> NSPanel {
        if let panel, panel.contentView is ModeToastView { return panel }
        let p = NSPanel(
            contentRect: NSRect(x: 0, y: 0, width: 10, height: 10),
            styleMask: [.borderless, .nonactivatingPanel],
            backing: .buffered,
            defer: false
        )
        // 层级同候选窗用 .floating（不遮蔽菜单栏，见候选窗处注释）
        p.level = .floating
        p.isOpaque = false
        p.backgroundColor = .clear
        // 纯提示：不接收鼠标（点击穿透到宿主），不抢焦点，跟随 Space/全屏
        p.ignoresMouseEvents = true
        p.hasShadow = true
        p.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .stationary]
        let v = ModeToastView(frame: NSRect(x: 0, y: 0, width: 10, height: 10))
        v.autoresizingMask = [.width, .height]
        p.contentView = v
        panel = p
        return p
    }
}
