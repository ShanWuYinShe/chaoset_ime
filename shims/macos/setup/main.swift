import AppKit
import Carbon
import Foundation
import UniformTypeIdentifiers

// ChaosetSetup —— Chaoset 输入法的图形化安装 / 词库导入工具。
// 目标：不用命令行的用户也能完成「安装/更新 → 导入词库 → 看状态 → 按提示注销重登」。
//
// 启动方式：
//   直接双击 = 图形界面
//   ChaosetSetup --import = 图形界面并在窗口就绪后直接弹导入面板
//     （给命令行/脚本用；macOS 统一设置中心的「导入词库…」直接调 chaosetctl
//      import，不再经本 app）
//   ChaosetSetup --selftest <supportDir> [词库文件...]  = 无界面自检（会话内验证用）
//
// 本 app 随包携带完整的 ChaosetIME.app（daemon / 导入工具 / 种子词库都在其
// Contents/Resources 内）；安装时只把这一个 app 装入 ~/Library/Input Methods，
// 不把运行组件散落到 Application Support。安装器自身也会装到 ~/Applications，
// 供用户随时双击打开（安装/更新、导入词库、状态自检、卸载）。

let imeTargetBundleName = "ChaosetIME.app"
let imeResourceBundleName = "ChaosetIME.embedded"
let sourceID = "ime.chaoset.inputmethod.ChaosetIME"
let modeID = "ime.chaoset.inputmethod.ChaosetIME.Pinyin"

func res(_ name: String) -> String { (Bundle.main.resourcePath ?? ".") + "/" + name }
func supportDir() -> String { NSHomeDirectory() + "/Library/Application Support/chaoset" }
/// 读取已安装 app 的 Info.plist 值。
/// 不能再用 `Bundle(url:)`：Foundation 会按路径缓存 bundle，升级覆盖同路径 app 后，
/// 状态页仍读到旧版本（用户会误以为更新失败）。直接解析 plist，保证刷新即最新。
func installedInfoValue(_ key: String) -> String? {
    let plist = imeAppPath() + "/Contents/Info.plist"
    guard let dict = NSDictionary(contentsOfFile: plist) as? [String: Any] else { return nil }
    return dict[key] as? String
}

func appVersion() -> String {
    (Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String) ?? "dev"
}
func inputMethodsDir() -> String { NSHomeDirectory() + "/Library/Input Methods" }
func imeAppPath() -> String { inputMethodsDir() + "/" + imeTargetBundleName }
func embeddedAppPath() -> String { res(imeResourceBundleName) }
/// 安装器随包的输入法 app 内资源（未安装时用于导入/自检）。
func embeddedResource(_ name: String) -> String {
    embeddedAppPath() + "/Contents/Resources/" + name
}
/// 已安装输入法 app 内资源（运行时 daemon 从这里启动）。
func installedResource(_ name: String) -> String {
    imeAppPath() + "/Contents/Resources/" + name
}
func socketPath() -> String { supportDir() + "/chaoset.sock" }
func stamp() -> String {
    let f = DateFormatter()
    f.dateFormat = "yyyyMMdd-HHmmss"
    return f.string(from: Date())
}

// ---- 子进程 ----
@discardableResult
func runTool(_ path: String, _ args: [String]) -> (status: Int32, output: String) {
    guard FileManager.default.isExecutableFile(atPath: path) else { return (-1, "缺少可执行文件: \(path)") }
    let p = Process()
    p.executableURL = URL(fileURLWithPath: path)
    p.arguments = args
    let pipe = Pipe()
    p.standardOutput = pipe
    p.standardError = pipe
    do { try p.run() } catch { return (-1, "启动失败: \(error)") }
    let data = pipe.fileHandleForReading.readDataToEndOfFile()
    p.waitUntilExit()
    return (p.terminationStatus, String(data: data, encoding: .utf8) ?? "")
}

// ---- TIS：本输入法是否已被系统收录 ----
func allSources() -> [TISInputSource] {
    guard let raw = TISCreateInputSourceList(nil, true)?.takeRetainedValue() else { return [] }
    return (raw as NSArray) as? [TISInputSource] ?? []
}
func sourceProp(_ s: TISInputSource, _ k: CFString) -> String {
    guard let p = TISGetInputSourceProperty(s, k) else { return "" }
    return (Unmanaged<CFTypeRef>.fromOpaque(p).takeUnretainedValue() as? String) ?? ""
}
func sourceFlag(_ s: TISInputSource, _ k: CFString) -> Bool {
    guard let p = TISGetInputSourceProperty(s, k) else { return false }
    return (Unmanaged<CFTypeRef>.fromOpaque(p).takeUnretainedValue() as? Bool) ?? false
}
/// 精确匹配 Pinyin 模式，不能再用 hasPrefix：它会同时命中父容器
/// `...ChaosetIME` 与模式 `...ChaosetIME.Pinyin`，选哪个取决于 TIS 表顺序；
/// 选中/启用父容器不会让输入法真正可用，还会让状态文案误报。
func findSource() -> TISInputSource? {
    allSources().first { sourceProp($0, kTISPropertyInputSourceID) == modeID }
}
func chaosetSourceCount() -> Int {
    allSources().filter { sourceProp($0, kTISPropertyInputSourceID).hasPrefix(sourceID) }.count
}
/// TIS 表里是否已登记该 bundle：登记幂等判据（随包 tis 缺失时的兜底用）。
/// 与 tools/tis.swift 的 register 同一口径：按 kTISPropertyBundleID 匹配。
func tisSourceRegistered(bundleID: String) -> Bool {
    allSources().contains { sourceProp($0, kTISPropertyBundleID) == bundleID }
}

