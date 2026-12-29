// CandidatePanelView.swift：macOS 原生候选窗视图（布局/绘制/鼠标命中/无障碍）。
//
// 从 CandidatePanel.swift 拆出（2026-11-06 架构拆分，纯移动、行为零改动）：
// NSView 子类本体 + VoiceOver 子元素 + 供 tools/panel_metrics.swift 导出的布局快照。
// 主题色/布局常量/齿轮参数见 CandidateTheme.swift；面板单例与对外 API 见
// CandidatePanel.swift；面板构造见 CandidatePanelWindow.swift。

import AppKit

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
    /// 页内预选序号（0 起，当前页切片内）。方向键移动、空格确认与高亮 pill
    /// 共用；每次 show（新输入/翻页/选词刷新）由 controller 重置为 0。
    var selectedIndex = 0
    /// 点击命中的候选回调（index 即数字序号-1，等于 daemon select 的候选索引）。
    var onSelect: ((Int) -> Void)?
    /// 点击右侧折叠区触发翻下一页。
    var onPageDown: (() -> Void)?
    /// 末页时折叠区箭头变 ⌃，点击触发翻上一页。
    var onPageUp: (() -> Void)?
    /// 点击设置齿轮。
    var onSettings: (() -> Void)?
    /// 右键候选「删除该词」回调：index 与 onSelect 同约定（当前页切片内序号）。
    var onDelete: ((Int) -> Void)?
    /// 空白区点击（未命中候选/翻页/齿轮）→ 收起候选窗。
    /// 2026-10-29「候选栏空白区点击不得静默吞掉」在 11-06 改 mouseup 时漏回；
    /// 这里恢复旧零干扰契约：点击被消费的那一下至少让面板消失，下一次点击落到宿主。
    var onDismiss: (() -> Void)?

    private let textFont = NSFont.systemFont(ofSize: Layout.fontSize)
    private let indexFont = NSFont.systemFont(ofSize: Layout.indexFontSize, weight: .medium)
    private let starFont = NSFont.systemFont(ofSize: Layout.starFontSize, weight: .medium)

    // 每项的命中区域（候选索引，0 起），draw 布局时更新
    private var hitAreas: [(rect: NSRect, index: Int)] = []
    // 鼠标 hover 目标（候选 index / -1 下一页 / -2 上一页 / -3 齿轮 / nil 空白）：
    // 仅用窗口内 NSTrackingArea 跟踪（无全局钩子），绘制淡色软底反馈。
    private var hoverIndex: Int?
    private var hoverTrackingArea: NSTrackingArea?
    private var contentHeight: CGFloat = 0
    // 布局缓存：layout() 时算一次，draw() 复用——此前 layout()（经
    // contentSize）与 draw() 各调一次 layoutRows()，每次按键对每个候选做
    // 多次 NSString 文本测量，纯属重复计算（2026-10-27 性能审查）。
    private var cachedRows: [Row] = []
    private var cachedLineH: CGFloat = 0
    // 首项超长候选的截断展示文本（索引 → 带省略号的文本）。布局时计算，
    // draw 复用；未截断的候选不在表中（用 items 原文）。与 Windows 壳
    // 「首项逐字截断 + …」策略对齐（2026-10-30 审计 A-P1-1）。
    private var displayTexts: [Int: String] = [:]
    // VoiceOver 子元素的强引用（accessibilityChildren 每次刷新重建）
    var axChildren: [CandidateAXItem] = []
    override var isFlipped: Bool { true }

    /// 已布局的候选数（方向键只在可见项内移动）。
    var itemCount: Int { items.count }
    var isLoadingPlaceholder: Bool { isLoading }

    /// 用组词状态刷新内容；返回内容尺寸（pt）。items 为空时返回 .zero。
    func layout(candidates: [Item], page: Int, pageCount: Int) -> NSSize {
        self.isLoading = false
        self.items = candidates
        self.page = page
        self.pageCount = pageCount
        // 预选序号钳制到本页可见候选（候选变少/被 maxRows 截断时防越界）。
        if items.isEmpty {
            selectedIndex = 0
        } else if selectedIndex >= items.count {
            selectedIndex = items.count - 1
        }
        displayTexts = [:] // 每次布局重算截断文本
        let (rows, lineH) = layoutRows()
        cachedRows = rows
        cachedLineH = lineH
        let size = contentSize(rows: rows, lineH: lineH)
        frame.size = size
        needsDisplay = true
        return size
    }

    /// 异步等待期间布局单行平静的 `"..."` 占位，可选沿用先前的宽度与高度（防止边界跳动）。
    func layoutLoading(preserveWidth: CGFloat, preserveHeight: CGFloat = 0) -> NSSize {
        self.isLoading = true
        self.items = []
        self.page = 0
        self.pageCount = 0
        self.selectedIndex = 0
        self.displayTexts = [:]
        self.cachedRows = []
        self.cachedLineH = Layout.textH + Layout.lineSpacing
        let dotsW = ceil(("..." as NSString).size(withAttributes: [.font: textFont]).width)
        let naturalW = ceil(Layout.padding + Layout.firstPadLeft + dotsW + Layout.singleRightReserve)
        let minW = Layout.padding + Layout.singleRightReserve + 40
        let width = min(ceil(max(max(naturalW, minW), preserveWidth)), Layout.maxWidth)
        let height = ceil(max(max(Layout.padding * 2 + Layout.textH, 20), preserveHeight))
        contentHeight = height
        let size = NSSize(width: width, height: height)
        frame.size = size
        needsDisplay = true
        return size
    }

    // MARK: 布局

    private struct Row {
        var frames: [(rect: NSRect, index: Int)] = []
        var width: CGFloat = 0
    }

    /// 计算一行内每项的布局；返回该行宽度与各行项 rect（左上角坐标系，pt）。
    private func layoutRows() -> (rows: [Row], lineHeight: CGFloat) {
        let textH = Layout.textH
        let lineH = textH + Layout.lineSpacing
        struct Piece {
            let indexText: String
            let text: String
            let fromUser: Bool
        }
        let pieces: [Piece] = items.enumerated().map {
            Piece(indexText: String($0.offset + 1), text: $0.element.text, fromUser: $0.element.fromUser)
        }
        var rows: [Row] = []
        var next = 0
        // 统一坐标契约（与 candidate_layout.hpp、Slint 预览完全同公式）：
        // box 只表示「键帽左缘 → 候选尾部」内容宽（不含 padX*2，消除旧算法首行第1→2项
        // 漏加 gap 紧贴、其余项间距漂移的问题）；首项内容左缘 = padding + firstPadLeft(10pt)
        // = 10pt（蓝胶囊左外扩 pillMargin=2pt 后恰在 8pt），其余行首也从 10pt 起排，
        // 相邻内容间距恒为 gap(14pt)，蓝胶囊与左右相邻内容的距离恒为 gap - pillMargin = 12pt。
        // 折行可用宽度统一按最宽控制区（multiRightReserve）预留，确保 3 行面板翻到任意页
        // 分页胶囊都不会压字。
        let maxRowRight = Layout.maxWidth - Layout.multiRightReserve
        var rowFrames: [(rect: NSRect, index: Int)] = []
        var rowW: CGFloat = 0  // 当前行已排内容（含行间 gap）的宽度
        var y: CGFloat = Layout.padding
        let contentOriginX = Layout.padding + Layout.pillMargin  // = 10pt

        func newRow() {
            rows.append(Row(frames: rowFrames, width: rowW))
            rowFrames = []
            rowW = 0
            y += lineH
        }

        while next < pieces.count, rows.count < Layout.maxRows {
            let p = pieces[next]
            let idxW = ceil((p.indexText as NSString).size(withAttributes: [.font: indexFont]).width)
            let chipW = idxW + Layout.chipPadX * 2
            let chipTextGap = max(3, idxW * 45 / 100)
            let markW: CGFloat = p.fromUser ? ceil(("*" as NSString).size(withAttributes: [.font: starFont]).width) + 2 : 0
            var textW = ceil((p.text as NSString).size(withAttributes: [.font: textFont]).width)
            var boxW = chipW + chipTextGap + textW + markW
            let availFirstW = maxRowRight - contentOriginX
            if rowFrames.isEmpty, boxW > availFirstW {
                let avail = availFirstW - chipW - chipTextGap - markW
                let ellipsis = "…"
                let ellipsisW = ceil((ellipsis as NSString).size(withAttributes: [.font: textFont]).width)
                var display = ellipsis
                if avail > ellipsisW {
                    var chars = Array(p.text)
                    while !chars.isEmpty {
                        let candidate = String(chars) + ellipsis
                        if ceil((candidate as NSString).size(withAttributes: [.font: textFont]).width) <= avail {
                            display = candidate
                            break
                        }
                        chars.removeLast()
                    }
                    if chars.isEmpty { display = ellipsis }
                } else {
                    display = ""
                }
                displayTexts[next] = display
                textW = ceil((display as NSString).size(withAttributes: [.font: textFont]).width)
                boxW = max(0, min(availFirstW, chipW + chipTextGap + textW + markW))
            }
            let add = (rowFrames.isEmpty ? 0 : Layout.gap) + boxW
            let rightAfter = contentOriginX + rowW + add
            if !rowFrames.isEmpty, rightAfter > maxRowRight {
                newRow()
                continue
            }
            let x = contentOriginX + (rowFrames.isEmpty ? 0 : rowW + Layout.gap)
            rowFrames.append((NSRect(x: x, y: y, width: boxW, height: textH), next))
            rowW = (x - contentOriginX) + boxW
            next += 1
        }
        if !rowFrames.isEmpty { newRow() }
        return (rows, lineH)
    }

    private func contentSize(rows: [Row], lineH: CGFloat) -> NSSize {
        // 右侧预留按当前页态取值：多页放横向分页胶囊+齿轮，单页只放齿轮。
        let reserve = pageCount > 1 ? Layout.multiRightReserve : Layout.singleRightReserve
        let minW = Layout.padding + Layout.singleRightReserve + 40
        var width: CGFloat = minW
        for row in rows {
            // 最右内容右缘 = padding + pillMargin + row.width（row.width 为含行间 gap 的
            // 内容总宽，右端不再多算一个末尾 gap）。
            let rightEdge = Layout.padding + Layout.pillMargin + row.width
            width = max(width, rightEdge + reserve)
        }
        contentHeight = Layout.padding * 2 + CGFloat(rows.count) * lineH - Layout.lineSpacing
        return NSSize(width: ceil(max(width, minW)), height: ceil(max(contentHeight, 20)))
    }

    // MARK: 绘制

    /// 用户主题优先：system 跟随系统 appearance，light/dark 强制对应配色。
    /// 每次 draw 直接读 UserDefaults（CandidateAppearance），无进程/文件 IO，
    /// 改主题后下一次绘制即生效，无需重启。
    private var isDark: Bool {
        CandidateAppearance.isDark(effectiveAppearance: effectiveAppearance)
    }

    override func draw(_ dirtyRect: NSRect) {
        let theme = CandidateTheme.theme(dark: isDark)
        let bounds = self.bounds
        let hoverBg = isDark ? NSColor(white: 1, alpha: 0.08)
                             : NSColor(srgbRed: 0.0, green: 0x66 / 255.0, blue: 0xEB / 255.0, alpha: 0.08)

        // 面板圆角底 + 1px 边
        let panelPath = NSBezierPath(roundedRect: bounds, xRadius: Layout.panelRadius, yRadius: Layout.panelRadius)
        theme.panelBg.setFill()
        panelPath.fill()
        theme.panelBorder.setStroke()
        panelPath.lineWidth = 1
        panelPath.stroke()

        // 复用 layout() 的布局缓存（draw 必然发生在 layout 之后）；
        // 防御性兜底：缓存为空但 items 非空时现算（不应发生）
        var rows = cachedRows
        let lineH = cachedLineH
        if rows.isEmpty, !items.isEmpty {
            let fresh = layoutRows()
            rows = fresh.rows
        }
        let idxAscent = indexFont.ascender
        let idxDescent = -indexFont.descender
        let idxH = ceil(idxAscent + idxDescent)
        let textH = Layout.textH
        let textLineH = ceil(textFont.ascender - textFont.descender)
        let panelR = Layout.panelRadius

        hitAreas = []
        if isLoading {
            // 平静的次要占位文字：无亮蓝胶囊、无键帽、无学习星标、不可点击。
            ("..." as NSString).draw(
                at: NSPoint(x: Layout.padding + Layout.firstPadLeft,
                            y: (bounds.height - textLineH) / 2),
                withAttributes: [.font: textFont, .foregroundColor: theme.pageColor]
            )
        }
        var y: CGFloat = Layout.padding
        for row in rows where !isLoading {
            var x = Layout.padding
            for frame in row.frames {
                let item = items[frame.index]
                // 预选判定用全局候选索引：行内枚举的 i 每行归零，会让每行
                // 首项都误画高亮胶囊（实机截图已复现）。高亮 pill 跟随页内
                // 预选项（此前固定画在第一项）。
                let p = frame.index == selectedIndex
                // 未选中候选 hover：极淡品牌蓝/白软底（8%），与选中蓝胶囊分层。
                if !p, let h = hoverIndex, h == frame.index {
                    let hoverBox = frame.rect.insetBy(dx: -Layout.pillMargin, dy: -Layout.pillMargin)
                    let hoverPath = NSBezierPath(roundedRect: hoverBox, xRadius: max(panelR - Layout.pillMargin, 4),
                                                 yRadius: max(panelR - Layout.pillMargin, 4))
                    hoverBg.setFill()
                    hoverPath.fill()
                }
                // 预选项：蓝色高亮胶囊（圆角承接面板圆角）
                if p {
                    let box = frame.rect.insetBy(dx: -Layout.pillMargin, dy: -Layout.pillMargin)
                    let leftR = max(panelR - Layout.pillMargin, 4)
                    let pillPath = NSBezierPath(roundedRect: box, xRadius: leftR, yRadius: leftR)
                    theme.highlightBg.setFill()
                    pillPath.fill()
                }

                // 键帽左缘与 frame.rect.minX 重合（布局与绘制共用同一坐标，切换预选零位移）。
                var curX = frame.rect.minX

                // 序号键帽：未选中为白/深蓝键帽 + 细描边；选中项在蓝胶囊内用
                // 不透明白键帽 + 品牌蓝数字（对比度 5.1:1，避免半透明白字发虚）。
                let idxText = String(frame.index + 1)
                let idxAttrs: [NSAttributedString.Key: Any] = [
                    .font: indexFont,
                    .foregroundColor: p ? theme.highlightBg : theme.chipDigit,
                ]
                let idxSize = (idxText as NSString).size(withAttributes: [.font: indexFont])
                let idxW = ceil(idxSize.width)
                let idxX = curX + Layout.chipPadX
                let chipTop = y + (textH - idxH) / 2 - Layout.chipPadY
                let chipRect = NSRect(x: curX, y: chipTop, width: idxW + Layout.chipPadX * 2, height: idxH + Layout.chipPadY * 2)
                let chipBg = p ? theme.highlightChipBg : theme.chipBg
                if p {
                    // 蓝胶囊内：不透明白键帽，无边框（与品牌蓝数字形成清晰反差）
                    let path = NSBezierPath(roundedRect: chipRect, xRadius: Layout.chipRadius, yRadius: Layout.chipRadius)
                    chipBg.setFill()
                    path.fill()
                } else {
                    let outer = NSBezierPath(roundedRect: chipRect, xRadius: Layout.chipRadius, yRadius: Layout.chipRadius)
                    theme.chipBorder.setFill()
                    outer.fill()
                    let inner = chipRect.insetBy(dx: 1, dy: 1)
                    if inner.width > 0, inner.height > 0 {
                        let innerR = max(Layout.chipRadius - 1, 1)
                        let path = NSBezierPath(roundedRect: inner, xRadius: innerR, yRadius: innerR)
                        theme.chipBg.setFill()
                        path.fill()
                    }
                }
                (idxText as NSString).draw(at: NSPoint(x: idxX, y: chipTop + Layout.chipPadY + (idxH - ceil(idxSize.height)) / 2), withAttributes: idxAttrs)
                curX = chipRect.maxX + max(3, idxW * 45 / 100)

                // 候选文本（超长首项用布局阶段算好的截断文本，见 displayTexts；
                // 未截断的候选直接用 items 原文，像素布局不变）
                let displayText = displayTexts[frame.index] ?? item.text
                let textAttrs: [NSAttributedString.Key: Any] = [
                    .font: textFont,
                    .foregroundColor: p ? theme.highlightText : theme.text,
                ]
                (displayText as NSString).draw(at: NSPoint(x: curX, y: y + (textH - textLineH) / 2), withAttributes: textAttrs)
                let textW = ceil((displayText as NSString).size(withAttributes: [.font: textFont]).width)
                curX += textW

                // 学习标记 *：11pt medium 上标（与 Windows D2D/GDI 同一几何：文字右缘起、
                // 行框顶 +1pt 的 13pt 高盒内垂直居中），不再用 15pt 正文脚标星。
                if item.fromUser {
                    let star = "*" as NSString
                    let starW = ceil(star.size(withAttributes: [.font: starFont]).width)
                    let starH = ceil(starFont.ascender - starFont.descender)
                    let starY = y + Layout.starTopOffset + max(0, (Layout.starBoxHeight - starH) / 2)
                    star.draw(at: NSPoint(x: curX, y: starY), withAttributes: [
                        .font: starFont,
                        // 选中项在蓝底上改用白色（绿色压蓝底对比不足）；未选中保持学习绿
                        .foregroundColor: p ? theme.highlightText : theme.userMark,
                    ])
                    curX += starW + 2
                }

                hitAreas.append((frame.rect, frame.index))
                x = frame.rect.maxX + Layout.gap
                _ = x
            }
            y += lineH
        }

        // 右侧控制区（与设置中心预览、Windows D2D/GDI 同一几何契约）：
        // 双滑杆设置图标固定在最右（gearBoxW=28）；多页时在齿轮左侧 10pt 放
        // 68×24pt 横向分页胶囊「‹ 3/12 ›」，胶囊左侧 10pt 处画细分割线。
        // 单页（pageCount<=1）与 loading 不画分页胶囊与「1/1」，只保留细分割线 + 设置图标。
        let width = bounds.width
        let gearSlotLeft = width - Layout.padding - SettingsGear.boxW
        let gearCenterX = gearSlotLeft + SettingsGear.boxW / 2
        let divH = Layout.textH * 55 / 100
        let hasPrev = page > 0
        let hasNext = page + 1 < pageCount
        theme.divider.setFill()

        if !isLoading, pageCount > 1 {
            let pagerLeft = gearSlotLeft - Layout.pagerSideGap - Layout.pagerCapW
            let dividerX = pagerLeft - Layout.pagerSideGap
            NSRect(x: dividerX, y: (bounds.height - divH) / 2, width: 1, height: divH).fill()

            let capRect = NSRect(x: pagerLeft, y: (bounds.height - Layout.pagerCapH) / 2,
                                 width: Layout.pagerCapW, height: Layout.pagerCapH)
            let capBg = isDark ? NSColor(srgbRed: 0x22 / 255.0, green: 0x33 / 255.0, blue: 0x53 / 255.0, alpha: 1)
                               : NSColor(srgbRed: 0xF1 / 255.0, green: 0xF5 / 255.0, blue: 0xFA / 255.0, alpha: 1)
            let capBorder = isDark ? NSColor(white: 1, alpha: 0x1A / 255.0) : NSColor(white: 0, alpha: 0x0F / 255.0)
            let capPath = NSBezierPath(roundedRect: capRect, xRadius: 8, yRadius: 8)
            capBg.setFill()
            capPath.fill()
            capBorder.setStroke()
            capPath.lineWidth = 1
            capPath.stroke()

            // 可用翻页方向 hover：对应半胶囊铺淡色软底（同 Windows D2D/GDI）。
            if hoverIndex == -2, hasPrev || hoverIndex == -1, hasNext {
                let halfW = capRect.width / 2
                let hoverHalf = NSRect(x: hoverIndex == -2 ? capRect.minX : capRect.midX,
                                       y: capRect.minY, width: halfW, height: capRect.height)
                    .insetBy(dx: 2, dy: 2)
                let hoverPath = NSBezierPath(roundedRect: hoverHalf, xRadius: 6, yRadius: 6)
                hoverBg.setFill()
                hoverPath.fill()
            }

            let capMidY = capRect.midY
            let dimColor = theme.chevron.withAlphaComponent(0.25)
            drawHorizontalChevron(x: capRect.minX + 13, y: capMidY, arm: 3,
                                  dirRight: false, color: hasPrev ? theme.chevron : dimColor)
            drawHorizontalChevron(x: capRect.maxX - 13, y: capMidY, arm: 3,
                                  dirRight: true, color: hasNext ? theme.chevron : dimColor)

            let pageText = "\(page + 1)/\(pageCount)" as NSString
            let pageAttrs: [NSAttributedString.Key: Any] = [
                .font: NSFont.monospacedDigitSystemFont(ofSize: 10.5, weight: .semibold),
                .foregroundColor: theme.text,
            ]
            let pageSize = pageText.size(withAttributes: pageAttrs)
            pageText.draw(
                at: NSPoint(x: capRect.midX - ceil(pageSize.width) / 2,
                            y: capMidY - ceil(pageSize.height) / 2),
                withAttributes: pageAttrs)

            if hasPrev {
                hitAreas.append((NSRect(x: capRect.minX, y: capRect.minY, width: capRect.width / 2, height: capRect.height), -2))
            }
            if hasNext {
                hitAreas.append((NSRect(x: capRect.midX, y: capRect.minY, width: capRect.width / 2, height: capRect.height), -1))
            }
        } else {
            let dividerX = gearSlotLeft - Layout.pagerSideGap
            NSRect(x: dividerX, y: (bounds.height - divH) / 2, width: 1, height: divH).fill()
        }

        // 设置入口：双滑杆矢量，始终钉在最右（gearBoxW 槽位内居中）。
        // 设置图标位于分页胶囊右侧，hitArea -3 由 mouseDown 记录、mouseUp 仍在设置区才转发 onSettings。
        let gearRect = NSRect(x: gearSlotLeft, y: 0, width: SettingsGear.boxW, height: bounds.height)
        if hoverIndex == -3 {
            let hoverRect = NSRect(x: gearSlotLeft + 2, y: 6,
                                   width: SettingsGear.boxW - 4, height: bounds.height - 12)
            let hoverPath = NSBezierPath(roundedRect: hoverRect, xRadius: 6, yRadius: 6)
            hoverBg.setFill()
            hoverPath.fill()
        }
        drawGear(center: NSPoint(x: gearCenterX, y: bounds.height / 2),
                 color: theme.pageColor)
        hitAreas.append((gearRect, -3))
    }

    /// 设置图标（矢量手绘）：双滑杆（两条圆头横轨 + 两个空心旋钮），约 12×10.6pt。
    /// 旧版「圆环 + 8 齿辐条」在 14pt 下像太阳/亮度符号，2026-12 视觉复审改为
    /// 滑杆设置图标；SF Symbol 模板图在离屏/PDF 着色不可靠，继续手绘矢量。
    private func drawGear(center: NSPoint, color: NSColor) {
        let lw: CGFloat = 1.6
        let halfW: CGFloat = 6.0
        let railY: CGFloat = 3.0
        let knobR: CGFloat = 2.2
        let knobShift: CGFloat = 1.5
        color.setStroke()
        let rails = NSBezierPath()
        rails.lineWidth = lw
        rails.lineCapStyle = .round
        // 上轨（滑钮在右）与下轨（滑钮在左）在滑钮两侧断开，空心圆环不压线。
        rails.move(to: NSPoint(x: center.x - halfW, y: center.y - railY))
        rails.line(to: NSPoint(x: center.x + knobShift - knobR, y: center.y - railY))
        rails.move(to: NSPoint(x: center.x + knobShift + knobR, y: center.y - railY))
        rails.line(to: NSPoint(x: center.x + halfW, y: center.y - railY))
        rails.move(to: NSPoint(x: center.x - halfW, y: center.y + railY))
        rails.line(to: NSPoint(x: center.x - knobShift - knobR, y: center.y + railY))
        rails.move(to: NSPoint(x: center.x - knobShift + knobR, y: center.y + railY))
        rails.line(to: NSPoint(x: center.x + halfW, y: center.y + railY))
        rails.stroke()
        let knobYs: [CGFloat] = [center.y - railY, center.y + railY]
        for i in 0..<2 {
            let cy = knobYs[i]
            let cx = i == 0 ? center.x + knobShift : center.x - knobShift
            let ring = NSBezierPath(
                ovalIn: NSRect(x: cx - knobR, y: cy - knobR, width: knobR * 2, height: knobR * 2))
            ring.lineWidth = lw
            ring.stroke()
        }
    }

    /// 横向分页指示箭头：dirRight=true 画 ›（下一页），false 画 ‹（上一页）。
    private func drawHorizontalChevron(x: CGFloat, y: CGFloat, arm: CGFloat, dirRight: Bool, color: NSColor) {
        let path = NSBezierPath()
        let d = arm * 0.72
        if dirRight {
            path.move(to: NSPoint(x: x - d, y: y - arm))
            path.line(to: NSPoint(x: x + d, y: y))
            path.line(to: NSPoint(x: x - d, y: y + arm))
        } else {
            path.move(to: NSPoint(x: x + d, y: y - arm))
            path.line(to: NSPoint(x: x - d, y: y))
            path.line(to: NSPoint(x: x + d, y: y + arm))
        }
        path.lineWidth = 1.5
        path.lineCapStyle = .round
        path.lineJoinStyle = .round
        color.setStroke()
        path.stroke()
    }

    // MARK: 鼠标 hover（窗口内 NSTrackingArea，无全局钩子）

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let hoverTrackingArea { removeTrackingArea(hoverTrackingArea) }
        let area = NSTrackingArea(
            rect: .zero,
            options: [.mouseMoved, .mouseEnteredAndExited, .activeAlways, .inVisibleRect],
            owner: self,
            userInfo: nil
        )
        addTrackingArea(area)
        hoverTrackingArea = area
    }

    /// 当前鼠标位置命中的可交互目标（不可用翻页方向不 hover）。
    private func hoverTarget(at point: NSPoint) -> Int? {
        for (rect, index) in hitAreas where rect.contains(point) {
            if index == -1, page + 1 >= pageCount { return nil }
            if index == -2, page <= 0 { return nil }
            return index
        }
        return nil
    }

    override func mouseMoved(with event: NSEvent) {
        let point = convert(event.locationInWindow, from: nil)
        let target = hoverTarget(at: point)
        if target != hoverIndex {
            hoverIndex = target
            needsDisplay = true
        }
        (target != nil ? NSCursor.pointingHand : NSCursor.arrow).set()
    }

    override func mouseExited(with event: NSEvent) {
        if hoverIndex != nil {
            hoverIndex = nil
            needsDisplay = true
        }
        NSCursor.arrow.set()
    }

    // MARK: 鼠标点选（原生方案红利：贴图版 ignoresMouseEvents 无法实现）

    // 非 key 窗口的首击默认只用于激活窗口、不投递 mouseDown，会导致
    // 「第一次点候选词没反应，要点第二次」。候选窗永不成为 key 窗口
    // （nonactivatingPanel），因此必须显式接受首次点击。齿轮改成 mouseUp
    // 触发后仍依赖这条：首击若只用于激活窗口，mouseDown/mouseUp 都不会送到
    // 视图，也就不会误开设置窗。
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    // 鼠标左键按下命中的控制区（齿轮 -3 / 翻页 -1,-2 / 候选 >=0）。
    // 2026-11-06 用户要求「鼠标用抬起触发才正常，按下触发太奇怪」：按下只记录，
    // 抬起点仍在同一命中区才执行；按下后拖走再松开不触发。齿轮单独保留
    // settingsPressed 标记（checkuiparity 契约）。
    private var pressedIndex: Int?
    private var settingsPressed = false

    override func mouseDown(with event: NSEvent) {
        let point = convert(event.locationInWindow, from: nil)
        // 任何一次新的按下都先清掉上一次未完成的状态：mouseUp 可能因为面板被
        // 收起/切换而丢失，残留状态会让下一次抬起误触发。
        settingsPressed = false
        pressedIndex = nil
        for (rect, index) in hitAreas where rect.contains(point) {
            if index == -3 {
                settingsPressed = true
            } else {
                pressedIndex = index
            }
            return
        }
    }

    /// 左键抬起：按下与抬起都落在同一命中区才执行（候选上屏 / 翻页 / 打开设置）。
    /// 按下后拖走再松开不触发（2026-11-06 用户要求：鼠标抬起触发才是常规语义）。
    override func mouseUp(with event: NSEvent) {
        let point = convert(event.locationInWindow, from: nil)
        let wasSettings = settingsPressed
        let wasIndex = pressedIndex
        settingsPressed = false
        pressedIndex = nil
        if wasSettings {
            guard hitAreas.contains(where: { $0.index == -3 && $0.rect.contains(point) })
            else { return }
            onSettings?()
            return
        }
        guard let index = wasIndex,
              hitAreas.contains(where: { $0.index == index && $0.rect.contains(point) })
        else {
            // 按在候选/齿轮/翻页上但抬起时已移出：不执行动作即可；
            // 若按下本就在空白区，则收起候选窗，避免静默吞掉这次点击。
            // loading 占位（isLoading=true）同样收起：占位不是可点击内容，
            // 把点击吞掉会让用户觉得输入法卡死（2026-11-30 体验审查）。
            if wasIndex == nil, !wasSettings { onDismiss?() }
            return
        }
        switch index {
        case -1: onPageDown?()
        case -2: onPageUp?()
        default: onSelect?(index)
        }
    }

    // MARK: 右键删除学习记录

    // 右键走 AppKit 的上下文菜单通道：默认 rightMouseDown 只调用 menu(for:)
    // 并弹出返回的菜单，**不会**触发 mouseDown/onSelect——右键绝不上屏；
    // 菜单弹出也不改变面板的 key 状态（nonactivatingPanel + acceptsFirstMouse），
    // 不抢宿主应用焦点。命中区用 draw 时记录的 hitAreas（负 index 是翻页/齿轮
    // 等控制区，右键不提供删除菜单）。
    override func menu(for event: NSEvent) -> NSMenu? {
        let point = convert(event.locationInWindow, from: nil)
        guard let hit = hitAreas.first(where: { $0.rect.contains(point) && $0.index >= 0 })
        else { return nil }
        let menu = NSMenu(title: "")
        // 菜单项始终可用：该候选是否有学习记录由 daemon 判定，壳拿到
        // deleted=false 后 toast 说明（不静默失败）。
        menu.autoenablesItems = false
        let item = NSMenuItem(
            title: "删除该词",
            action: #selector(deleteCandidateMenuItem(_:)),
            keyEquivalent: ""
        )
        item.target = self
        item.representedObject = hit.index
        menu.addItem(item)
        return menu
    }

    @objc private func deleteCandidateMenuItem(_ sender: NSMenuItem) {
        guard let index = sender.representedObject as? Int else { return }
        onDelete?(index)
    }

    // MARK: 无障碍（贴图方案无法提供，本次回归）

    // 系统外观切换（浅色 ⇄ 深色）时重绘。面板在 draw 里读 effectiveAppearance
    // 取配色，但若面板正开着而用户切换了外观，视图不会自动重绘——候选窗会
    // 保持旧配色直到下次输入（2026-10-26 审查发现）。
    override func viewDidChangeEffectiveAppearance() {
        super.viewDidChangeEffectiveAppearance()
        needsDisplay = true
    }


    override func isAccessibilityElement() -> Bool { true }
    override func accessibilityRole() -> NSAccessibility.Role? { .list }
    override func accessibilityLabel() -> String? { "输入法候选词" }
    override func accessibilityValue() -> Any? {
        let list = items.enumerated().map { "\($0.offset + 1) \($0.element.text)" }.joined(separator: "，")
        return list.isEmpty ? nil : list
    }
}

