import AppKit
import InputMethodKit

// ChaosetController 是 IMK 输入法控制器：把系统按键事件翻译成
// 对 chaosetd 的 IPC 调用，并用内联预编辑 + 壳内原生候选窗（AppKit 自绘，
// 见 CandidatePanel.swift）展示；daemon 不可达时回退 IMKCandidates。
// daemon 未运行时所有按键原样透传，不影响宿主应用输入。
// @objc 显式注册 ObjC 类名：IMK 经 Info.plist 的
// InputMethodServerControllerClass 用 NSClassFromString 查找控制器，
// Swift 类不注册 ObjC 名会查不到。
@objc(ChaosetController)
final class ChaosetController: IMKInputController {
    // 2026-11-06 架构拆分：状态与跨文件使用的方法改为 internal，供 KeyRouter.swift
    // 的按键路由扩展访问；类型仍是进程内控制器，语义未改。
    // main.swift 装配 IMKServer 后挂到这里，候选窗构造需要它
    static weak var sharedServer: IMKServer?

    // ---- 异步引擎管线（issue #149，实现见 EnginePipeline.swift / ChaosetControllerAsync.swift）----
    /// 每个控制器一个引擎线程/连接（daemon 组词会话按连接隔离）。
    let pipeline = EnginePipeline()
    /// 已入队、结果未应用的乐观操作（按 seq 递增）。
    var pendingOps: [EngineOp] = []
    /// 首条在飞组词操作入队时刻（systemUptime 秒）；仅用于 `...` loading 占位的
    /// 100ms 宽限期（有已应用候选时根本不显示占位，直接保留旧候选）。
    var pendingSince: TimeInterval = 0
    var loadingGraceTimer: Timer?
    var engineSeq: UInt64 = 0
    /// 失焦/取消递增：旧时代的结果一律丢弃，绝不写进新会话。
    var engineEpoch: UInt64 = 0
    var engineLost = false
    var lastRebuildAt: TimeInterval = 0
    var lastProbeAt: TimeInterval = 0
    var engineLostTimer: Timer?
    /// 双拼方案名（最近一次引擎响应；空 = 全拼）：决定 ';' 是否走组词/解码。
    var shuangpinScheme = ""
    var current: Comp?
    // 渐进上屏的「已确认段」缓冲（2026-10-30 兼容性整改）。
    //
    // SelectPrefix 返回的已确认文本**不再立即 insertText 写入文档**，而是并入
    // 预编辑（marked text）一起展示，直到整条组词结束时一次 insertText 落盘。
    //
    // 为什么（用户实测：长串组词中选 1（今），部分 App 里「今」丢失、候选清空、
    // 剩余拼音卡死在文档里）：旧实现对宿主做「insertText 已确认段 + setMarkedText
    // 剩余拼音」两步文档变更。正确实现 IMK 语义的 App 会用 insertText 替换整个
    // marked 区，但不少 App（部分版本 Notes、Electron、终端等）对「marked 区
    // 激活期间收到 insertText」处理有缺陷：丢弃插入、或按过期的 marked 范围回写
    // 随后的 setMarkedText——结果正是「已选的今丢失 + 剩余拼音变成普通文本 +
    // 组词中断」。逐键输入之所以在所有 App 都正常，是因为它只做一步 setMarkedText。
    // 并入后，渐进上屏与逐键输入使用完全相同的原语（单步 setMarkedText），
    // 兼容面与逐键输入一致；落盘只保留「整条组词结束」一个时机——与 macOS
    // 系统拼音「合成内的已转换段」模型相同（选择候选后，已转换的字仍带下划线
    // 留在合成里，最后一起上屏）。
    var confirmedText = ""
    // 联想模式：选词上屏后候选窗继续展示续接词组（非 nil 即联想中）；
    // 用户开始输入新字母或结束会话时清空，回到正常拼音匹配。
    var associateCandidates: [Candidate]?
    // 联想来源音节：右键删除联想候选后按同一来源重新查询续接词组，
    // 保证删除刷新不改变联想链（不清空、不跳到其它词）。
    var associateSylls: [String] = []

    /// 联想当前页（0 起）。enterAssociate 归零，翻页键/面板点击切换。
    var associatePage = 0

    var candidateWindow: IMKCandidates?
    /// 最近一次按键事件带来的客户端（handle 入口记录），焦点离开收尾时落盘用。
    weak var lastClient: (any IMKTextInput)?

    // 中英模式：英文模式下按键全部放行（组词/选词/标点映射不介入）。
    // 切换手势为 Shift **空按**：按下先装填，松开时若期间没有其它按键才切换。
    // 这样即便系统把 Shift 的按下与松开都路由进来也只切一次，Shift+A 之类的
    // 组合也不会误切换（旧实现按下/松开各切一次，净效果为不切换）。
    // 中英状态按设置中心的作用域读写（system 全应用共享 / process 每应用独立，
    // 持久化在 UserDefaults，见 CandidateSettings.swift 的 ModeState）。
    var enMode: Bool {
        get { ModeState.english(bundleId: currentBundleId) }
        set { ModeState.setEnglish(newValue, bundleId: currentBundleId) }
    }
    /// 全角引号开闭配对的壳侧镜像（与 daemon PunctState 并行推进）：空组词
    /// 标点要在按键当下同步上屏，输出必须当下算出；组词中标点仍由 daemon
    /// 计算，但配对翻转同样要在按键顺序上同步推进，两边才不漂移。只在
    /// 会话全复位（resetEnginePipeline(keepLearning:false)）时清零，与引擎
    /// Session::reset 清 PunctState 的时机一致。
    var punctDoubleQuoteOpen = false
    var punctSingleQuoteOpen = false
    var shiftArmed = false
    /// Shift 按下的时刻（`NSEvent.timestamp`，秒）：松开时若按住时间超过阈值，
    /// 视为组合用途而不是「空按切中英」。IMK 收不到鼠标事件（Shift+点击/滚轮/
    /// 拖拽），只能靠时长兜底，见 KeyRouter 的说明。
    var shiftDownAt: TimeInterval = 0
    /// 当前输入上下文所属宿主应用的 bundle id（process 作用域的状态键）。
    /// IMKTextInput 不暴露 bundle id，用前台应用推断；取不到时沿用上一次的值。
    private var cachedBundleId: String?
    var currentBundleId: String {
        if let id = NSWorkspace.shared.frontmostApplication?.bundleIdentifier {
            cachedBundleId = id
        }
        return cachedBundleId ?? "unknown"
    }