// ---- 系统 UI / TIS 缓存刷新（与 install.sh 同一套动作，保持 GUI 与 CLI 等价） ----
// TIS 输入源缓存是「每进程一份」的 IntlDataCache.le[.kbdx]。只重启进程不删缓存，
// 系统设置/输入菜单会继续显示旧图标或重复条目（旧版 GUI 安装缺这一步）。
func killInputSourceUI() {
    _ = runTool("/usr/bin/killall", ["System Settings"])
    for pat in ["KeyboardSettings", "com.apple.Keyboard-Settings", "TextInputSwitcher",
                "TextInputMenuAgent", "CursorUIViewService"] {
        _ = runTool("/usr/bin/pkill", ["-9", "-f", pat])
    }
}

func clearTISCache() {
    let fm = FileManager.default
    let cacheRoot = (NSTemporaryDirectory() as NSString).deletingLastPathComponent + "/C"
    guard let en = fm.enumerator(atPath: cacheRoot) else { return }
    for case let rel as String in en {
        let name = (rel as NSString).lastPathComponent
        guard name.hasPrefix("com.apple.IntlDataCache") else { continue }
        try? fm.removeItem(atPath: cacheRoot + "/" + rel)
    }
}

func disableLegacyModes() {
    let legacy = "ime.chaoset.inputmethod.ChaosetIME.Hans"
    for s in allSources() where sourceProp(s, kTISPropertyInputSourceID) == legacy {
        _ = TISDisableInputSource(s)
    }
}

/// 与 install.sh 同序的 TIS 收尾；GUI 安装器唯一入口。
///
/// 为什么不能只调 TISEnableInputSource/TISSelectInputSource：
/// - TIS API 只改当前会话的 TIS 表，不写 com.apple.HIToolbox；沙盒宿主
///   （开始菜单/搜索）随后查询会拿到 NULL 并崩溃（863e600 的根因）。
/// - 系统设置/菜单栏的「已启用/已选中」状态读 HIToolbox，必须由 tis
///   enable/select/sync 显式落盘，GUI 与 CLI 才等价。
/// - dedupe 必须在 enable 之后：它先全部 disable 让 TIS 合并重复实例，
///   再只启用一个；先 dedupe 会把刚 enable 的状态又打散。
///
/// 随包 tis 缺失（构建异常）时退回内嵌 API；此时至少用精确 modeID
/// 选择 Pinyin 模式，绝不再用 hasPrefix 误选父容器。
func syncTISAfterInstall() -> String {
    let fm = FileManager.default
    let tis = res("tis")
    if fm.isExecutableFile(atPath: tis) {
        var out = ""
        // 顺序与 shims/macos/install.sh 的 TIS 段逐条对应：
        // 只禁用历史 .Hans → 父容器 + Pinyin 都 enable → dedupe → select → sync。
        for args in [
            ["disable", "ime.chaoset.inputmethod.ChaosetIME.Hans"],
            ["enable", sourceID],
            ["enable", modeID],
            ["dedupe"],
            ["select", modeID],
            ["sync"],
        ] {
            let r = runTool(tis, args)
            let line = r.output.trimmingCharacters(in: .whitespacesAndNewlines)
            if !line.isEmpty { out += line + "\n" }
        }
        return out
    }
    disableLegacyModes()
    guard let s = findSource() else { return "" }
    _ = TISEnableInputSource(s)
    _ = TISSelectInputSource(s)
    return "已启用并选中 \(modeID)\n"
}

// ---- 词库导入：壳只选文件/传路径；合并、备份、原子替换全部交给 Go 工具 ----
//
// 2026-11-01 用户要求：工具逻辑用 Go，不在 shims 里重复实现。这里只调用
// `chaoset-import -o dict.tsv -seed <随包种子> -backup <所选文件...>`：
// 工具负责 seed/现用词库/所选文件的合并、旧词库备份与原子替换；壳检查退出码
// 后重启 daemon。
func importDictionaries(files: [String], support: String, importer: String, seed: String,
                        restart: Bool = true) -> String {
    let fm = FileManager.default
    guard !files.isEmpty else { return "没有选择词库文件。" }
    for f in files where !fm.fileExists(atPath: f) { return "找不到文件：\(f)" }
    guard fm.fileExists(atPath: seed) else { return "随包缺少种子词库。" }
    try? fm.createDirectory(atPath: support, withIntermediateDirectories: true)
    let dictPath = support + "/dict.tsv"

    // 必须检查导入器的**退出码**：导入器对非法音节行会报错退出，不能只看
    // 产物文件存在（2026-10-26 审查发现的教训）。
    let r = runTool(importer, ["-o", dictPath, "-seed", seed, "-backup"] + files)
    guard r.status == 0 else {
        return "合并词库失败（导入器退出码 \(r.status)）：\n" + r.output
    }
    guard fm.fileExists(atPath: dictPath) else {
        return "合并失败：导入器未生成 \(dictPath)\n" + r.output
    }

    var log = r.output
    let lines = (try? String(contentsOfFile: dictPath, encoding: .utf8))?.split(separator: "\n").count ?? 0
    log += "词库已更新：\(dictPath)（\(lines) 行）\n"
    if restart {
        log += restartDaemon(support: support)
        log += smokeCheck()
    }
    return log
}