// MARK: - 双端视觉一致性（供 tools/panel_metrics.swift 导出）

extension CandidatePanelView {
    /// LayoutSnapshot 把布局常量导出给 panel_metrics 工具，与
    /// Go 侧 skin/skin.go 的 Skin 参数做机器比对。
    /// 这些值与 Go 端必须一致，由 tests/visual-parity.sh 断言。
    struct LayoutSnapshot {
        let fontSize: Double
        let padding: Double
        let lineSpacing: Double
        let maxWidth: Double
        let panelRadius: Double
        let textH: Double
        // 2026-10-30 审计 G8：以下参数此前没有任何机器断言，改动只靠肉眼。
        // 全部导出给 panel_metrics，由 visual-parity.sh C 段对照文档期望值锁定
        //（macOS 是视觉参考，这些常量被误改会直接改变三端对齐基准）。
        let indexFontSize: Double
        let firstPadLeft: Double
        let itemPadX: Double
        let gap: Double
        let chipPadX: Double
        let chipPadY: Double
        let chipRadius: Double
        let pagerCapW: Double
        let pagerCapH: Double
        let pagerSideGap: Double
        let gearBoxW: Double
        let pillMargin: Double
        let maxRows: Int
        /// 学习星标字号（四端统一 11pt medium 上标）。
        let starFontSize: Double
        /// 最小窗宽：与 contentSize() 的 minW 同公式。
        let minWidth: Double