    // MARK: - 事件声明（按键处理主流程见 KeyRouter.swift）

    /// 声明本输入控制器要接收的事件类型。
    ///
    /// IMK 只投递 recognizedEvents 里声明过的事件；默认实现只包含 keyDown，
    /// flagsChanged 不会被投递——Shift 空按切换中英因此永远收不到事件，
    /// 真机上表现为「Shift 切不了中英」（2026-11-02 用户反馈；合成 NSEvent
    /// 直驱 handle 的单测覆盖不到投递层，所以此前测试全绿但真机无效）。
    /// 参照 Rime/Squirrel：mask = keyDown + flagsChanged。
    override func recognizedEvents(_ sender: Any!) -> Int {
        return Int(NSEvent.EventTypeMask([.keyDown, .flagsChanged]).rawValue)
    }

    // 懒创建候选窗；IMKServer 未就绪时返回 nil，后续按键会再试。
    private func ensureCandidateWindow() -> IMKCandidates? {
        if candidateWindow == nil, let server = ChaosetController.sharedServer {
            candidateWindow = IMKCandidates(
                server: server,
                panelType: kIMKSingleColumnScrollingCandidatePanel,
                styleType: kIMKMain
            )
        }
        return candidateWindow
    }

    /// 客户端当前标记区的长度（0 = 没有标记区）。IMKTextInput 没有 hasMarkedText
    /// 成员（协议文档见 HIToolbox/IMKInputSession.h），markedRange 是唯一可用的
    /// 标记区探测：文档约定「没有标记区或客户端不支持 TSMDocumentAccess 时
    /// location 为 NSNotFound」；NSTextView 在清空后返回 length=0，故用 length 判定。
    private func clientMarkedLength(_ client: any IMKTextInput) -> Int {
        let range = client.markedRange()
        return range.location == NSNotFound ? 0 : range.length
    }

    /// 组词结束收尾：把客户端里残留的标记区（marked text）真正清掉。
    ///
    /// 2026-11-01 用户真机反馈（macOS，v0.3.5）：输入 jin 退格到只剩 j 时，第一次
    /// 退格看起来无效、要按第二次才删掉；且第一次之后那个 j **仍带下划线**（还是
    /// 输入法预编辑），说明壳已经把组词状态清空（current=nil）并调用过
    /// insertText("")，但该客户端**忽略了空字符串插入**，marked 文本原样留在文档里；
    /// 下一次退格 current 已为 nil → 走「无组词放行」分支，宿主自己把 marked 的 j
    /// 删掉，于是表现为要按两次。
    ///
    /// 为什么保留 insertText("")：多数客户端一次就能清掉标记区（最小 AppKit App
    /// 直接调 NSTextInputClient 的对照实验里，NSTextView 空插入会删字且
    /// markedRange 归零、不留空标记区），同时它是 2026-10-22 起验证过的 inline
    /// session 收尾原语；直接换成 setMarkedText("") 曾在部分客户端留下空标记区
    ///（「退格把已输入的词和拼音一起删了」）。因此这里按客户端真实状态分级兜底：
    /// 只对「忽略空插入」的客户端多走一步，正常路径行为完全不变。
    func clearMarkedText(_ client: (any IMKTextInput)?) {
        guard let client else { return }
        // ⓪ 没有标记区就什么都不做。`insertText("")` 在 NSTextView 里等价于
        //   「用空字符串替换当前选区」：有选区时按一次退格会**多删一个字**
        //   （2026-11-30 用户反馈）。预编辑收尾只在客户端确实还有 marked 区时
        //   才有意义，先探测再动手。
        guard clientMarkedLength(client) > 0 else { return }
        // ① 既有收尾：空插入。多数客户端（含 NSTextView）清掉标记区并结束会话。
        client.insertText("", replacementRange: NSRange(location: NSNotFound, length: 0))
        // ② 仍有标记区 → 该客户端忽略了空插入：用 setMarkedText("") 显式清空内容
        //   （标准「清空标记区」原语；直接对 NSTextView 的实验确认可删字且不留空标记区）。
        guard clientMarkedLength(client) > 0 else { return }
        client.setMarkedText(
            "",
            selectionRange: NSRange(location: 0, length: 0),
            replacementRange: NSRange(location: NSNotFound, length: 0)
        )
        // ③ 仍残留（极端客户端，连空 setMarkedText 也不认）：按真实 markedRange
        //   把标记区显式替换为空串，保证不留「看不见的预编辑」。
        let markedRange = client.markedRange()
        guard markedRange.location != NSNotFound, markedRange.length > 0 else { return }
        client.insertText("", replacementRange: markedRange)
    }