// ---- daemon 部署与重启 ----

/// 轮询等待 daemon 的套接字真正可用（IPC 能往返）。
///
/// 为什么不能只 sleep 后宣称成功（2026-10-26 审查发现）：套接字文件存在
/// 不代表有进程在 listen（daemon 被 unlink 后路径会残留成僵尸文件），
/// 而「LaunchAgent 会自动拉起」是个假设——全新机器上若没有 plist，
/// daemon 根本不会被拉起，用户看到的就是「装好了但打不出中文」。
func waitDaemonReady(support: String, timeout: TimeInterval = 8) -> Bool {
    let sock = support + "/chaoset.sock"
    let deadline = Date().addingTimeInterval(timeout)
    while Date() < deadline {
        if FileManager.default.fileExists(atPath: sock) {
            // 用 ping 走真实 IPC 判定，而不是只看文件
            if let fd = connectUnixSocket(sock) {
                Darwin.close(fd)
                return true
            }
        }
        Thread.sleep(forTimeInterval: 0.2)
    }
    return false
}

/// 最小 Unix socket 连接检测（只用于探活，不发协议帧）。
func connectUnixSocket(_ path: String) -> Int32? {
    let fd = socket(AF_UNIX, SOCK_STREAM, 0)
    guard fd >= 0 else { return nil }
    var addr = sockaddr_un()
    addr.sun_family = sa_family_t(AF_UNIX)
    let bytes = Array(path.utf8)
    guard bytes.count < MemoryLayout.size(ofValue: addr.sun_path) else {
        Darwin.close(fd)
        return nil
    }
    withUnsafeMutableBytes(of: &addr.sun_path) { $0.copyBytes(from: bytes) }
    let ok = withUnsafePointer(to: &addr) {
        $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
            Darwin.connect(fd, $0, socklen_t(MemoryLayout<sockaddr_un>.size)) == 0
        }
    }
    if !ok {
        Darwin.close(fd)
        return nil
    }
    return fd
}

func xmlEscaped(_ value: String) -> String {
    value.replacingOccurrences(of: "&", with: "&amp;")
         .replacingOccurrences(of: "<", with: "&lt;")
         .replacingOccurrences(of: ">", with: "&gt;")
}

func daemonLaunchAgentPath() -> String {
    NSHomeDirectory() + "/Library/LaunchAgents/ime.chaoset.daemon.plist"
}

/// 写入/刷新 daemon 的 LaunchAgent。
///
/// 必须由 GUI 安装器自己写：此前只依赖 install.sh 建好的 plist，从 zip 解压后
/// 直接运行安装器的用户全新安装时没有 LaunchAgent，restartDaemon 会退化为
/// 「从解压目录里直接跑 chaosetd」——daemon 一直占着安装目录，清理时提示正在使用，
/// 且重启电脑后没有任何进程被拉起。
func installDaemonLaunchAgent(support: String) -> String {
    let fm = FileManager.default
    let path = daemonLaunchAgentPath()
    do {
        try fm.createDirectory(atPath: (path as NSString).deletingLastPathComponent,
                              withIntermediateDirectories: true)
        let daemon = xmlEscaped(installedResource("chaosetd"))
        let socket = xmlEscaped(support + "/chaoset.sock")
        let dict = xmlEscaped(support + "/dict.tsv")
        let userdict = xmlEscaped(support + "/userdict.json")
        let log = xmlEscaped(support + "/chaosetd.log")
        let plist = """
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key><string>ime.chaoset.daemon</string>
  <key>ProgramArguments</key>
  <array>
    <string>\(daemon)</string>
    <string>-socket</string><string>\(socket)</string>
    <string>-dict</string><string>\(dict)</string>
    <string>-userdict</string><string>\(userdict)</string>
    <string>-log</string><string>\(log)</string>
  </array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key>
  <dict>
    <key>SuccessfulExit</key><false/>
  </dict>
  <key>ProcessType</key><string>Interactive</string>
</dict>
</plist>
"""
        // ProcessType 必须与 install.sh 写入的 plist 一致：两份写入者写同一个
        // 路径（~/Library/LaunchAgents/ime.chaoset.daemon.plist），这里漏掉就会
        // 在「Chaoset.app 一键安装/更新」路径上静默撤销高负载 QoS 修复
        //（install.sh 实测：缺该 key 时满载下 IPC p99 452ms，补上后 17ms）。
        try plist.write(toFile: path, atomically: true, encoding: .utf8)
        let lint = runTool("/usr/bin/plutil", ["-lint", path])
        if lint.status != 0 { return "[注意] LaunchAgent 校验失败：\(lint.output)\n" }
        // 与 install.sh 同一不变量：重复实例以 0 退出时 launchd 不得再拉起，
        // 否则会与壳懒启动抢锁形成 10s 重启循环。
        let keepAlive = runTool("/usr/bin/plutil", ["-extract", "KeepAlive.SuccessfulExit", "raw", "-o", "-", path])
        if keepAlive.status != 0 ||
            keepAlive.output.trimmingCharacters(in: .whitespacesAndNewlines) != "false" {
            return "[注意] LaunchAgent KeepAlive.SuccessfulExit 校验失败：\(keepAlive.output)\n"
        }
        return ""
    } catch {
        return "[注意] 写入 LaunchAgent 失败：\(error)\n"
    }
}

