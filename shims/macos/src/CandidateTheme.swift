// CandidateTheme.swift：候选窗主题色 / 排版几何常量 / 设置齿轮参数。
//
// 从 CandidatePanel.swift 拆出（2026-11-06 架构拆分，纯移动、行为零改动）。
// 色值与几何是 macOS 视觉参考基准，改动必须同步 tests/visual-parity.sh、
// tools/checkuiparity 与 docs/ui-parity.md（另见 CandidatePanel.swift 头部的
// 原生自绘架构决策）。

import AppKit

// 用户外观主题（system/light/dark）在候选窗热路径的解析：直接读 UserDefaults
// 的 ChaosetTheme（与 Go internal/settings.theme 同键同语义），system 跟随传入的
// effectiveAppearance。放在本文件（而非 CandidateSettings）是为了让
// visual-parity.sh 只编译 CandidateTheme+CandidatePanelView 时也能解析，不依赖
// 设置窗代码。每次 draw 读取，统一设置中心改主题后下一次绘制即生效，无进程/文件 IO。
enum CandidateAppearance {
    static func isDark(effectiveAppearance: NSAppearance?) -> Bool {
        let raw = UserDefaults.standard.string(forKey: "ChaosetTheme")?
            .trimmingCharacters(in: .whitespacesAndNewlines).lowercased() ?? "system"
        switch raw {
        case "light": return false
        case "dark": return true
        default:
            return effectiveAppearance?.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua
        }
    }
}

// MARK: - 主题色（2026-12 视觉升级：浅色=白玻璃卡片，深色=深海军蓝家族）

// internal（非 private）：tools/panel_metrics.swift 需要导出 13 个色值，
// 与 tests/visual-parity.sh 的内联期望值做浅/深两套逐色比对（D 段）。
//
// 设计要点（与设置中心同一套蓝白语言）：
//   - 浅色 panelBg = 设置中心 cardBg 白 #FFFFFF（alpha FA），描边黑 alpha 1A；
//   - 深色 panelBg = 设置中心 cardBg 深海军蓝 #1A2740（alpha F5），chipBg=controlBg；
//   - highlightBg 两版统一为品牌蓝 #0066EB（白字对比度 5.1:1，候选选中更清晰）；
//   - 选中态键帽为不透明白键帽 + 品牌蓝序号（highlightChipBg 白、序号用 highlightBg），
//     白底蓝字在任何背景上都清晰，不再用低对比的半透明白键帽 + 白字；
//   - 页码文字 pageColor 加深到可读（浅 #6C6C6F / 深 #93A9C7），翻页箭头 chevron
//     保持次级但达到控件 3:1 对比；齿轮改用 pageColor，视觉上退到控制区；
//   - 精致键帽：浅色键帽底 #F2F5FA（清透冷白键帽，与纯白面板拉开层次）、描边黑 alpha 2E、
//     数字 #3A4A63 比正文柔和一档；深色键帽 #223353、描边白 alpha 38、数字 #B6C7E2。
//   - 学习标记为中文字体旁的 11pt medium 上标星（浅色可访问绿 #248A3D / 深色 #30D158），
//     选中项内改用 highlightText（白）避免绿字压在蓝底上看不清，与 Windows D2D/GDI、
//     Slint 预览同几何（四端统一）。
struct CandidateTheme {
    let panelBg: NSColor
    let panelBorder: NSColor
    let text: NSColor
    let highlightBg: NSColor
    let highlightText: NSColor
    let chipBg: NSColor
    let chipBorder: NSColor
    let chipDigit: NSColor
    let highlightChipBg: NSColor
    let pageColor: NSColor
    let userMark: NSColor
    let divider: NSColor
    let chevron: NSColor