    /// 把已确认段一次性落盘并清空缓冲。调用时机 = 所有「不再继续组词」的
    /// 路径：整条组词选完、退格删空剩余拼音、失焦、透传、模式切换。
    /// 落盘必须用 insertText（替换整个 marked 区）——这是与整句上屏相同的、
    /// 已在全部 App 验证兼容的操作；绝不 marked 区激活期间分步写入文档。
    func flushConfirmed(_ client: (any IMKTextInput)?) {
        guard !confirmedText.isEmpty else { return }
        let text = confirmedText
        confirmedText = ""
        client?.insertText(text, replacementRange: NSRange(location: NSNotFound, length: 0))
    }

    // MARK: - 候选上屏与联想协调

    func commit(index: Int, client: (any IMKTextInput)?) {
        // 异步管线（issue #149）：选词只入队，结果回来时按渐进上屏语义应用；
        // 失败用壳侧已显示候选文本兜底（见 ChaosetControllerAsync.handleEngineFailure）。
        let count = current?.candidates.count ?? 0
        if index >= 0, index < count, let cur = current {
            let pick = cur.candidates[index]
            submitSelectPrefix(index: index, text: pick.text,
                               syllables: pick.syllables.split(separator: "'").map(String.init))
        } else if index >= 0, !pendingOps.isEmpty {
            // 候选列表尚未追上按键（乐观窗口）：按下标入队，由引擎按完整输入解析；
            // 绝不让数字/空格漏进文档。
            submitSelectPrefix(index: index, text: "", syllables: [])
        } else {
            return
        }
        refresh(client)
    }

    // MARK: - 候选窗右键删除学习记录

    /// 右键「删除该词」：按候选的「词 + 音节」删除 daemon 学习数据。
    ///
    /// 约束：
    ///   - 只删学习记录，不上屏、不改文档、不结束组词（右键事件走 NSView 的
    ///     上下文菜单通道，不进 mouseDown/onSelect 路径，面板也不抢焦点）；
    ///   - 写类 IPC 不重试（重试会把「已删除」变成「未找到」，写请求不应重放）；
    ///   - 删除成功后用当前剩余拼音重新组词刷新候选（daemon 不缓存候选列表）。
    private func deleteCandidate(index: Int, client: (any IMKTextInput)?) {
        guard let cur = current, index >= 0, index < cur.candidates.count else { return }
        // 异步管线（issue #149）：删除只入队；成功后按剩余拼音重建刷新候选
        // （见 ChaosetControllerAsync 的 userDelete 应用分支）。
        submitUserDelete(cur.candidates[index], associate: false, aux: "")
    }

    /// 删除学习记录后重新组词：daemon 不缓存候选列表，reset 后重放当前剩余
    /// 拼音即可拿到最新候选。已确认段 confirmedText 是壳侧状态，刷新不影响它。
    func recompose(_ client: (any IMKTextInput)?) {
        let (_, base, text) = computeOptimistic()
        if base.isEmpty && text.isEmpty {
            current = nil
            resetEnginePipeline(keepLearning: true)
        } else {
            // 整串重建（base+text）：reset 也可能因超时未真正生效，必须显式先置为 base
            // 再追加未解码 text（双拼不二次解码）。
            resetEnginePipeline(keepLearning: true)
            submitRebuild(text, base: base)
        }
        refresh(client)
    }

    /// 联想态右键删除：删除学习记录后按当前联想来源音节重新查询续接词组；
    /// 删空则收起联想面板（不把别的词硬塞给用户）。
    private func deleteAssociateCandidate(_ pick: Candidate, client: (any IMKTextInput)?) {
        // 异步管线：删除只入队；成功后按同一联想来源音节重查续接词组
        // （见 ChaosetControllerAsync 的 userDelete 应用分支）。
        submitUserDelete(pick, associate: true, aux: associateSylls.joined(separator: "'"))
    }

    // MARK: - 联想模式

    /// 联想每页条数（与引擎 pageSize 一致，数字键 1-6 指位）。
    static let associatePageSize = 6

    /// 进入联想模式：按上屏词音节查续接词组并展示（无候选则不进入）。
    func enterAssociate(sylls: [String], client: (any IMKTextInput)?) {
        guard AssociateSetting.enabled, !sylls.isEmpty else { return }
        // 异步管线：联想词只入队；结果回来时再展示（失败保留原面板，不误关）。
        submitAssociate(sylls: sylls)
    }

    func exitAssociate() {
        associateCandidates = nil
        associateSylls = []
        associatePage = 0
        Self.hideCandidatePanel()
    }

    /// 联想翻页（- / = 键或面板折叠区）。边界页保持当前页（与组词翻页的
    /// 钳制语义一致）。
    func associateFlip(next: Bool, client: (any IMKTextInput)?) {
        guard let list = associateCandidates else { return }
        let pageCount = (list.count + Self.associatePageSize - 1) / Self.associatePageSize
        if next, associatePage + 1 < pageCount {
            associatePage += 1
        } else if !next, associatePage > 0 {
            associatePage -= 1
        }
        refresh(client)
    }