/// 等待 launchd 域里不再有该 label（bootout 是异步的）。
func waitLaunchdGone(domain: String, label: String, timeout: TimeInterval = 3) -> Bool {
    let deadline = Date().addingTimeInterval(timeout)
    while Date() < deadline {
        if runTool("/bin/launchctl", ["print", "\(domain)/\(label)"]).status != 0 {
            return true
        }
        Thread.sleep(forTimeInterval: 0.1)
    }
    return false
}

/// 等待进程退出；用于确保旧 daemon 不在时再 bootstrap，避免出现两个进程。
func waitProcessGone(_ name: String, timeout: TimeInterval = 3) -> Bool {
    let deadline = Date().addingTimeInterval(timeout)
    while Date() < deadline {
        if runTool("/usr/bin/pgrep", ["-U", String(getuid()), "-x", name]).status != 0 {
            return true
        }
        Thread.sleep(forTimeInterval: 0.1)
    }
    return false
}

func restartDaemon(support: String) -> String {
    var out = ""
    let daemon = installedResource("chaosetd")
    guard FileManager.default.isExecutableFile(atPath: daemon) else {
        return "daemon 未部署，未启动（缺少 \(daemon)）\n"
    }
    out += installDaemonLaunchAgent(support: support)
    let domain = "gui/\(getuid())"
    let label = "ime.chaoset.daemon"
    let laPath = daemonLaunchAgentPath()

    // 只保留 launchd 一个 owner：先卸载旧 job，再杀残留进程，最后 bootstrap。
    // 不能 bootout 后立刻 killall/bootstrap；launchd 的卸载是异步的，旧进程
    // 可能在新 bootstrap 之后才退出，形成两个 chaosetd 的瞬间/常驻竞争。
    _ = runTool("/bin/launchctl", ["bootout", "\(domain)/\(label)"])
    if !waitLaunchdGone(domain: domain, label: label) {
        out += "[注意] 旧 LaunchAgent 未在 3 秒内卸载，未启动新 daemon\n"
        return out
    }
    _ = runTool("/usr/bin/killall", ["chaosetd"])
    if !waitProcessGone("chaosetd") {
        out += "[注意] 旧 chaosetd 未在 3 秒内退出，未启动新 daemon\n"
        return out
    }

    let boot = runTool("/bin/launchctl", ["bootstrap", domain, laPath])
    if boot.status != 0 {
        // bootstrap 对「已加载」会返回非零；此时用 kickstart 重启让它读新二进制。
        _ = runTool("/bin/launchctl", ["kickstart", "-k", "\(domain)/\(label)"])
    }
    if waitDaemonReady(support: support) {
        out += "已通过 LaunchAgent 重启 daemon 并确认 IPC 就绪\n"
        return out
    }
    // 关键：launchd 失败时**不能再手动 exec 一个 daemon**。
    // 旧实现会在 LaunchAgent 慢启动时兜底启动第二个进程，单实例锁只能让
    // 其中一个退出，但活动监视器会短暂/持续看到两个 chaosetd，且 KeepAlive
    // 会不断重试。这里只报告失败，让用户重试安装，保持单一 owner。
    out += "[注意] LaunchAgent 未能拉起 daemon（IPC 8 秒未就绪）；未额外启动进程，请重试。\n"
    return out
}

/// 把安装器自己装到 ~/Applications/Chaoset.app，供用户后续双击打开
/// （安装/更新、导入词库、状态自检、卸载）；不把安装器留在临时解压目录里
/// （用户可能随时删除）。
func installSetupApp() -> String {
    let fm = FileManager.default
    let src = URL(fileURLWithPath: Bundle.main.bundlePath).resolvingSymlinksInPath().path
    let apps = NSHomeDirectory() + "/Applications"
    let dest = apps + "/Chaoset.app"
    let destStd = (dest as NSString).standardizingPath
    if src == destStd { return "" }
    do {
        try fm.createDirectory(atPath: apps, withIntermediateDirectories: true)
        try? fm.removeItem(atPath: dest)
        try fm.copyItem(atPath: src, toPath: dest)
        let alias = apps + "/ChaosetSetup.app"
        try? fm.removeItem(atPath: alias)
        try? fm.createSymbolicLink(atPath: alias, withDestinationPath: "Chaoset.app")
        return "已安装图形界面工具：\(dest)\n"
    } catch {
        return "[注意] 安装图形界面工具失败：\(error)\n"
    }
}