    static func theme(dark: Bool) -> CandidateTheme {
        if dark {
            return CandidateTheme(
                panelBg: NSColor(srgbRed: 0x1A / 255.0, green: 0x27 / 255.0, blue: 0x40 / 255.0, alpha: 0xF5 / 255.0),
                panelBorder: NSColor(white: 1, alpha: 0x24 / 255.0),
                text: NSColor(srgbRed: 0xF2 / 255.0, green: 0xF6 / 255.0, blue: 0xFC / 255.0, alpha: 1),
                highlightBg: NSColor(srgbRed: 0x00 / 255.0, green: 0x66 / 255.0, blue: 0xEB / 255.0, alpha: 1),
                highlightText: .white,
                chipBg: NSColor(srgbRed: 0x22 / 255.0, green: 0x33 / 255.0, blue: 0x53 / 255.0, alpha: 1),
                chipBorder: NSColor(white: 1, alpha: 0x38 / 255.0),
                chipDigit: NSColor(srgbRed: 0xB6 / 255.0, green: 0xC7 / 255.0, blue: 0xE2 / 255.0, alpha: 1),
                highlightChipBg: .white,
                pageColor: NSColor(srgbRed: 0x9A / 255.0, green: 0xB0 / 255.0, blue: 0xCE / 255.0, alpha: 0xF0 / 255.0),
                userMark: NSColor(srgbRed: 0x30 / 255.0, green: 0xD1 / 255.0, blue: 0x58 / 255.0, alpha: 1),
                divider: NSColor(white: 1, alpha: 0x1E / 255.0),
                chevron: NSColor(srgbRed: 0x8E / 255.0, green: 0xA2 / 255.0, blue: 0xC0 / 255.0, alpha: 0xD0 / 255.0)
            )
        }
        return CandidateTheme(
            panelBg: NSColor(srgbRed: 1, green: 1, blue: 1, alpha: 0xFA / 255.0),
            panelBorder: NSColor(white: 0, alpha: 0x1A / 255.0),
            text: NSColor(srgbRed: 0x1D / 255.0, green: 0x1D / 255.0, blue: 0x1F / 255.0, alpha: 1),
            highlightBg: NSColor(srgbRed: 0x00 / 255.0, green: 0x66 / 255.0, blue: 0xEB / 255.0, alpha: 1),
            highlightText: .white,
            chipBg: NSColor(srgbRed: 0xF2 / 255.0, green: 0xF5 / 255.0, blue: 0xFA / 255.0, alpha: 1),
            chipBorder: NSColor(white: 0, alpha: 0x2E / 255.0),
            chipDigit: NSColor(srgbRed: 0x3A / 255.0, green: 0x4A / 255.0, blue: 0x63 / 255.0, alpha: 1),
            highlightChipBg: .white,
            pageColor: NSColor(srgbRed: 0x63 / 255.0, green: 0x63 / 255.0, blue: 0x66 / 255.0, alpha: 0xF0 / 255.0),
            userMark: NSColor(srgbRed: 0x24 / 255.0, green: 0x8A / 255.0, blue: 0x3D / 255.0, alpha: 1),
            divider: NSColor(white: 0, alpha: 0x12 / 255.0),
            chevron: NSColor(srgbRed: 0x7C / 255.0, green: 0x7C / 255.0, blue: 0x82 / 255.0, alpha: 0xF0 / 255.0)
        )
    }
}

// MARK: - 布局几何常量
//
// Layout 仍是 CandidatePanelView 的嵌套类型（引用处无需改写，见下方 extension），
// 与主题色同文件；tools/panel_metrics.swift 会读取这些常量做机器比对。
extension CandidatePanelView {
    enum Layout {
        static let fontSize: CGFloat = 15
        static let indexFontSize: CGFloat = 11      // 键帽序号：比正文小、中等字重更精致（整数 pt：Windows MulDiv 取整一致）
        static let padding: CGFloat = 8
        // 首项内容左缘 = padding + pillMargin（=10pt），使蓝胶囊左缘恰好落在 padding(8pt)。
        static let firstPadLeft: CGFloat = 10
        static let itemPadX: CGFloat = 0
        // 相邻候选项「纯内容」间距（14pt）：蓝胶囊左右外扩 pillMargin(2pt) 后，
        // 高亮胶囊与相邻项内容的距离恒为 gap - pillMargin = 12pt，左右对称。
        static let gap: CGFloat = 14
        static let lineSpacing: CGFloat = 4
        static let maxWidth: CGFloat = 720
        static let maxRows = 3
        // 行高用 CJK 安全值：NSFont 的 ascender/descender 是西文 metrics，不含
        // 中文字形的上下延展，按它算的面板高度会把第二行文字下半裁掉。
        static let textH: CGFloat = ceil(fontSize * 1.4)
        // 横向分页胶囊与右侧控制区几何（与 Windows layoutAndPosition 同名常量一致）：
        // 分页胶囊在左（‹ 3/12 ›），双滑杆设置图标固定在最右；单页只留设置图标。
        static let pagerCapW: CGFloat = 68
        static let pagerCapH: CGFloat = 24
        static let pagerSideGap: CGFloat = 10
        // 右侧从最后一项内容右缘到面板右缘的总预留（含分割线、胶囊、齿轮与内边距）。
        static let multiRightReserve: CGFloat = 134
        static let singleRightReserve: CGFloat = 56
        static let chipPadX: CGFloat = 4
        static let chipPadY: CGFloat = 2
        static let chipRadius: CGFloat = 4
        static let panelRadius: CGFloat = 10
        static let pillMargin: CGFloat = 2
        // 学习星标：11pt medium 上标（与 Windows D2D/GDI、Slint 预览统一；
        // 放在文字行框顶部偏移 1pt 的 13pt 高盒内垂直居中，不再用 15pt 正文脚标星）。
        static let starFontSize: CGFloat = 11
        static let starMarkGap: CGFloat = 1
        static let starTopOffset: CGFloat = 1
        static let starBoxHeight: CGFloat = 13
    }
}

// 齿轮区宽度（pt，钉在面板最右侧、分页胶囊左侧 10pt 处）：
// 齿轮矢量宽 12pt + 两侧留白 = 28pt（与 Windows candidate_window.cpp 的 pt(28) 对应）。
enum SettingsGear {
    static let boxW: CGFloat = 28
}
