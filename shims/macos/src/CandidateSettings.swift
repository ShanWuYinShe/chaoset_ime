// CandidateSettings.swift：候选窗热路径的本地设置模型（联想开关）。
//
// 从 CandidatePanel.swift 拆出（2026-11-06 架构拆分，纯移动、行为零改动）。
// 持久化仍是 macOS 本机 UserDefaults（与 Windows 注册表 / Linux config.json 同语义）。
//
// 2026-11-21：原生 AppKit 设置窗删除，设置入口只剩 Slint 统一设置中心
// （shims/settings，经随包 chaosetctl 读写）。本文件随之裁掉仅设置窗渲染/持久化
// 使用的模糊音、双拼方案、中英作用域、外观主题枚举——那些设置项统一由设置中心
// 写入同一批 UserDefaults 键，读取方是 daemon（输入行为，见
// crates/chaosetd/src/input_settings.rs）与候选窗热路径（外观主题见
// CandidateTheme.swift 的 CandidateAppearance）；壳内不再重复维护设置窗 schema。

import Foundation

// MARK: - 设置开关（词组联想）

// 联想开关的持久化与读取。macOS 用 UserDefaults（齿轮 → 统一设置中心切换；
// 候选窗热路径每次取开关值时直接读，改完下一次进入联想即生效，未配置 = 开启）。
enum AssociateSetting {
    static let key = "AssociateEnabled"

    static var enabled: Bool {
        get { UserDefaults.standard.object(forKey: key) as? Bool ?? true }
        set { UserDefaults.standard.set(newValue, forKey: key) }
    }

    static func toggle() {
        enabled = !enabled
    }
}

// MARK: - 中英状态（作用域与持久化）

// 设置中心写入的中英状态作用域（docs/ui-parity.md「中英状态作用域」）。
// 读取口径必须与设置中心/daemon 一致：只有 `system`（全局共享，默认）与
// `process`（每应用独立）两档；旧三档值 `window` 归一化为 process，未知 → system。
enum ModeScopeSetting {
    static let key = "ChaosetModeScope"

    enum Scope: String {
        case system
        case process
    }

    static var current: Scope {
        guard let raw = UserDefaults.standard.string(forKey: key)?.lowercased() else {
            return .system
        }
        switch raw {
        case "process", "window": return .process
        default: return .system
        }
    }
}

// 中英状态存储：`system` = 所有应用共享一份状态；`process` = 每个宿主应用各自
// 记住自己的状态（同一应用多个输入框共用）。状态持久化在 UserDefaults 里，
// 输入法进程重启后保持；键与设置中心共享（ChaosetModeScope 决定读写哪一份）。
// 以前 `enMode` 是每个 controller 的实例变量：切应用/换输入框就回中文，
// 设置中心的「中英状态作用域」完全没生效（2026-11-30 审查）。
enum ModeState {
    static let systemKey = "ChaosetEnglishMode"
    static let processKey = "ChaosetProcessEnglishMode"

    private static func slot(_ bundleId: String?) -> String {
        bundleId ?? "unknown"
    }

    static func english(bundleId: String?) -> Bool {
        switch ModeScopeSetting.current {
        case .system:
            return UserDefaults.standard.bool(forKey: systemKey)
        case .process:
            let map = UserDefaults.standard.dictionary(forKey: processKey) ?? [:]
            return (map[slot(bundleId)] as? Bool) ?? false
        }
    }

    static func setEnglish(_ value: Bool, bundleId: String?) {
        switch ModeScopeSetting.current {
        case .system:
            UserDefaults.standard.set(value, forKey: systemKey)
        case .process:
            var map = UserDefaults.standard.dictionary(forKey: processKey) ?? [:]
            map[slot(bundleId)] = value
            UserDefaults.standard.set(map, forKey: processKey)
        }
    }

    /// 翻转并返回新状态（Shift 空按的唯一入口）。
    static func toggle(bundleId: String?) -> Bool {
        let next = !english(bundleId: bundleId)
        setEnglish(next, bundleId: bundleId)
        return next
    }
}

// MARK: - 全/半角标点（壳本地持久化）

// 全/半角标点开关由壳本地持有并随 punct 请求下发；状态持久化到 UserDefaults，
// 切应用/重启输入法不再回全角（2026-11-30 体验审查）。候选窗 toast 用同一值。
enum PunctWidthSetting {
    static let key = "ChaosetHalfWidthPunct"

    static var halfWidth: Bool {
        get { UserDefaults.standard.bool(forKey: key) }
        set { UserDefaults.standard.set(newValue, forKey: key) }
    }
}