/// GUI 卸载：停止 LaunchAgent/daemon、注销 TIS、删除输入法 app 与安装器副本。
/// 用户数据（Application Support）保留，重装后可继续使用。
func uninstallIME() -> String {
    let fm = FileManager.default
    var out = ""
    let domain = "gui/\(getuid())"
    _ = runTool("/bin/launchctl", ["bootout", "\(domain)/ime.chaoset.daemon"])
    _ = runTool("/usr/bin/killall", ["chaosetd"])
    Thread.sleep(forTimeInterval: 0.5)
    let la = daemonLaunchAgentPath()
    if fm.fileExists(atPath: la) {
        try? fm.removeItem(atPath: la)
        out += "已移除 LaunchAgent\n"
    }
    let app = imeAppPath()
    if fm.fileExists(atPath: app) {
        // TIS 没有公开的 unregister API；删除 bundle 后系统会在注销/重登时刷新。
        try? fm.removeItem(atPath: app)
        out += "已移除输入法 app\n"
    }
    let installedSetup = NSHomeDirectory() + "/Applications/Chaoset.app"
    if fm.fileExists(atPath: installedSetup) {
        try? fm.removeItem(atPath: installedSetup)
        out += "已移除安装与设置 app\n"
    }
    let alias = NSHomeDirectory() + "/Applications/ChaosetSetup.app"
    if fm.fileExists(atPath: alias) { try? fm.removeItem(atPath: alias) }
    out += "学习数据与词库保留在 ~/Library/Application Support/chaoset。\n"
    out += "请注销并重新登录，让系统输入源列表刷新。\n"
    return out
}

// ---- 安装 / 更新输入法 ----
func installIME() -> String {
    let fm = FileManager.default
    var out = ""
    let src = res(imeResourceBundleName)
    guard fm.fileExists(atPath: src) else { return "随包缺少 \(imeResourceBundleName)，请重新构建。" }

    // —— 升级/覆盖安装前先停旧进程 ——
    // 旧 IME 存活时替换 bundle 会在当前登录会话留下重复 TIS 输入源；旧 daemon
    // 必须退出，避免它把旧格式用户词典写回。与 shims/macos/install.sh 同一契约。
    _ = runTool("/usr/bin/pkill", ["-9", "-f", "ChaosetIME.app/Contents/MacOS/ChaosetIME"])
    _ = runTool("/usr/bin/killall", ["chaosetd"])
    let stopDeadline = Date().addingTimeInterval(3)
    while Date() < stopDeadline {
        let imeRunning = runTool("/usr/bin/pgrep", ["-f", "ChaosetIME.app/Contents/MacOS/ChaosetIME"]).status == 0
        let daemonRunning = runTool("/usr/bin/pgrep", ["-U", String(getuid()), "-x", "chaosetd"]).status == 0
        if !imeRunning && !daemonRunning { break }
        Thread.sleep(forTimeInterval: 0.1)
    }
    if runTool("/usr/bin/pgrep", ["-f", "ChaosetIME.app/Contents/MacOS/ChaosetIME"]).status == 0 {
        return "旧输入法进程未能退出，请注销重登后重试（避免 TIS 表重复条目与用户词典被旧 daemon 写回）。"
    }

    // 升级前备份用户词典（学习数据）：版本切换改文件格式时可回滚；保留最近 5 份。
    let support = supportDir()
    let backupDir = support + "/backups"
    try? fm.createDirectory(atPath: backupDir, withIntermediateDirectories: true)
    if fm.fileExists(atPath: support + "/userdict.json") {
        let udBak = backupDir + "/userdict-" + stamp() + ".json"
        if (try? fm.copyItem(atPath: support + "/userdict.json", toPath: udBak)) != nil {
            out += "用户词典已备份：\(udBak)\n"
        }
        let olds = ((try? fm.contentsOfDirectory(atPath: backupDir)) ?? [])
            .filter { $0.hasPrefix("userdict-") && $0.hasSuffix(".json") }
            .sorted()
        for old in olds.dropLast(5) { try? fm.removeItem(atPath: backupDir + "/" + old) }
    }

    try? fm.createDirectory(atPath: inputMethodsDir(), withIntermediateDirectories: true)
    let dst = imeAppPath()
    if fm.fileExists(atPath: dst) {
        // 旧版 app 备份必须移出 Input Methods：残留 .app 会被 LaunchServices/TIS
        // 当成第二个输入法索引，系统设置里出现重复条目。
        let backupDir = supportDir() + "/backups"
        try? fm.createDirectory(atPath: backupDir, withIntermediateDirectories: true)
        let bak = backupDir + "/ChaosetIME-" + stamp()
        try? fm.moveItem(atPath: dst, toPath: bak)
        if fm.fileExists(atPath: bak) { out += "旧版本已备份：\(bak)\n" }
    }
    do { try fm.copyItem(atPath: src, toPath: dst) } catch { return "装入失败：\(error)" }
    out += "已装入：\(dst)\n"

    // 替换 bundle 后先清掉各进程的 TIS 缓存并重启系统设置，避免旧图标/重复条目残留
    killInputSourceUI()
    clearTISCache()
    Thread.sleep(forTimeInterval: 1.0)

    // 登记必须幂等：TIS 没有反注册 API，重复 TISRegisterInputSource 会在当前登录
    // 会话里累积重复输入源条目（系统设置出现多行「Chaoset」，只能注销重登恢复）。
    // 统一走随包 tis register（先按 bundle id 查 TIS 表、已登记则跳过）；随包 tis
    // 缺失时用内嵌判据兜底，仍然禁止无条件注册。
    if fm.isExecutableFile(atPath: res("tis")) {
        let r = runTool(res("tis"), ["register", dst])
        let line = r.output.trimmingCharacters(in: .whitespacesAndNewlines)
        if !line.isEmpty { out += line + "\n" }
    } else if tisSourceRegistered(bundleID: sourceID) {
        out += "已登记，跳过重复 TISRegisterInputSource（幂等）\n"
    } else {
        let st = TISRegisterInputSource(URL(fileURLWithPath: dst) as CFURL)
        out += st == noErr ? "已向系统登记（TISRegisterInputSource）\n" : "登记失败（状态码 \(st)）\n"

    }
    try? fm.createDirectory(atPath: support, withIntermediateDirectories: true)
    // 运行组件已随 ChaosetIME.app 安装；Application Support 只放用户数据。
    let seed = embeddedResource("dict_common.tsv")
    if !fm.fileExists(atPath: support + "/dict.tsv"), fm.fileExists(atPath: seed) {
        try? fm.copyItem(atPath: seed, toPath: support + "/dict.tsv")
        out += "已写入种子词库（可用「导入词库…」换成自己的）\n"
    }
    out += restartDaemon(support: support)

    // 迁移旧版布局：此前 daemon 单独放在 Application Support。新版从 app
    // 内部运行，旧副本删除，避免版本漂移和“输入法散落多处”。
    for legacy in [support + "/chaosetd", support + "/chaosetd.prev"] {
        if fm.fileExists(atPath: legacy) {
            try? fm.removeItem(atPath: legacy)
        }
    }
    out += installSetupApp()

    // TIS 收尾必须与 install.sh 等价：GUI 走同一套随包 tis 子命令。
    out += syncTISAfterInstall()
    if findSource() != nil {
        out += "完成：系统已收录本输入法，已为您自动启用并选中！\n"
        out += "提示：使用快捷键【Ctrl + 空格】（或 Fn / 地球仪键）即可随时切换。\n"
    } else {
        out += "\n提示：首次安装后，macOS 需在登录时扩充输入源表。\n"
        out += "请【注销并重新登录】一次，即可在菜单栏直接切换或在「系统设置 → 键盘 → 输入法」中添加「Chaoset」。\n"
    }
    // 收起系统设置/输入菜单进程，保证下次打开看到的是新图标与新列表，而不是旧快照
    killInputSourceUI()
    let n = chaosetSourceCount()
    out += "系统输入源表 Chaoset 条目：\(n) 条（预期 2：父容器 + Pinyin 模式）\n"
    if n > 2 {
        out += "[注意] 发现重复条目：系统存在旧版本缓存，请注销并重新登录一次即可自动刷新并重建输入源表。\n"
    }
    return out
}

