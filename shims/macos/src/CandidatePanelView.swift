// CandidatePanelView.swift：macOS 候选窗视图宿主（Slint 视觉承载）。
//
// 候选词视觉（键帽、蓝色预选胶囊、学习标记、双滑杆 SVG 齿轮、上下双箭头、
// 页码与浅/深配色）已全部迁移到共享的 shims/settings/ui/candidate.slint，
// 经 CandidateSlintBridge.cpp 用 Slint 软件渲染器栅格化后由本 NSView 展示；
// 本文件只保留 AppKit 窗口级职责：非激活面板首击、鼠标抬起命中、右键删除、
// VoiceOver 子元素与外观变化重绘。不再有任何 AppKit 手绘几何/图标代码。

import AppKit

// MARK: - C 桥接（CandidateSlintBridge.cpp）

@_silgen_name("chaoset_slint_create")
func chaoset_slint_create() -> UnsafeMutableRawPointer?
@_silgen_name("chaoset_slint_destroy")
func chaoset_slint_destroy(_ handle: UnsafeMutableRawPointer?)
@_silgen_name("chaoset_slint_set_callbacks")
func chaoset_slint_set_callbacks(
    _ select: (@convention(c) (Int32) -> Void)?,
    _ settings: (@convention(c) () -> Void)?,
    _ pageUp: (@convention(c) () -> Void)?,
    _ pageDown: (@convention(c) () -> Void)?,
    _ dismiss: (@convention(c) () -> Void)?,
    _ deleteCandidate: (@convention(c) (Int32) -> Void)?
)
@_silgen_name("chaoset_slint_update")
func chaoset_slint_update(
    _ handle: UnsafeMutableRawPointer?,
    _ texts: UnsafePointer<UnsafePointer<CChar>?>,
    _ learned: UnsafePointer<UInt8>,
    _ count: Int32,
    _ page: Int32,
    _ pageCount: Int32,
    _ selectedIndex: Int32,
    _ loading: Int32,
    _ dark: Int32,
    _ outWidth: UnsafeMutablePointer<Float>,
    _ outHeight: UnsafeMutablePointer<Float>
)
@_silgen_name("chaoset_slint_render")
func chaoset_slint_render(_ handle: UnsafeMutableRawPointer?, _ x: Float, _ y: Float)
@_silgen_name("chaoset_slint_hide")
func chaoset_slint_hide(_ handle: UnsafeMutableRawPointer?)

// 全局回调 trampoline：Slint C++ → Swift 现视为 CandidatePanelView 的静态属性。
private var slintSelect: ((Int) -> Void)?
private var slintSettings: (() -> Void)?
private var slintPageUp: (() -> Void)?
private var slintPageDown: (() -> Void)?
private var slintDismiss: (() -> Void)?
private var slintDelete: ((Int) -> Void)?

private let onSelectTrampoline: @convention(c) (Int32) -> Void = { slintSelect?(Int($0)) }
private let onSettingsTrampoline: @convention(c) () -> Void = { slintSettings?() }
private let onPageUpTrampoline: @convention(c) () -> Void = { slintPageUp?() }
private let onPageDownTrampoline: @convention(c) () -> Void = { slintPageDown?() }
private let onDismissTrampoline: @convention(c) () -> Void = { slintDismiss?() }
private let onDeleteTrampoline: @convention(c) (Int32) -> Void = { slintDelete?(Int($0)) }

// MARK: - 候选窗视图

final class CandidatePanelView: NSView {
    struct Item {
        let text: String
        let fromUser: Bool
    }

    private var items: [Item] = []
    private var isLoading = false
    private var page = 0
    private var pageCount = 0
    var selectedIndex = 0
    var onSelect: ((Int) -> Void)?
    var onPageDown: (() -> Void)?
    var onPageUp: (() -> Void)?
    var onSettings: (() -> Void)?
    var onDelete: ((Int) -> Void)?
    var onDismiss: (() -> Void)?

    private var handle: UnsafeMutableRawPointer?
    private var hitAreas: [(rect: NSRect, index: Int)] = []
    private var contentHeight: CGFloat = 0
    var axChildren: [CandidateAXItem] = []
    override var isFlipped: Bool { true }

    var itemCount: Int { items.count }