    /// 展示联想候选（数据源为续接词组而非组词状态，本地分页）。
    private func showAssociatePanel(client: (any IMKTextInput)?, candidates: [Candidate]) -> Bool {
        let pageCount = max((candidates.count + Self.associatePageSize - 1) / Self.associatePageSize, 1)
        if associatePage >= pageCount { associatePage = pageCount - 1 }
        let start = associatePage * Self.associatePageSize
        let slice = Array(candidates[start..<min(start + Self.associatePageSize, candidates.count)])
        // 联想候选同样要显示学习标记（*）：daemon 的候选条目本来就带 from_user，
        // 这里曾硬编码 false，导致 macOS 联想窗看不到「这个词我学过」
        // （2026-11-30 体验审查；Windows 一直显示）。
        let items = slice.map { CandidatePanelView.Item(text: $0.text, fromUser: $0.fromUser) }
        let screen = Self.screenForCursor(client) ?? NSScreen.main
        // 面板回调是 AppKit 回调，不是 IMK 回调：会话结束后向 IMK 要 client
        // 可能拿到悬空对象并 EXC_BAD_ACCESS（KeyRouter 的 lastClient 注释是
        // 同一约束）。这里用展示时传入的 client 刷新 lastClient，回调只读它。
        if let client { lastClient = client }
        CandidatePanelController.onSelect = { [weak self] index in
            // index 是**当前页切片**内的序号（视图按页渲染），查全局列表
            // 会错选其它页的同位词
            guard let self, index < slice.count, let client = self.lastClient else { return }
            // 异步管线：联想选词只入队，结果回来时上屏并继续联想。
            self.submitAssociateSelect(slice[index])
            self.refresh(client)
        }
        // 折叠区点击翻页（与翻页键同一逻辑）
        CandidatePanelController.onPageDown = { [weak self] in
            self?.associateFlip(next: true, client: self?.lastClient)
        }
        CandidatePanelController.onPageUp = { [weak self] in
            self?.associateFlip(next: false, client: self?.lastClient)
        }
        CandidatePanelController.onSettings = { [weak self] in
            self?.showSettingsMenu()
        }
        // 右键「删除该词」：删联想候选的学习记录后按同一联想源音节重新查询
        // （只改学习数据，不上屏、不动文档、不结束联想；见 deleteAssociateCandidate）。
        CandidatePanelController.onDelete = { [weak self] index in
            guard let self, index < slice.count else { return }
            self.deleteAssociateCandidate(slice[index], client: self.lastClient)
        }
        let ctxKey = "assoc:" + (associateSylls.joined(separator: "'")) + ":" + String(associatePage)
        return CandidatePanelController.show(
            candidates: items,
            page: associatePage,
            pageCount: pageCount,
            contextKey: ctxKey,
            originProvider: { size in
                Self.candidateOrigin(size: size, client: client, screen: screen)
            }
        )
    }

    // MARK: - 设置（候选栏齿轮入口，微信输入法交互参考）

    /// 齿轮点击 → 拉起 Slint 统一设置中心（chaoset-settings，三端同一个设置
    /// 中心；参考市面输入法，入口不止一个勾选框而是完整设置面板）。macOS 壳
    /// 不再有旧版 AppKit 设置窗：找不到/启动失败由 SettingsLauncher 弹窗报错。
    private func showSettingsMenu() {
        SettingsLauncher.open()
    }

    // MARK: - 标准输入法菜单（IMKInputController.menu()）