// ---- IPC 六项自检：与 verify.sh 第 4 段同用随包 smoke（同一实现，保证等价） ----
func smokeCheck() -> String {
    let sock = socketPath()
    guard FileManager.default.fileExists(atPath: sock),
          FileManager.default.isExecutableFile(atPath: res("smoke")) else {
        return "IPC 自检跳过（缺 smoke 或套接字）\n"
    }
    let r = runTool(res("smoke"), [sock])
    let last = r.output.split(separator: "\n").last.map(String.init) ?? ""
    return "IPC 自检：\(last)\n"
}

// ---- 深度核验：与 shims/macos/verify.sh 四段一一对应 ----
// 约定：GUI 与 CLI 必须等价，本函数与 --verify 就是 GUI 侧的 verify.sh。
// 第 2 段特意用「内嵌 TIS API」与「随包 tis list」双重判定并互相对照，
// tests/equivalence.sh 会持续断言两者结论一致。
func verifyText() -> String {
    let fm = FileManager.default
    var fails = 0
    var out = ""

    // 1) 输入法装入（且 Info.plist 键齐全——与 verify.sh 的 plutil 检查等价）
    let app = imeAppPath()
    let keys = fm.fileExists(atPath: app) ? installedInfoValue("TISInputSourceID") : nil
    if keys == sourceID {
        out += "PASS 1) 输入法已装入，Info.plist 输入源键齐全\n"
    } else {
        fails += 1
        out += "FAIL 1) 输入法未装入或 Info.plist 缺输入源键\n"
    }
    if fm.isExecutableFile(atPath: installedResource("chaosetd")),
       fm.isExecutableFile(atPath: installedResource("chaoset-import")) {
        out += "PASS 1b) daemon/导入工具随输入法 app 安装（无需散落 Application Support）\n"
    } else {
        fails += 1
        out += "FAIL 1b) 输入法 app 内缺少 daemon/chaoset-import 副本\n"
    }

    // 2) TIS 收录：内嵌 API 与随包 tis list 两条实现，结论必须一致
    let inline = findSource() != nil
    let cli = runTool(res("tis"), ["list"]).output.lowercased().contains(sourceID.lowercased())
    if inline != cli {
        fails += 1
        out += "FAIL 2) 两条 TIS 查询实现结论不一致（内嵌=\(inline)，tis list=\(cli)）——等价性破坏\n"
    } else if inline {
        out += "PASS 2) 系统输入源表已收录（两条实现结论一致）\n"
    } else {
        fails += 1
        out += "FAIL 2) 系统输入源表未收录 —— 需注销重登（两条实现结论一致）\n"
    }

    // 2b) 重复条目巡检：系统设置「添加输入法」里出现多条 Chaoset 的直接判据
    let n = chaosetSourceCount()
    if n == 2 {
        out += "PASS 2b) 无重复条目（父容器 + Pinyin 模式各 1 条）\n"
    } else {
        fails += 1
        out += "FAIL 2b) 系统表内 Chaoset 条目为 \(n) 条（预期 2；重复会让系统设置列表出现多条）\n"
    }

    // 3) daemon + IPC 六项
    if fm.fileExists(atPath: socketPath()) {
        let r = runTool(res("smoke"), [socketPath()])
        let last = r.output.split(separator: "\n").last.map(String.init) ?? ""
        if r.status == 0, last.contains("PASS") {
            out += "PASS 3) daemon 在运行，\(last)\n"
        } else {
            fails += 1
            out += "FAIL 3) daemon 套接字在但 IPC 自检失败：\(last)\n"
        }
    } else {
        fails += 1
        out += "FAIL 3) daemon 未运行\n"
    }

    // 4) 词库
    if let c = try? String(contentsOfFile: supportDir() + "/dict.tsv", encoding: .utf8) {
        out += "PASS 4) 当前词库 \(c.split(separator: "\n").count) 行\n"
    } else {
        fails += 1
        out += "FAIL 4) 尚未部署词库\n"
    }

    out += fails == 0 ? "结论：全部通过\n" : "结论：\(fails) 项未过\n"
    return out
}