    // candidate.slint 的 pt 口径几何（Visual parity 基准导出用）。
    enum Layout {
        static let fontSize: CGFloat = 15
        static let indexFontSize: CGFloat = 11
        static let padding: CGFloat = 8
        static let firstPadLeft: CGFloat = 10
        static let itemPadX: CGFloat = 8
        static let gap: CGFloat = 12
        static let lineSpacing: CGFloat = 4
        static let maxWidth: CGFloat = 720
        static let maxRows = 3
        static let textH: CGFloat = ceil(fontSize * 1.4)
        static let chevronBoxW: CGFloat = 40
        static let chipPadX: CGFloat = 4
        static let chipPadY: CGFloat = 2
        static let chipRadius: CGFloat = 4
        static let panelRadius: CGFloat = 10
        static let pillMargin: CGFloat = 2
    }

    override init(frame frameRect: NSRect) {
        super.init(frame: frameRect)
        handle = chaoset_slint_create()
        slintSelect = { [weak self] i in self?.onSelect?(i) }
        slintSettings = { [weak self] in self?.onSettings?() }
        slintPageUp = { [weak self] in self?.onPageUp?() }
        slintPageDown = { [weak self] in self?.onPageDown?() }
        slintDismiss = { [weak self] in self?.onDismiss?() }
        slintDelete = { [weak self] i in self?.onDelete?(i) }
        chaoset_slint_set_callbacks(
            onSelectTrampoline, onSettingsTrampoline, onPageUpTrampoline,
            onPageDownTrampoline, onDismissTrampoline, onDeleteTrampoline
        )
    }

    required init?(coder: NSCoder) { fatalError("unsupported") }

    deinit {
        chaoset_slint_destroy(handle)
        handle = nil
        if slintSelect != nil {
            slintSelect = nil; slintSettings = nil; slintPageUp = nil
            slintPageDown = nil; slintDismiss = nil; slintDelete = nil
        }
    }

    private var isDark: Bool {
        CandidateAppearance.isDark(effectiveAppearance: effectiveAppearance)
    }

    private func updateSlint(dark: Bool, preserveWidth: CGFloat) -> NSSize {
        guard let handle else { return .zero }
        var w: Float = 0
        var h: Float = 0
        let texts = items.map { $0.text as NSString }
        let cStrings: [UnsafePointer<CChar>?] = texts.map { $0.utf8String }
        let flags: [UInt8] = items.map { $0.fromUser ? 1 : 0 }
        let count = Int32(items.count)
        cStrings.withUnsafeBufferPointer { cBuf in
            flags.withUnsafeBufferPointer { fBuf in
                chaoset_slint_update(
                    handle,
                    cBuf.baseAddress!,
                    fBuf.baseAddress ?? UnsafePointer<UInt8>(bitPattern: 1)!,
                    count,
                    Int32(page),
                    Int32(pageCount),
                    Int32(selectedIndex),
                    isLoading ? 1 : 0,
                    dark ? 1 : 0,
                    &w, &h
                )
            }
        }
        // Slint 逻辑像素 = pt * 96/72；换算回 pt 供 NSPanel 使用。
        let naturalW = CGFloat(w) * 72.0 / 96.0
        let naturalH = CGFloat(h) * 72.0 / 96.0
        let width = min(ceil(max(max(naturalW, minWidth), preserveWidth)), Layout.maxWidth)
        let height = ceil(max(naturalH, 20))
        contentHeight = height
        frame.size = NSSize(width: width, height: height)
        let origin = window?.convertToScreen(convert(NSPoint(x: 0, y: 0), to: nil)) ?? NSPoint(x: 0, y: 0)
        renderSlint(width: width, height: height, dark: dark, x: Float(origin.x), y: Float(origin.y))
        rebuildHitAreas(width: width, height: height)
        needsDisplay = true
        return frame.size
    }

    private var minWidth: CGFloat {
        Layout.padding * 2 + Layout.chevronBoxW + SettingsGear.boxW + 8
    }

    /// 由 Slint 自带同进程后端维护原生抗锯齿层（含 alpha 与 SVG 矢量），
    /// Swift 侧只负责 NSPanel 层级、几何与事件宿主。
    private func renderSlint(width: CGFloat, height: CGFloat, dark: Bool, x: Float, y: Float) {
        chaoset_slint_render(handle, x, y)
    }