        static var current: LayoutSnapshot {
            LayoutSnapshot(
                fontSize: Layout.fontSize,
                padding: Layout.padding,
                lineSpacing: Layout.lineSpacing,
                maxWidth: Layout.maxWidth,
                panelRadius: Layout.panelRadius,
                textH: Layout.textH,
                indexFontSize: Layout.indexFontSize,
                firstPadLeft: Layout.firstPadLeft,
                itemPadX: Layout.itemPadX,
                gap: Layout.gap,
                chipPadX: Layout.chipPadX,
                chipPadY: Layout.chipPadY,
                chipRadius: Layout.chipRadius,
                pagerCapW: Layout.pagerCapW,
                pagerCapH: Layout.pagerCapH,
                pagerSideGap: Layout.pagerSideGap,
                gearBoxW: SettingsGear.boxW,
                pillMargin: Layout.pillMargin,
                maxRows: Layout.maxRows,
                starFontSize: Layout.starFontSize,
                minWidth: Layout.padding + Layout.singleRightReserve + 40
            )
        }
    }
}

// MARK: - VoiceOver 候选子元素

// 此前面板只能被 VoiceOver 整串朗读，无法逐项浏览/上屏（2026-10-27 审查）。
// 官方模式：NSAccessibilityElement 子类作为虚拟子元素暴露给辅助功能树，
// 每个候选一项——VoiceOver 光标可逐项停留朗读，AXPress（VO+空格）直接
// 走与鼠标点击相同的 onSelect 回调上屏，不依赖面板成为 key 窗口。