// ---- 状态检查 ----
func statusText() -> String {
    let fm = FileManager.default
    var out = ""
    out += "Chaoset 版本 \(appVersion())\n"
    if let installed = installedInfoValue("CFBundleShortVersionString") {
        out += "已安装输入法版本：\(installed)\n"
    }
    out += fm.fileExists(atPath: imeAppPath()) ? "✓ 输入法已装入\n" : "✗ 输入法尚未装入（点「安装 / 更新」）\n"
    out += fm.isExecutableFile(atPath: installedResource("chaosetd"))
        ? "✓ 输入法 app 自带 daemon 与导入工具\n"
        : "✗ 输入法 app 内缺少 daemon（请重新安装）\n"
    if let s = findSource() {
        out += "✓ 系统已收录：\(sourceProp(s, kTISPropertyInputSourceID))\n"
        out += "    已启用：\(sourceFlag(s, kTISPropertyInputSourceIsEnabled) ? "是" : "否")；可选中：\(sourceFlag(s, kTISPropertyInputSourceIsSelectCapable) ? "是" : "否")\n"
    } else {
        out += "✗ 系统输入源表里还没有本输入法 —— 装入/更新后必须【注销并重新登录】\n"
    }
    // 不能只看套接字文件：daemon 异常退出后会残留僵尸 socket，
    // 状态页会误报「在运行」。这里用真实连接探活（连接失败立即返回）。
    var daemonLive = false
    if let fd = connectUnixSocket(socketPath()) {
        Darwin.close(fd)
        daemonLive = true
    }
    out += daemonLive ? "✓ 引擎服务（daemon）在运行\n" : "✗ 引擎服务未运行（点「安装 / 更新」会部署并启动）\n"
    if let c = try? String(contentsOfFile: supportDir() + "/dict.tsv", encoding: .utf8) {
        out += "✓ 当前词库：\(c.split(separator: "\n").count) 行\n"
    } else {
        out += "✗ 尚未部署词库\n"
    }
    return out
}

// ---- 图形界面 ----
final class AppDelegate: NSObject, NSApplicationDelegate {
    var window: NSWindow!
    var statusField: NSTextField!
    var logView: NSTextView!
    var busy = false