    /// 命中区由候选窗几何生成（鼠标抬起触发、不可用箭头不注册命中区）。
    private func rebuildHitAreas(width: CGFloat, height: CGFloat) {
        hitAreas = []
        guard !isLoading else { return }
        let pad = Layout.padding
        let textH = Layout.textH
        let lineH = textH + Layout.lineSpacing
        let gearBox = SettingsGear.boxW
        let chevronBox = Layout.chevronBoxW
        let gearX = width - chevronBox - gearBox
        let dividerX = gearX + 2  // divider 高 = Layout.textH * 55 / 100，垂直居中
        let flipZoneX = dividerX + gearBox
        let arrowH: CGFloat = 9
        let pageH: CGFloat = pageCount > 0 ? 16 : 0
        let blockH = arrowH * 2 + pageH
        let blockTop = (height - blockH) / 2
        let half = blockH / 2
        if pageCount > 1 {
            if page > 0 {
                hitAreas.append((NSRect(x: flipZoneX, y: blockTop, width: width - flipZoneX, height: half), -2))
            }
            if page + 1 < pageCount {
                hitAreas.append((NSRect(x: flipZoneX, y: blockTop + half, width: width - flipZoneX, height: blockH - half), -1))
            }
        }
        hitAreas.append((NSRect(x: dividerX, y: 0, width: gearBox, height: height), -3))
        // 候选条：按行顺序累计宽度（与 candidate.slint 的 HorizontalLayout 同口径）。
        let maxContent = Layout.maxWidth - pad * 2 - chevronBox - gearBox - Layout.pillMargin * 2 - 2
        var x = pad
        var y = pad
        var rowW: CGFloat = 0
        var visible = 0
        for (i, item) in items.enumerated() {
            let padX = i == 0 ? Layout.firstPadLeft : Layout.itemPadX
            let idxW = ceil(String(i + 1).size(withAttributes: [.font: NSFont.systemFont(ofSize: Layout.indexFontSize)]).width) + Layout.chipPadX * 2
            let gap = max(3, idxW * 45 / 100)
            let markW = item.fromUser ? 6 : 0
            let textW = ceil(item.text.size(withAttributes: [.font: NSFont.systemFont(ofSize: Layout.fontSize)]).width)
            let boxW = padX * 2 + idxW + gap + textW + markW
            let add = (rowW == 0 ? 0 : Layout.gap) + boxW
            if rowW > 0, rowW + add > maxContent {
                y += lineH
                rowW = 0
                x = pad
            }
            let startX = x + rowW + (rowW == 0 ? 0 : Layout.gap)
            hitAreas.append((NSRect(x: startX, y: y, width: boxW, height: textH), i))
            rowW += add
            visible += 1
            if visible >= 6 || visible >= items.count { break }
        }
    }

    func layout(candidates: [Item], page: Int, pageCount: Int) -> NSSize {
        self.isLoading = false
        self.items = candidates
        self.page = page
        self.pageCount = pageCount
        if items.isEmpty { selectedIndex = 0 }
        else if selectedIndex >= items.count { selectedIndex = items.count - 1 }
        return updateSlint(dark: isDark, preserveWidth: 0)
    }

    func layoutLoading(preserveWidth: CGFloat) -> NSSize {
        self.isLoading = true
        self.items = []
        self.page = 0
        self.pageCount = 0
        self.selectedIndex = 0
        return updateSlint(dark: isDark, preserveWidth: preserveWidth)
    }

    func refreshSelection() {
        selectedIndex = min(selectedIndex, max(0, items.count - 1))
        _ = updateSlint(dark: isDark, preserveWidth: frame.size.width)
    }

    override func draw(_ dirtyRect: NSRect) {
        // 原生 Slint 窗口层负责绘制；NSView 仅作事件宿主。
    }

    override func removeFromSuperview() {
        chaoset_slint_hide(handle)
        super.removeFromSuperview()
    }

    override func viewDidChangeEffectiveAppearance() {
        super.viewDidChangeEffectiveAppearance()
        _ = updateSlint(dark: isDark, preserveWidth: frame.size.width)
    }

    // MARK: 鼠标（抬起触发，与旧契约一致）

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    private var pressedIndex: Int?
    private var settingsPressed = false

    override func mouseDown(with event: NSEvent) {
        let point = convert(event.locationInWindow, from: nil)
        settingsPressed = false
        pressedIndex = nil
        for (rect, index) in hitAreas where rect.contains(point) {
            // hitArea -3 = 设置齿轮（mouseUp 才触发，与 Windows 同语义）
            if index == -3 { settingsPressed = true }
            else { pressedIndex = index }
            return
        }
    }

    override func mouseUp(with event: NSEvent) {
        let point = convert(event.locationInWindow, from: nil)
        let wasSettings = settingsPressed
        let wasIndex = pressedIndex
        settingsPressed = false
        pressedIndex = nil
        if wasSettings {
            guard hitAreas.contains(where: { $0.index == -3 && $0.rect.contains(point) }) else { return }
            onSettings?()
            return
        }
        guard let index = wasIndex,
              hitAreas.contains(where: { $0.index == index && $0.rect.contains(point) })
        else {
            if wasIndex == nil, !wasSettings { onDismiss?() }
            return
        }
        switch index {
        case -1: onPageDown?()
        case -2: onPageUp?()
        default: onSelect?(index)
        }
    }