    /// 系统输入法菜单（输入源菜单）：中英切换 / 打开设置… / 关于 Chaoset 输入法。
    /// menu() 会被系统在绘制菜单时反复调用：这里只读状态并构建菜单，不访问 client、
    /// 不拉起进程、不重置管线；真正动作只在点击后执行（与 Windows 托盘右键菜单同口径）。
    override func menu() -> NSMenu! {
        let english = ModeState.english(bundleId: currentBundleId)
        let menu = NSMenu(title: "Chaoset")
        let toggle = NSMenuItem(
            title: english ? "切换到中文模式" : "切换到英文模式",
            action: #selector(toggleModeFromMenu(_:)), keyEquivalent: "")
        toggle.target = self
        menu.addItem(toggle)
        menu.addItem(.separator())
        let settings = NSMenuItem(
            title: "打开设置…", action: #selector(openSettingsFromMenu(_:)), keyEquivalent: "")
        settings.target = self
        menu.addItem(settings)
        let about = NSMenuItem(
            title: "关于 Chaoset 输入法", action: #selector(openAboutFromMenu(_:)), keyEquivalent: "")
        about.target = self
        menu.addItem(about)
        return menu
    }

    /// 菜单「中英切换」：与 Shift 空按同一语义（切换当前作用域状态、收起联想、
    /// 丢弃在飞组词、已确认段落盘、弹模式提示）。
    @objc func toggleModeFromMenu(_ sender: Any?) {
        let client: (any IMKTextInput)? = lastClient ?? self.client()
        toggleEnglishMode(client: client)
    }

    /// 中英切换唯一语义入口（Shift 空按与输入法菜单共用）：写当前作用域状态、
    /// 切到英文时收起联想、丢弃在飞组词、已确认段落盘、弹模式提示并刷新。
    @discardableResult
    func toggleEnglishMode(client: (any IMKTextInput)?) -> Bool {
        let nextEnglish = ModeState.toggle(bundleId: currentBundleId)
        if nextEnglish {
            exitAssociate()
        }
        // 异步管线：本地立即丢弃组词并让引擎复位（不等待）。
        if isComposingOptimistic() || hasDpPending() || !pendingOps.isEmpty {
            resetEnginePipeline(keepLearning: true)
        }
        current = nil
        // 已确认段随模式切换落盘：用户确认过的字不能丢。
        flushConfirmed(client)
        showToast(nextEnglish ? "英文模式" : "中文模式", client: client)
        refresh(client)
        return nextEnglish
    }

    /// 菜单「打开设置…」：统一设置中心默认输入页（与候选栏齿轮同入口）。
    @objc func openSettingsFromMenu(_ sender: Any?) {
        SettingsLauncher.open(page: .input)
    }

    /// 菜单「关于 Chaoset 输入法」：直达统一设置中心关于页（--page about）。
    @objc func openAboutFromMenu(_ sender: Any?) {
        SettingsLauncher.open(page: .about)
    }

    // MARK: - 预编辑分层样式（与 Windows TF_DISPLAYATTRIBUTE 同值）

    /// 品牌蓝 #0066EB（与候选选中胶囊 / Windows 显示属性同值）。
    static let preeditAccent = NSColor(srgbRed: 0, green: 102.0 / 255.0, blue: 235.0 / 255.0, alpha: 1)

    /// 预编辑富文本：已确认段＝宿主默认正文色 + 品牌蓝实线下划线；剩余拼音＝品牌蓝文字 +
    /// 品牌蓝点状下划线。宿主不认识富文本属性时会退回系统自带标记下划线，不影响提交。
    static func preeditAttributedString(confirmed: String, pinyin: String) -> NSAttributedString {
        let out = NSMutableAttributedString()
        if !confirmed.isEmpty {
            out.append(NSAttributedString(string: confirmed, attributes: [
                .underlineStyle: NSUnderlineStyle.single.rawValue,
                .underlineColor: preeditAccent,
            ]))
        }
        if !pinyin.isEmpty {
            out.append(NSAttributedString(string: pinyin, attributes: [
                .foregroundColor: preeditAccent,
                .underlineStyle: NSUnderlineStyle.single.rawValue | NSUnderlineStyle.patternDot.rawValue,
                .underlineColor: preeditAccent,
            ]))
        }
        return out
    }

    // MARK: - 展示

    /// 在光标附近短暂显示模式提示（中英切换反馈，三端统一）；
    /// 光标矩形取不到时退回鼠标位置。
    func showToast(_ text: String, client: (any IMKTextInput)?) {
        Self.lastToastTextForTests = text
        let size = ModeToastView.size(for: text)
        let origin = Self.candidateOrigin(size: size, client: client, screen: Self.screenForCursor(client))
        ModeToastController.show(text: text, topLeft: origin)
    }

    func refresh(_ client: (any IMKTextInput)?) {
        // 候选窗/联想一旦出现，本实例就是进程级焦点守卫要收尾的对象。
        Self.noteActive(self)
        // 组词开始即退出联想（新输入或双拼暂存优先级高于迟到的联想展示）
        if isComposingOptimistic() || hasDpPending() {
            associateCandidates = nil
        }
        // 联想模式：候选窗展示续接词组
        if let assoc = associateCandidates, !assoc.isEmpty {
            if showAssociatePanel(client: client, candidates: assoc) {
                return
            }
        }
        // 预编辑 = 已确认段（渐进上屏的已选字）+ 剩余拼音：二者同属一条
        // marked 区，整条组词结束才落盘。壳对文档只做两类操作——
        // setMarkedText 更新（与逐键输入同原语）与 insertText 终态落盘
        // （与整句上屏同原语），不存在「组词中写正文」这一易碎操作。
        // 预编辑 = 已确认段 + 乐观组词态（最后一次已应用 Comp + 未应用输入/退格）：
        // 按键必须立即显示，不能等引擎结果回来。
        let remaining = optimisticComp()?.preedit ?? ""
        let marked = confirmedText + remaining
        if marked.isEmpty {
            // 组词结束：收掉客户端里的标记区（in-place 预编辑）。
            clearMarkedText(client)
        } else {
            // 预编辑分层（docs/ui-parity.md「预编辑分层样式」）：已确认段与剩余拼音
            // 用富文本属性区分；selectionRange 仍在整串末尾（(length,0) 而非全选，
            // 避免部分客户端把后续输入当成「替换整个选区」、退格连带删掉已上屏内容）。
            client?.setMarkedText(
                Self.preeditAttributedString(confirmed: confirmedText, pinyin: remaining),
                selectionRange: NSRange(location: (marked as NSString).length, length: 0),
                replacementRange: NSRange(location: NSNotFound, length: 0)
            )
        }
        // 候选区显示策略：已有真实候选时在飞期间保持展示旧候选；仅首屏无候选
        // 且等待超过 100ms 宽限期时才展示单条平静 `...` 占位（继承上次宽高）。
        let composingNow = isComposingOptimistic() || hasDpPending()
        let hasAppliedCandidates = !(current?.candidates.isEmpty ?? true)
        // stale-while-revalidate：已有可展示的已应用候选时，请求在飞期间继续展示旧候选，
        // 不闪 `...`、不清空、不塌高度；仅在本组词尚无候选可展示、且在飞超过 100ms
        // 宽限期时才展示单条平静 `...` 占位。
        if isLoadingCandidates, composingNow, !hasAppliedCandidates, pendingLoadingGraceElapsed() {
            if showNativeLoadingPanel(client: client) {
                candidateWindow?.hide()
                return
            }
        }
        // 候选来自最后一次已应用结果；无候选时仅在管线空闲后隐藏（防止慢响应前闪烁关闭）。
        let hasCandidates = !(current?.candidates.isEmpty ?? true)
        if !hasCandidates {
            if pendingOps.isEmpty {
                exitAssociate()
                candidateWindow?.hide()
            }
            return
        }
        // 原生候选窗优先（壳内 AppKit 自绘）；失败回退 IMKCandidates
        if showNativePanel(client: client) {
            candidateWindow?.hide()
            return
        }
        if let window = ensureCandidateWindow() {
            window.update()
        }
    }

    // ---- 原生候选窗面板（CandidatePanel.swift：壳内 AppKit 自绘） ----

    // 全进程共用一个候选窗面板：IMK 会为不同客户端/输入上下文创建多个控制器
    // 实例，若每个实例各持有一个 NSPanel，而会话结束时系统只发
    // commitComposition:（点击文本框外）而没有 deactivateServer:，旧面板就会
    // 永远留在屏幕上、点不掉也关不掉（2026-10-21 实测同时残留多个候选窗）。
    // 改为共用面板 + 在全部会话结束路径收起，保证任何时刻最多一个可见候选窗。
    // 面板单例与绘制在 CandidatePanel.swift，此处只做数据组装与定位。

    // 候选窗与光标行的间距（pt）：太贴会压住行下沿的下伸部，太远又像飘着。
    private static let candidateGap: CGFloat = 6

    private static func hideCandidatePanel() {
        CandidatePanelController.hide()
    }

    /// 在飞等待期间显示单个平静 `"..."` 占位；保留面板先前的宽度。
    private func showNativeLoadingPanel(client: (any IMKTextInput)?) -> Bool {
        let screen = Self.screenForCursor(client) ?? NSScreen.main
        CandidatePanelController.onSelect = nil
        CandidatePanelController.onPageDown = nil
        CandidatePanelController.onPageUp = nil
        CandidatePanelController.onSettings = { [weak self] in
            self?.showSettingsMenu()
        }
        CandidatePanelController.onDelete = nil
        return CandidatePanelController.showLoading { size in
            Self.candidateOrigin(size: size, client: client, screen: screen)
        }
    }

    /// 显示壳内原生候选窗；返回 false 表示不可用（回退 IMKCandidates）。
    /// client 用于取插入点矩形，取不到时退回鼠标位置。
    private func showNativePanel(client: (any IMKTextInput)?) -> Bool {
        guard let cur = current, !cur.candidates.isEmpty else {
            exitAssociate()
            return false
        }
        let items = cur.candidates.map { CandidatePanelView.Item(text: $0.text, fromUser: $0.fromUser) }
        let screen = Self.screenForCursor(client) ?? NSScreen.main
        // 面板回调是 AppKit 回调，不是 IMK 回调：只读 lastClient，绝不再向
        // IMK 要 client（会话结束后会 EXC_BAD_ACCESS）。
        if let client { lastClient = client }
        // 点击候选 → 选词上屏。weak self：IMK 每个输入上下文建/销 Controller，
        // 不得让静态面板的闭包延长已结束会话的实例生命周期。
        CandidatePanelController.onSelect = { [weak self] index in
            guard let self, let client = self.lastClient else { return }
            self.commit(index: index, client: client)
        }
        // 点击折叠区 → 翻下一页（与 = / ] 键等效；daemon 对边界页钳制）
        CandidatePanelController.onPageDown = { [weak self] in
            guard let self, let client = self.lastClient else { return }
            // 异步管线：翻页只入队（daemon 对边界页钳制），失败保持当前页不动。
            self.submitPage(next: true)
            self.refresh(client)
        }
        // 末页折叠区箭头变 ⌃：点击翻上一页（与 - / [ 键等效）
        CandidatePanelController.onPageUp = { [weak self] in
            guard let self, let client = self.lastClient else { return }
            self.submitPage(next: false)
            self.refresh(client)
        }
        // 候选栏齿轮 → Slint 统一设置中心（微信输入法交互参考）
        CandidatePanelController.onSettings = { [weak self] in
            self?.showSettingsMenu()
        }
        // 右键「删除该词」：按候选「词 + 音节」删学习记录后重新组词
        // （只改学习数据，不上屏、不动文档、不结束组词；见 deleteCandidate）。
        CandidatePanelController.onDelete = { [weak self] index in
            guard let self, let client = self.lastClient else { return }
            self.deleteCandidate(index: index, client: client)
        }
        let ctxKey = "comp:" + cur.input + ":" + String(cur.page)
        return CandidatePanelController.show(
            candidates: items,
            page: cur.page,
            pageCount: cur.pageCount,
            contextKey: ctxKey,
            originProvider: { size in
                Self.candidateOrigin(size: size, client: client, screen: screen)
            }
        )
    }

    // MARK: - 候选窗定位（跟随光标、不遮挡正在输入的行）

    /// 取插入点矩形（屏幕坐标）。IMK 的 attributesForCharacterIndex:lineHeightRectangle:
    /// 返回"宽 1px、高为行高"的矩形；index=0 表示取当前选区（无内联会话时）。
    /// 取不到或返回异常值时返回 nil（调用方退回鼠标位置）。
    private static func caretRect(client: (any IMKTextInput)?) -> NSRect? {
        guard let client else { return nil }
        var rect = NSRect.zero
        _ = client.attributes(forCharacterIndex: 0, lineHeightRectangle: &rect)
        // 全零 / 非有限值 / 尺寸不合理都视为"取不到"：某些客户端会返回零矩形，
        // 直接拿来定位会把候选窗丢到屏幕左下角。
        guard rect.origin.x.isFinite, rect.origin.y.isFinite,
              rect.size.width.isFinite, rect.size.height.isFinite,
              rect.size.height > 0, rect.size.height < 1000,
              !(rect.origin.x == 0 && rect.origin.y == 0) else {
            return nil
        }
        return rect
    }

    /// 候选窗左上角坐标：优先放光标行**下方**，下方空间不足放**上方**，
    /// 最后用屏幕可见区域钳制，保证整块候选窗都在屏内。
    private static func candidateOrigin(size: NSSize, client: (any IMKTextInput)?,
                                        screen: NSScreen?) -> NSPoint {
        let visible = (screen ?? NSScreen.main)?.visibleFrame ?? NSRect(x: 0, y: 0, width: 1440, height: 900)
        guard let caret = caretRect(client: client) else {
            // 兜底：光标矩形取不到时才退回鼠标位置（旧行为）
            let mouse = NSEvent.mouseLocation
            return clampTopLeft(NSPoint(x: mouse.x + 8, y: mouse.y - 4), size: size, in: visible)
        }
        // 下方：面板顶边在光标行底边之下 gap；上方：面板底边在光标行顶边之上 gap。
        let below = caret.minY - candidateGap            // 顶边 y（向下生长）
        let above = caret.maxY + candidateGap + size.height // 顶边 y（向上放时顶边更高）
        // 空间判断用「放得下整块」为判据：下方剩余 = caret.minY - visible.minY
        let spaceBelow = caret.minY - visible.minY
        let spaceAbove = visible.maxY - caret.maxY
        var top = below
        if spaceBelow < size.height + candidateGap && spaceAbove > spaceBelow {
            top = above
        }
        return clampTopLeft(NSPoint(x: caret.minX, y: top), size: size, in: visible)
    }

    /// 把面板左上角钳制到屏幕可见区域内（不超出左右与上下边界）。
    private static func clampTopLeft(_ topLeft: NSPoint, size: NSSize, in visible: NSRect) -> NSPoint {
        var x = topLeft.x
        var top = topLeft.y
        // 左边越界 → 贴左边；右边越界 → 右移（优先保持左侧对齐光标起点）
        if x + size.width > visible.maxX { x = visible.maxX - size.width }
        if x < visible.minX { x = visible.minX }
        // 顶边越界 → 下拉；底边越界 → 上推
        if top > visible.maxY { top = visible.maxY }
        if top - size.height < visible.minY { top = visible.minY + size.height }
        return NSPoint(x: x, y: top)
    }

    /// 光标所在屏幕：按插入点矩形中心点找屏幕，取不到用鼠标所在屏幕。
    private static func screenForCursor(_ client: (any IMKTextInput)?) -> NSScreen? {
        if let caret = caretRect(client: client),
           let hit = NSScreen.screens.first(where: { $0.frame.contains(NSPoint(x: caret.midX, y: caret.midY)) }) {
            return hit
        }
        let mouse = NSEvent.mouseLocation
        return NSScreen.screens.first(where: { $0.frame.contains(mouse) }) ?? NSScreen.main
    }

    // MARK: - IMKCandidates 数据源

    override func candidates(_ sender: Any!) -> [Any]! {
        current?.candidates.map(\.text) ?? []
    }

    override func candidateSelected(_ candidateString: NSAttributedString!) {
        let text = candidateString.string
        guard let list = current?.candidates,
              let idx = list.firstIndex(where: { $0.text == text }),
              let client = self.client() else { return }
        commit(index: idx, client: client)
    }

    // MARK: - 生命周期

    // 输入会话被提交（点击文本框外、切换应用/输入法时系统调用）：必须清空
    // 会话状态并收起候选窗，保证候选面板从屏幕彻底消失且不影响焦点。
    override func commitComposition(_ sender: Any!) {
        // 宿主要求结束本次输入会话（点击文本框外/切换应用）：已确认段先落盘
        //（用户确认过的字不能丢；旧实现里这些段早已在文档，净效果一致），
        // 剩余拼音丢弃。
        endSession(client: self.client())
    }

    override func activateServer(_ sender: Any!) {
        // 新的输入上下文：先收掉上一个上下文可能残留的候选窗，并丢弃上一个
        // 上下文遗留的组词状态。若不清，切到本输入法后的首次按键会带着旧
        // 会话的 preedit 去和 daemon 组词，表现为「刚切换过来就打错字」。
        // 这里不调 daemon（reset 只请求 daemon 重置会话，代价一次 IPC）；
        // 直接丢弃本地状态即可——daemon 侧会话按连接维护，新连接本就是空的。
        // 已确认段缓冲同样不得带入：此时写入会插进**新的**输入上下文。
        // 异步管线的连接是长驻的（不再每次新建连接）：上一上下文残留的组词
        // 会话必须显式复位，否则新上下文首键会带着旧 preedit 去组词。
        resetEnginePipeline(keepLearning: false)
        current = nil
        confirmedText = ""
        exitAssociate()
        Self.hideCandidatePanel()
        ModeToastController.hide()
        candidateWindow?.hide()
        // 从其他输入法切换到本输入法时显示当前中英状态（首次激活也算）：
        // 刚在文本框之间点转（毫秒级间隔）不重复弹，见 shouldShowModeToastOnActivate。
        // sender 即本次激活的客户端，先到先得地在收尾之后再弹（上面刚 hide 过）。
        if Self.shouldShowModeToastOnActivate(now: Self.modeSwitchToastClock()) {
            showToast(enMode ? "英文模式" : "中文模式",
                      client: sender as? any IMKTextInput)
        }
    }

    // MARK: - 焦点离开即结束会话（候选窗没有特权）

    // 候选窗只是一个普通弹出窗口：用户切到别处（Cmd+Tab / Dock / 点击别的应用、
    // 切换 Space、面板失键）时它必须消失，候选与输入一并清掉，不能留在别的
    // 应用上面截走鼠标。IMK 只在「客户端文本焦点变化」时回调 commitComposition /
    // deactivateServer；应用切换、Space 切换与联想态（没有 marked text）都不会
    // 触发它们，面板因此会一直浮在新应用上。这里用进程级 NSWorkspace 通知补上，
    // 语义与 Windows OnSetFocus(FALSE)、Linux focus_out 一致：已确认段落盘，
    // 剩余拼音丢弃，联想退出，面板/提示收起。

    /// 当前持有候选窗（组词中或联想中）的控制器。IMK 为每个输入上下文各建一个
    /// 实例，进程级焦点通知只需要交给这一个（refresh 入口登记）。
    static weak var activeController: ChaosetController?
    private static var focusGuardInstalled = false

    /// 最近一次「切走本输入法」的时刻（process uptime 秒）：deactivateServer /
    /// commitComposition / 焦点收尾时记录。activateServer 用它区分「刚在
    /// 两个文本框之间点转」（间隔毫秒级，不弹模式提示）与「从其他输入法
    /// 切回本输入法」（间隔为人工操作量级，须显示当前中英状态——macOS
    /// 没有托盘指示器，不弹提示用户根本无从得知当前模式）。
    /// nil = 进程启动后从未切走过（首次激活也算切换到本输入法）。
    static var lastSwitchAwayUptime: TimeInterval?
    /// 时钟注入（单测用假时钟驱动上面的间隔判定；生产即 systemUptime）。
    static var modeSwitchToastClock: () -> TimeInterval = { ProcessInfo.processInfo.systemUptime }
    /// 最近一次 showToast 的文案（单测观测出口；生产不读）。
    static var lastToastTextForTests: String?

    static func noteSwitchAway() {
        lastSwitchAwayUptime = modeSwitchToastClock()
    }

    /// 本次激活是否应弹中英模式提示：首次激活、或离开本输入法超过阈值后回来。
    static func shouldShowModeToastOnActivate(now: TimeInterval) -> Bool {
        guard let away = lastSwitchAwayUptime else { return true }
        return now - away >= 0.3
    }

    /// 登记为活动控制器，并确保进程级焦点守卫只安装一次。
    static func noteActive(_ controller: ChaosetController) {
        activeController = controller
        installFocusGuardIfNeeded()
    }

    private static func installFocusGuardIfNeeded() {
        guard !focusGuardInstalled else { return }
        focusGuardInstalled = true
        let center = NSWorkspace.shared.notificationCenter
        center.addObserver(
            forName: NSWorkspace.didActivateApplicationNotification, object: nil, queue: .main
        ) { note in
            let app = note.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication
            handleFocusLossSignal(pid: app?.processIdentifier ?? -1)
        }
        center.addObserver(
            forName: NSWorkspace.activeSpaceDidChangeNotification, object: nil, queue: .main
        ) { _ in handleFocusLossSignal(pid: nil) }
        // 面板若曾成为 key 窗口（becomesKeyOnlyIfNeeded 的兜底），失键即结束会话。
        CandidatePanelController.onResignKey = { activeController?.abandonSessionOnFocusLoss() }
    }

    /// 焦点离开信号的统一入口（单测直接驱动，模拟通知）：`pid` 为刚激活的应用，
    /// 自己进程激活（面板 nonactivating，理论上不会）忽略；`nil` = Space 切换。
    static func handleFocusLossSignal(pid: pid_t?) {
        if let pid, pid == ProcessInfo.processInfo.processIdentifier { return }
        activeController?.abandonSessionOnFocusLoss()
    }

    /// 焦点离开的收尾：与 commitComposition 同语义（已确认段落盘、剩余拼音丢弃、
    /// 联想退出、面板与提示收起）；没有待收尾的状态时什么都不做。客户端取最近一次
    /// 按键事件带来的（焦点通知不是 IMK 回调，不向 IMK 重新要 client）。
    func abandonSessionOnFocusLoss() {
        // 组词态（含乐观首键/双拼暂存键）与联想态都可能是收尾对象：按本地状态判，不看引擎返回值。
        // 在飞的引擎操作与失联态同样要收尾：乐观输入可能已被退格回放删空，但 pendingOps 里的
        // 退格/重建还没回来（Windows 的 retireUiCompletely 也看 pendingOps_），否则面板与定时器留下。
        guard isComposingOptimistic() || hasDpPending() || associateCandidates != nil || !confirmedText.isEmpty
            || !pendingOps.isEmpty || engineLost else { return }
        endSession(client: lastClient)
        // 候选与输入一并清掉：客户端里的 marked 区也要收掉（走 clearMarkedText 的
        // 忽略空插入兜底），否则下划线拼音会留在文档里。
        refresh(lastClient)
    }

    /// 会话结束的公共收尾（commitComposition / 焦点离开共用）。
    private func endSession(client: (any IMKTextInput)?) {
        Self.noteSwitchAway()
        flushConfirmed(client)
        // 异步管线：作废在飞结果（纪元递增）并让引擎重置会话；不等待。
        resetEnginePipeline(keepLearning: false)
        current = nil
        exitAssociate()
        Self.hideCandidatePanel()
        ModeToastController.hide()
        candidateWindow?.hide()
    }

    override func deactivateServer(_ sender: Any!) {
        // 切换输入法或失去焦点时：已确认段先落盘（同一上下文内允许最后一次
        // 插入；旧实现里这些段早已在文档，净效果一致），剩余拼音丢弃。
        // 异步管线：只入队 reset，绝不等待 daemon —— 保证 WindowServer 与系统
        // 输入法切换 HUD 丝滑无卡顿。
        Self.noteSwitchAway()
        flushConfirmed(self.client())
        resetEnginePipeline(keepLearning: false)
        current = nil
        exitAssociate()
        Self.hideCandidatePanel()
        ModeToastController.hide()
        candidateWindow?.hide()
    }

    deinit {
        // deinit 拿不到 client，无法补写已确认段；正常路径 deactivateServer /
        // commitComposition 已先行落盘，这里只兜底清理 UI 与定时器。
        stopEngineLostTimer()
        cancelLoadingGraceTimer()
        exitAssociate()
        Self.hideCandidatePanel()
        ModeToastController.hide()
        candidateWindow?.hide()
    }
}