    func applicationDidFinishLaunching(_ note: Notification) {
        let w = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 640, height: 520),
                         styleMask: [.titled, .closable, .miniaturizable, .resizable],
                         backing: .buffered, defer: false)
        w.title = "Chaoset"
        w.center()

        let title = NSTextField(labelWithString: "Chaoset · 设置与词库导入")
        title.font = NSFont.boldSystemFont(ofSize: 16)
        let versionLabel = NSTextField(labelWithString: "Chaoset 版本 \(appVersion())")
        versionLabel.font = NSFont.systemFont(ofSize: 11)
        versionLabel.textColor = .secondaryLabelColor

        statusField = NSTextField(wrappingLabelWithString: "正在检查…")
        statusField.font = NSFont.systemFont(ofSize: 12)

        func button(_ text: String, _ sel: Selector) -> NSButton {
            let b = NSButton(title: text, target: self, action: sel)
            b.bezelStyle = .rounded
            b.setContentHuggingPriority(.defaultLow, for: .horizontal)
            return b
        }
        let row = NSStackView(views: [button("一键安装 / 更新", #selector(doInstall)),
                                      button("导入词库…", #selector(doImport)),
                                      button("重新检查", #selector(doRefresh)),
                                      button("打开数据文件夹", #selector(doOpenFolder)),
                                      button("卸载", #selector(doUninstall))])
        row.orientation = .horizontal
        row.spacing = 8
        row.distribution = .fillEqually

        let scroll = NSScrollView()
        scroll.hasVerticalScroller = true
        scroll.borderType = .bezelBorder
        logView = NSTextView()
        logView.isEditable = false
        logView.font = NSFont.monospacedSystemFont(ofSize: 11, weight: .regular)
        logView.autoresizingMask = [.width]
        scroll.documentView = logView

        let stack = NSStackView(views: [title, versionLabel, statusField, row, scroll])
        stack.orientation = .vertical
        stack.alignment = .leading
        stack.spacing = 10
        stack.edgeInsets = NSEdgeInsets(top: 16, left: 16, bottom: 16, right: 16)
        stack.translatesAutoresizingMaskIntoConstraints = false
        scroll.translatesAutoresizingMaskIntoConstraints = false
        w.contentView = NSView()
        w.contentView!.addSubview(stack)
        NSLayoutConstraint.activate([
            stack.leadingAnchor.constraint(equalTo: w.contentView!.leadingAnchor),
            stack.trailingAnchor.constraint(equalTo: w.contentView!.trailingAnchor),
            stack.topAnchor.constraint(equalTo: w.contentView!.topAnchor),
            stack.bottomAnchor.constraint(equalTo: w.contentView!.bottomAnchor),
            scroll.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: -32),
            row.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: -32),
            statusField.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: -32),
            scroll.heightAnchor.constraint(greaterThanOrEqualToConstant: 240),
        ])
        window = w
        w.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
        refresh()

        // 以 `--import` 拉起本 app 时，窗口就绪后直接弹出文件选择面板
        // （省一次点击）；正常双击启动不带该参数。
        if CommandLine.arguments.contains("--import") {
            DispatchQueue.main.async { [weak self] in self?.doImport() }
        }
    }

    func append(_ s: String) {
        logView.string += s
        logView.scrollToEndOfDocument(nil)
    }

    func refresh() {
        statusField.stringValue = statusText()
    }

    @objc func doRefresh() { refresh(); append("\n=== 状态已刷新 ===\n" + statusText()) }

    @objc func doUninstall() {
        guard !busy else { return }
        let alert = NSAlert()
        alert.messageText = "卸载 Chaoset 输入法？"
        alert.informativeText = "将停止后台服务并移除输入法；学习数据和当前词库会保留，重装后可继续使用。卸载后需注销并重新登录，输入源列表才会刷新。"
        alert.alertStyle = .warning
        alert.addButton(withTitle: "卸载")
        alert.addButton(withTitle: "取消")
        guard alert.runModal() == .alertFirstButtonReturn else { return }
        busy = true
        append("\n=== 卸载 Chaoset 输入法 ===\n" + uninstallIME())
        busy = false
    }

    @objc func doInstall() {
        guard !busy else { return }
        busy = true
        append("\n=== 安装 / 更新输入法 ===\n")
        let r = installIME()
        append(r + "\n")
        refresh()
        busy = false
    }

    @objc func doImport() {
        guard !busy else { return }
        let panel = NSOpenPanel()
        panel.allowsMultipleSelection = true
        panel.canChooseDirectories = false
        panel.message = "选择要导入的词库：Rime dict.yaml / CC-CEDICT txt / TSV（可多选）"
        var types: [UTType] = [.plainText]
        if let y = UTType(filenameExtension: "yaml") { types.append(y) }
        if let t = UTType(filenameExtension: "tsv") { types.append(t) }
        panel.allowedContentTypes = types
        guard panel.runModal() == .OK else { return }
        busy = true
        append("\n=== 导入词库 ===\n")
        let r = importDictionaries(files: panel.urls.map { $0.path }, support: supportDir(),
                                   importer: embeddedResource("chaoset-import"),
                                   seed: embeddedResource("dict_common.tsv"))
        append(r + "\n")
        refresh()
        busy = false
    }

    @objc func doOpenFolder() {
        NSWorkspace.shared.open(URL(fileURLWithPath: supportDir()))
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ app: NSApplication) -> Bool { true }
}

// 无界面状态查询：ChaosetSetup --status
if CommandLine.arguments.count >= 2, CommandLine.arguments[1] == "--status" {
    print(statusText())
    exit(0)
}

// 无界面核验：ChaosetSetup --verify —— 与 verify.sh 四段一一对应；
// 全过退出 0，任何一段不过退出 1（可被 tests/equivalence.sh 与 CI 断言）。
if CommandLine.arguments.count >= 2, CommandLine.arguments[1] == "--verify" {
    let out = verifyText()
    print(out)
    exit(out.contains("FAIL") ? 1 : 0)
}

// 无界面自检：ChaosetSetup --selftest <supportDir> [词库文件...]
if CommandLine.arguments.count >= 3, CommandLine.arguments[1] == "--selftest" {
    let support = CommandLine.arguments[2]
    let files = Array(CommandLine.arguments.dropFirst(3))
    // 自检模式不碰用户的 daemon，只验证"合并 → 备份 → 原子替换"这条链路
    print(importDictionaries(files: files, support: support,
                             importer: embeddedResource("chaoset-import"),
                             seed: embeddedResource("dict_common.tsv"),
                             restart: false))
    exit(0)
}

let app = NSApplication.shared
let delegate = AppDelegate()
app.delegate = delegate
app.setActivationPolicy(.regular)
app.run()