    override func menu(for event: NSEvent) -> NSMenu? {
        let point = convert(event.locationInWindow, from: nil)
        guard let hit = hitAreas.first(where: { $0.rect.contains(point) && $0.index >= 0 })
        else { return nil }
        let menu = NSMenu(title: "")
        menu.autoenablesItems = false
        let item = NSMenuItem(title: "删除该词", action: #selector(deleteCandidateMenuItem(_:)), keyEquivalent: "")
        item.target = self
        item.representedObject = hit.index
        menu.addItem(item)
        return menu
    }

    @objc private func deleteCandidateMenuItem(_ sender: NSMenuItem) {
        guard let index = sender.representedObject as? Int else { return }
        onDelete?(index)
    }

    // MARK: VoiceOver 子元素

    override func isAccessibilityElement() -> Bool { true }
    override func accessibilityRole() -> NSAccessibility.Role? { .list }
    override func accessibilityLabel() -> String? { "输入法候选词" }
    override func accessibilityValue() -> Any? {
        let list = items.enumerated().map { "\($0.offset + 1) \($0.element.text)" }.joined(separator: "，")
        return list.isEmpty ? nil : list
    }
}

extension CandidatePanelView {
    struct LayoutSnapshot {
        let fontSize: Double
        let padding: Double
        let lineSpacing: Double
        let maxWidth: Double
        let panelRadius: Double
        let textH: Double
        let indexFontSize: Double
        let firstPadLeft: Double
        let itemPadX: Double
        let gap: Double
        let chipPadX: Double
        let chipPadY: Double
        let chipRadius: Double
        let chevronBoxW: Double
        let gearBoxW: Double
        let pillMargin: Double
        let maxRows: Int
        let minWidth: Double

        static var current: LayoutSnapshot {
            LayoutSnapshot(
                fontSize: Layout.fontSize, padding: Layout.padding, lineSpacing: Layout.lineSpacing,
                maxWidth: Layout.maxWidth, panelRadius: Layout.panelRadius, textH: Layout.textH,
                indexFontSize: Layout.indexFontSize, firstPadLeft: Layout.firstPadLeft,
                itemPadX: Layout.itemPadX, gap: Layout.gap, chipPadX: Layout.chipPadX,
                chipPadY: Layout.chipPadY, chipRadius: Layout.chipRadius,
                chevronBoxW: Layout.chevronBoxW, gearBoxW: SettingsGear.boxW,
                pillMargin: Layout.pillMargin, maxRows: Layout.maxRows,
                minWidth: Layout.padding * 2 + Layout.chevronBoxW + SettingsGear.boxW + 8
            )
        }
    }
}

final class CandidateAXItem: NSAccessibilityElement {
    private let index: Int
    private weak var owner: CandidatePanelView?
    init(index: Int, owner: CandidatePanelView) {
        self.index = index
        self.owner = owner
        super.init()
    }
    @available(*, unavailable)
    required init(coder: NSCoder) { fatalError("unsupported") }
    private var itemText: String {
        guard let owner, index < owner.axItemTexts.count else { return "" }
        return owner.axItemTexts[index]
    }
    override func isAccessibilityElement() -> Bool { true }
    override func accessibilityRole() -> NSAccessibility.Role? { .button }
    override func accessibilityLabel() -> String? { "候选 \(index + 1)，\(itemText)" }
    override func accessibilityValue() -> Any? { itemText }
    override func accessibilityFrame() -> NSRect {
        guard let owner else { return .zero }
        return owner.axItemFrame(at: index)
    }
    override func accessibilityPerformPress() -> Bool {
        guard let owner else { return false }
        owner.axPressItem(at: index)
        return true
    }
}

extension CandidatePanelView {
    static let axMaxItems = 12
    var axItemTexts: [String] { items.map(\.text) }
    func axItemFrame(at index: Int) -> NSRect {
        guard index < hitAreas.count, hitAreas[index].index == index, let window else { return .zero }
        return window.convertToScreen(convert(hitAreas[index].rect, to: nil))
    }
    func axPressItem(at index: Int) {
        guard index < hitAreas.count, hitAreas[index].index == index else { return }
        let hit = hitAreas[index].index
        switch hit {
        case -1: onPageDown?()
        case -2: onPageUp?()
        default: onSelect?(hit)
        }
    }
    override func accessibilityChildren() -> [Any]? {
        guard !items.isEmpty else { return nil }
        let count = min(items.count, Self.axMaxItems)
        let children = (0..<count).map { CandidateAXItem(index: $0, owner: self) }
        axChildren = children
        return children
    }
}