final class CandidateAXItem: NSAccessibilityElement {
    private let index: Int
    private weak var owner: CandidatePanelView?

    init(index: Int, owner: CandidatePanelView) {
        self.index = index
        self.owner = owner
        super.init()
    }

    @available(*, unavailable)
    required init(coder: NSCoder) {
        fatalError("unsupported")
    }

    private var itemText: String {
        guard let owner, index < owner.axItemTexts.count else { return "" }
        return owner.axItemTexts[index]
    }

    override func isAccessibilityElement() -> Bool { true }
    override func accessibilityRole() -> NSAccessibility.Role? { .button }
    override func accessibilityLabel() -> String? {
        "候选 \(index + 1)，\(itemText)"
    }
    override func accessibilityValue() -> Any? { itemText }

    /// 元素在屏幕上的 frame（hitAreas 存的是视图坐标）。
    override func accessibilityFrame() -> NSRect {
        guard let owner else { return .zero }
        return owner.axItemFrame(at: index)
    }

    /// VO+空格（AXPress）上屏：与鼠标点击同一条 onSelect 回调。
    override func accessibilityPerformPress() -> Bool {
        guard let owner else { return false }
        owner.axPressItem(at: index)
        return true
    }
}

extension CandidatePanelView {
    static let axMaxItems = 12

    /// 当前候选的文本快照（供 AX 子元素在 owner 释放前读取）。
    var axItemTexts: [String] {
        items.map(\.text)
    }

    /// AX 子元素的屏幕 frame（extension 内访问 private hitAreas）。
    func axItemFrame(at index: Int) -> NSRect {
        // 候选被 maxRows 截断时画出的行数少于 items.count：多出来的索引会落到
        // hitAreas 里翻页/齿轮那几项上（hitAreas[index].index != index），必须拒绝。
        guard index < hitAreas.count, hitAreas[index].index == index, let window else { return .zero }
        let windowRect = convert(hitAreas[index].rect, to: nil)
        return window.convertToScreen(windowRect)
    }

    /// AX 子元素的弱引用入口：AXPress 直接走与鼠标点击一致的回调。
    func axPressItem(at index: Int) {
        // 只接受真正的候选行：被截断的行没有 hitArea，索引若落到翻页/齿轮区会误触发。
        guard index < hitAreas.count, hitAreas[index].index == index else { return }
        let hit = hitAreas[index].index
        switch hit {
        case -1: onPageDown?()
        case -2: onPageUp?()
        default: onSelect?(hit)
        }
    }

    /// 逐项暴露候选给 VoiceOver（面板级 accessibilityValue 的整串朗读保留）。
    override func accessibilityChildren() -> [Any]? {
        guard !items.isEmpty else { return nil }
        let count = min(items.count, Self.axMaxItems)
        let children = (0..<count).map { CandidateAXItem(index: $0, owner: self) }
        // AX 子元素是弱引用 owner 的临时对象，必须由视图持有强引用
        axChildren = children
        return children
    }
}
