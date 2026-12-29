import AppKit
import InputMethodKit

// ChaosetControllerAsync.swift：macOS 壳的异步引擎管线接入层（issue #149）。
//
// 负责：乐观组词态（最后已应用 Comp + 未应用输入/退格回放）、操作入队、结果按
// seq 应用、失败兜底与失联宽限、以及测试用的 settle。按键路由在 KeyRouter.swift，
// 候选窗/会话生命周期在 ChaosetController.swift。

extension ChaosetController {

    // MARK: - 乐观组词态

    /// 最后一次已应用组词态 + 未应用输入/退格的回放。
    /// 只回放会改变预编辑的操作：翻页/选词/标点在结果回来前不改变预编辑。
    /// 按音节退格同样本地回放（与 Windows/Linux 一致，见 backspaceLocally）。
    func computeOptimistic() -> (disp: Comp?, base: String, text: String) {
        guard !pendingOps.isEmpty else {
            return (current, current?.input ?? "", current?.dpPending ?? "")
        }
        var disp = current ?? Comp(input: "", preedit: "", candidates: [], page: 0, pageCount: 1)
        var pending = disp.dpPending
        var unappliedPreedit = ""
        let shuangpin = !shuangpinScheme.isEmpty
        for op in pendingOps {
            switch op.kind {
            case .input:
                pending += op.text
                unappliedPreedit += op.text
            case .backspace:
                backspaceLocally(&disp, &pending, shuangpin: shuangpin, bySyllable: false)
                if !unappliedPreedit.isEmpty { unappliedPreedit.removeLast() }
            case .backspaceWord:
                backspaceLocally(&disp, &pending, shuangpin: shuangpin, bySyllable: true)
                if !unappliedPreedit.isEmpty { unappliedPreedit.removeLast() }
            default:
                break
            }
        }
        let base = disp.input
        let text = pending
        // 引擎可能不产生与原始输入逐字符一致的 preedit（会插音节分隔符）；
        // 未应用按键直接拼在已应用 input/preedit 末尾，仅用于乐观显示与非空判断。
        disp.input += unappliedPreedit
        disp.preedit += unappliedPreedit
        return (disp, base, text)
    }

    func optimisticComp() -> Comp? { computeOptimistic().disp }

    func hasDpPending() -> Bool {
        let (_, base, text) = computeOptimistic()
        return !text.isEmpty && base.isEmpty && optimisticInput().isEmpty
    }

    /// 本地回退一格（不依赖引擎，乐观预编辑回放用）。与 Windows
    /// tip_desync.cpp / Linux async_pipeline.cpp 的 backspaceLocally 同语义：
    /// pending 非空时退最近一键；否则退 comp.input 末尾——全拼逐字符
    ///（bySyllable 时按预编辑末段整段），双拼恒按末段（已解码音节）。
    /// comp.preedit 同步裁掉对应部分，仅用于乐观显示；结果回来仍以引擎为准。
    private func backspaceLocally(_ comp: inout Comp, _ pending: inout String,
                                  shuangpin: Bool, bySyllable: Bool) {
        if !pending.isEmpty {
            pending.removeLast()
            return
        }
        if comp.input.isEmpty { return }
        if !shuangpin && !bySyllable {
            let removedSeparator = comp.input.hasSuffix("'")
            comp.input.removeLast()
            if comp.preedit.isEmpty { return }
            comp.preedit.removeLast()
            if comp.input.isEmpty {
                comp.preedit = ""
                return
            }
            // 末段被删空：连同引擎补的分隔符一起去掉（用户自己敲的分隔符保留）。
            if !removedSeparator, comp.preedit.count >= 2, comp.preedit.hasSuffix("'"),
               !comp.input.hasSuffix("'") {
                comp.preedit.removeLast()
            }
            return
        }
        let sep = comp.preedit.lastIndex(of: "'")
        let seg = sep == nil ? comp.preedit : String(comp.preedit[comp.preedit.index(after: sep!)...])
        if seg.isEmpty { return }
        if comp.input.count >= seg.count { comp.input.removeLast(seg.count) }
        comp.preedit = sep == nil ? "" : String(comp.preedit[..<sep!])
    }

    func optimisticInput() -> String { optimisticComp()?.input ?? "" }

    /// 组词中 = 引擎已确认的输入串或仍在飞的按键（乐观）。
    func isComposingOptimistic() -> Bool { !(optimisticComp()?.input.isEmpty ?? true) }

    /// 是否有影响候选结果的异步请求正在等待 daemon 返回（input/rebuild/退格/翻页）。
    var isLoadingCandidates: Bool {
        pendingOps.contains {
            switch $0.kind {
            case .input, .rebuild, .backspace, .backspaceWord, .nextPage, .prevPage:
                return true
            default:
                return false
            }
        }
    }

    /// 组词类操作：只有它们经 `submitOp` 进入 `pendingOps`，也只有它们的结果能按 seq
    /// 弹出乐观项（非组词操作走 `submitNonComposingOp`，见 handleEngineResult）。
    static func isComposingOp(_ kind: EngineOpKind) -> Bool {
        switch kind {
        case .input, .rebuild, .backspace, .backspaceWord, .nextPage, .prevPage, .selectPrefix, .punct:
            return true
        case .associate, .associateSelect, .userDelete, .reset, .resetComposition, .probe:
            return false
        }
    }

    // MARK: - 入队

    /// 首屏 loading 占位的 100ms 宽限期：已有真实候选时从不显示占位，只有尚无候选可展示
    /// 且在飞请求超过宽限期时才显示 `...`，避免每次击键都闪一次占位。
    func pendingLoadingGraceElapsed(_ grace: TimeInterval = 0.10) -> Bool {
        pendingSince <= 0 || ProcessInfo.processInfo.systemUptime - pendingSince >= grace
    }

    /// 首屏无候选时挂一次性 100ms 定时器：到点若仍在等首批候选则重绘一次 `...`（非周期、无阻塞）。
    func scheduleLoadingGraceTimerIfNeeded() {
        guard loadingGraceTimer == nil, pendingSince > 0, (current?.candidates.isEmpty ?? true) else { return }
        loadingGraceTimer = Timer.scheduledTimer(withTimeInterval: 0.10, repeats: false) { [weak self] _ in
            guard let self else { return }
            self.loadingGraceTimer = nil
            let composingNow = self.isComposingOptimistic() || self.hasDpPending()
            let hasAppliedCandidates = !(self.current?.candidates.isEmpty ?? true)
            if self.isLoadingCandidates, composingNow, !hasAppliedCandidates {
                self.refresh(self.lastClient)
            }
        }
    }

    func cancelLoadingGraceTimer() {
        loadingGraceTimer?.invalidate()
        loadingGraceTimer = nil
    }

    func submitOp(_ op: EngineOp) {
        var op = op
        engineSeq += 1
        op.seq = engineSeq
        op.epoch = engineEpoch
        if pendingOps.count == 0 { pendingSince = ProcessInfo.processInfo.systemUptime }
        pendingOps.append(op)
        scheduleLoadingGraceTimerIfNeeded()
        pipeline.submit(op) { [weak self] result in
            self?.handleEngineResult(result)
        }
    }

    func submitNonComposingOp(_ op: EngineOp) {
        var op = op
        engineSeq += 1
        op.seq = engineSeq
        op.epoch = engineEpoch
        pipeline.submit(op) { [weak self] result in
            self?.handleEngineResult(result)
        }
    }

    func submitInput(_ text: String) {
        var op = EngineOp(kind: .input)
        op.text = text
        submitOp(op)
    }

    func submitBackspace() { submitOp(EngineOp(kind: .backspace)) }

    func submitBackspaceWord() { submitOp(EngineOp(kind: .backspaceWord)) }

    func submitPage(next: Bool) { submitOp(EngineOp(kind: next ? .nextPage : .prevPage)) }

    func submitPunct(_ key: String) {
        var op = EngineOp(kind: .punct)
        op.text = key
        submitOp(op)
    }

    /// 空组词标点专用入口：文本已在按键当下同步上屏（insertedLocally），
    /// 这里入队的 punct 只为让 daemon 做会话同步/学习与引号配对并行推进，
    /// 结果应用见 applyEngineSuccess 的 insertedLocally 分支（不再二次上屏）。
    func submitPunctInsertedLocally(_ key: String) {
        var op = EngineOp(kind: .punct)
        op.text = key
        op.insertedLocally = true
        submitOp(op)
    }

    /// 壳侧中文标点输出镜像（与引擎 punct.rs 的 PunctState::process 逐项同口径）：
    /// 查表输出全角标点，引号按开闭交替并翻转镜像状态。
    /// 调用方在每个标点键上都调用一次（组词中只为推进配对镜像、输出弃用，
    /// 输出仍以 daemon 结果为准；空组词时输出即同步上屏文本）。
    /// daemon 侧的对应翻转发生在 punct op 被执行时，与这里按键顺序一致；
    /// 仅当 daemon 不可达导致 punct op 失败时镜像会与 daemon 漂移一个引号
    /// ——会话全复位时两边同时清零，窗口仅限「daemon 断连期间敲过引号」。
    func localPunctText(_ key: String) -> String {
        switch key {
        case ",": return "，"
        case ".": return "。"
        case ";": return "；"
        case ":": return "："
        case "?": return "？"
        case "!": return "！"
        case "(": return "（"
        case ")": return "）"
        case "[": return "【"
        case "]": return "】"
        case "<": return "《"
        case ">": return "》"
        case "\\": return "、"
        case "~": return "～"
        case "^": return "……"
        case "\"":
            let out = punctDoubleQuoteOpen ? "”" : "“"
            punctDoubleQuoteOpen.toggle()
            return out
        case "'":
            let out = punctSingleQuoteOpen ? "’" : "‘"
            punctSingleQuoteOpen.toggle()
            return out
        default:
            return key
        }
    }

    func submitRebuild(_ text: String, base: String = "") {
        var op = EngineOp(kind: .rebuild)
        op.base = base
        op.text = text
        submitOp(op)
    }

    func submitSelectPrefix(index: Int, text: String, syllables: [String]) {
        var op = EngineOp(kind: .selectPrefix)
        op.index = index
        op.text = text
        op.syllables = syllables
        submitOp(op)
    }

    func submitAssociate(sylls: [String]) {
        var op = EngineOp(kind: .associate)
        op.syllables = sylls
        submitNonComposingOp(op)
    }

    func submitAssociateSelect(_ pick: Candidate) {
        var op = EngineOp(kind: .associateSelect)
        op.text = pick.text
        op.syllables = pick.syllables.split(separator: "'").map(String.init)
        submitNonComposingOp(op)
    }

    func submitUserDelete(_ pick: Candidate, associate: Bool, aux: String) {
        var op = EngineOp(kind: .userDelete)
        op.text = pick.text
        op.syllables = pick.syllables.split(separator: "'").map(String.init)
        op.associate = associate
        op.aux = aux
        submitNonComposingOp(op)
    }

    // MARK: - 管线复位

    func startEngineLostTimer() {
        guard engineLostTimer == nil else { return }
        engineLostTimer = Timer.scheduledTimer(withTimeInterval: 0.1, repeats: true) { [weak self] _ in
            self?.onEngineLostTimerTick()
        }
    }

    func stopEngineLostTimer() {
        engineLostTimer?.invalidate()
        engineLostTimer = nil
    }

    private func onEngineLostTimerTick() {
        guard engineLost else {
            stopEngineLostTimer()
            return
        }
        // 看门狗保障 daemon 存活：保持节流重建直到连回，不再做 2s 自动上屏原始串。
        scheduleRebuild()
    }

    /// 失焦/取消/会话结束：纪元递增（旧结果丢弃）+ 清空乐观项 + 让引擎复位。
    /// keepLearning=false 用 reset（会话结束，连学习上下文一起丢）；true 用
    /// resetComposition（还会继续打字，保留 prev/history 的 bigram 加成）。
    func resetEnginePipeline(keepLearning: Bool) {
        engineEpoch += 1
        pendingOps.removeAll()
        pendingSince = 0
        cancelLoadingGraceTimer()
        current?.dpPending = ""
        if !keepLearning {
            // 会话全复位与 daemon Session::reset 同步清引号配对镜像；
            // 只丢组词（keepLearning）的复位不清，跨组词配对才成立。
            punctDoubleQuoteOpen = false
            punctSingleQuoteOpen = false
        }
        engineLost = false
        lastRebuildAt = 0
        stopEngineLostTimer()
        engineSeq += 1
        var op = EngineOp(kind: keepLearning ? .resetComposition : .reset)
        op.seq = engineSeq
        op.epoch = engineEpoch
        pipeline.submit(op) { [weak self] result in
            self?.handleEngineResult(result)
        }
    }

    /// 显式选词/标点已在本地兜底上屏后，引擎侧状态不可信：作废在飞结果，
    /// 用本地剩余输入整串重建（不含刚上屏的内容）。
    func restartEngineFromLocalState() {
        let (_, base, text) = computeOptimistic()
        current = nil
        confirmedText = ""
        resetEnginePipeline(keepLearning: true)
        if !base.isEmpty || !text.isEmpty { submitRebuild(text, base: base) }
    }

    static func consumePrefixFallback(input: String, syllables: [String]) -> String {
        guard !input.isEmpty, !syllables.isEmpty else { return "" }
        func eq(_ a: Character, _ b: Character) -> Bool {
            let ca = a.lowercased() == "v" ? "u" : a.lowercased()
            let cb = b.lowercased() == "v" ? "u" : b.lowercased()
            return ca == cb
        }
        let chars = Array(input)
        var pos = 0
        for syl in syllables {
            while pos < chars.count && chars[pos] == "'" { pos += 1 }
            let sc = Array(syl)
            guard pos < chars.count, let first = sc.first, eq(chars[pos], first) else { return "" }
            var j = 0
            while pos < chars.count && j < sc.count {
                if eq(chars[pos], sc[j]) {
                    pos += 1
                    j += 1
                } else if j > 0 && eq(chars[pos], "o") && eq(sc[j - 1], "i") && eq(sc[j], "u") {
                    pos += 1
                } else if j > 0 && eq(chars[pos], "e") && eq(sc[j - 1], "u") &&
                            (eq(sc[j], "i") || eq(sc[j], "n")) {
                    pos += 1
                } else {
                    break
                }
            }
        }
        while pos < chars.count && chars[pos] == "'" { pos += 1 }
        return pos >= chars.count ? "" : String(chars[pos...])
    }

    private func applyOptimisticOp(_ op: EngineOp, _ disp: inout Comp, _ pending: inout String,
                                   shuangpin: Bool) -> Bool {
        switch op.kind {
        case .input:
            pending += op.text
            return true
        case .backspace, .backspaceWord:
            backspaceLocally(&disp, &pending, shuangpin: shuangpin,
                             bySyllable: op.kind == .backspaceWord)
            return true
        default:
            return false
        }
    }

    private func splitForPunctFallback(_ op: EngineOp) -> (head: String, restText: String) {
        var dispBefore = current ?? Comp(input: "", preedit: "", candidates: [], page: 0, pageCount: 1)
        var pendingBefore = dispBefore.dpPending
        var modifiedBefore = false
        var restComp = Comp(input: "", preedit: "", candidates: [], page: 0, pageCount: 1)
        var restPending = ""
        let shuangpin = !shuangpinScheme.isEmpty
        for p in pendingOps {
            if p.seq < op.seq {
                if applyOptimisticOp(p, &dispBefore, &pendingBefore, shuangpin: shuangpin) {
                    modifiedBefore = true
                }
            } else if p.seq > op.seq {
                _ = applyOptimisticOp(p, &restComp, &restPending, shuangpin: shuangpin)
            }
        }
        let head = (!modifiedBefore && !dispBefore.candidates.isEmpty)
            ? (dispBefore.candidates[0].text + pendingBefore)
            : (dispBefore.input + pendingBefore)
        return (head, restPending)
    }

    private func remainderAfterSelectPrefix(_ op: EngineOp) -> (base: String, text: String) {
        var restComp = Comp(input: "", preedit: "", candidates: [], page: 0, pageCount: 1)
        var restPending = ""
        let shuangpin = !shuangpinScheme.isEmpty
        if let cur = current, !op.syllables.isEmpty {
            let rem = Self.consumePrefixFallback(input: cur.input, syllables: op.syllables)
            if !rem.isEmpty {
                restComp.input = rem
                restComp.preedit = rem
                restPending = cur.dpPending
            }
        }
        for p in pendingOps where p.seq != op.seq {
            _ = applyOptimisticOp(p, &restComp, &restPending, shuangpin: shuangpin)
        }
        return (restComp.input, restPending)
    }

    private func resetAndRebuildRemainder(base: String, text: String) {
        resetEnginePipeline(keepLearning: true)
        if !base.isEmpty || !text.isEmpty { submitRebuild(text, base: base) }
    }

    // MARK: - 结果应用

    private func handleEngineResult(_ r: EngineResult) {
        guard r.op.epoch == engineEpoch else { return }  // 过期（失焦/取消后的结果）
        if r.op.kind == .probe {
            if r.ok && engineLost { scheduleRebuild() }
            return
        }
        if !r.ok {
            handleEngineFailure(r)
            return
        }
        // 成功结果按 seq 顺序到达：seq <= 本结果的乐观项都已被引擎覆盖。
        // 但非组词操作（associate/associateSelect/userDelete 走 submitNonComposingOp，
        // 本身不在 pendingOps 里）的成功结果不能连带弹出更早失败的组词项——那些键的
        // 乐观预编辑还要留着等整串重建覆盖，否则「一个键都不丢」在这个窗口失效。
        if Self.isComposingOp(r.op.kind) {
            while let first = pendingOps.first, first.seq <= r.op.seq {
                pendingOps.removeFirst()
            }
            if pendingOps.count == 0 { pendingSince = 0; cancelLoadingGraceTimer() }
        }
        engineLost = false
        stopEngineLostTimer()
        applyEngineSuccess(r)
    }

    private func applyEngineSuccess(_ r: EngineResult) {
        let client = lastClient
        // 双拼方案随每次 Comp 响应更新（全拼为空，必须跟着清掉）。
        if let comp = r.comp, r.op.kind != .userDelete { shuangpinScheme = comp.shuangpin }
        switch r.op.kind {
        case .input, .rebuild:
            if let comp = r.comp {
                if !r.committed.isEmpty {
                    // 双拼 ';'：引擎把「首选 + 分号」放进 committed
                    confirmedText += r.committed
                    current = nil
                    flushConfirmed(client)
                } else {
                    current = comp
                    if optimisticInput().isEmpty && !hasDpPending() {
                        flushConfirmed(client)
                        current = nil
                    }
                }
            }
            refresh(client)
        case .backspace, .backspaceWord:
            if let comp = r.comp {
                current = comp
                if optimisticInput().isEmpty && !hasDpPending() {
                    flushConfirmed(client)
                    current = nil
                }
            }
            refresh(client)
        case .selectPrefix:
            if r.committed.isEmpty {
                // 语义失败（越界/引擎未消费）：用壳侧已显示文本兜底，绝不丢选择
                if !r.op.text.isEmpty {
                    let (restBase, restText) = remainderAfterSelectPrefix(r.op)
                    current = nil
                    client?.insertText(confirmedText + r.op.text,
                                       replacementRange: NSRange(location: NSNotFound, length: 0))
                    confirmedText = ""
                    resetAndRebuildRemainder(base: restBase, text: restText)
                } else if optimisticInput().isEmpty && !hasDpPending() {
                    flushConfirmed(client)
                    current = nil
                } else if let comp = r.comp, !comp.input.isEmpty || !comp.dpPending.isEmpty {
                    current = comp
                }
                refresh(client)
                return
            }
            confirmedText += r.committed
            current = r.comp
            if let comp = r.comp, comp.input.isEmpty && comp.dpPending.isEmpty {
                current = nil
                flushConfirmed(client)
                if !r.op.syllables.isEmpty { enterAssociate(sylls: r.op.syllables, client: client) }
            }
            refresh(client)
        case .punct:
            if r.op.insertedLocally {
                // 空组词标点已在按键当下同步上屏：只收尾，绝不二次 insertText
                // （部分宿主会把原始ASCII键补发进文档，二次上屏即「，,」双份）。
                current = nil
                confirmedText = ""
                refresh(client)
            } else {
                current = nil
                client?.insertText(confirmedText + r.committed,
                                   replacementRange: NSRange(location: NSNotFound, length: 0))
                confirmedText = ""
                refresh(client)
            }
        case .associateSelect:
            let text = r.committed.isEmpty ? r.op.text : r.committed
            if !text.isEmpty {
                client?.insertText(text, replacementRange: NSRange(location: NSNotFound, length: 0))
            }
            exitAssociate()
            if !r.op.syllables.isEmpty { enterAssociate(sylls: r.op.syllables, client: client) }
            if !(optimisticComp()?.preedit.isEmpty ?? true) { refresh(client) }
        case .associate:
            if isComposingOptimistic() || hasDpPending() {
                refresh(client)
                return
            }
            if let comp = r.comp, !comp.candidates.isEmpty {
                associateCandidates = comp.candidates
                associateSylls = r.op.syllables
                associatePage = 0
            } else {
                exitAssociate()
            }
            refresh(client)
        case .userDelete:
            if !r.deleted {
                showToast("未找到该词的学习记录", client: client)
                return
            }
            if r.op.associate {
                associateCandidates = nil
                associatePage = 0
                if !r.op.aux.isEmpty { submitAssociate(sylls: r.op.aux.split(separator: "'").map(String.init)) }
                refresh(client)
            } else {
                recompose(client)
            }
        case .nextPage, .prevPage:
            if let comp = r.comp { current = comp }
            refresh(client)
        case .reset, .resetComposition:
            break
        case .probe:
            break
        }
    }

    private func handleEngineFailure(_ r: EngineResult) {
        let client = lastClient
        switch r.op.kind {
        case .selectPrefix:
            // 显式选词失败：用壳侧已显示文本兜底上屏，绝不静默丢键。
            let text = r.committed.isEmpty ? r.op.text : r.committed
            let (restBase, restText) = remainderAfterSelectPrefix(r.op)
            if !text.isEmpty {
                current = nil
                client?.insertText(confirmedText + text,
                                   replacementRange: NSRange(location: NSNotFound, length: 0))
                confirmedText = ""
                resetAndRebuildRemainder(base: restBase, text: restText)
            } else {
                pendingOps.removeAll { $0.seq == r.op.seq }
                markEngineLost()
            }
            refresh(client)
        case .associateSelect:
            if !r.op.text.isEmpty {
                client?.insertText(r.op.text, replacementRange: NSRange(location: NSNotFound, length: 0))
            }
            associateCandidates = nil
            associateSylls = []
            associatePage = 0
            restartEngineFromLocalState()
            refresh(client)
        case .punct:
            if r.op.insertedLocally {
                // 已同步上屏本地计算的标点：失败只重建剩余输入，绝不再按
                // 原 ASCII 补一遍（补遍即双份；本地文本已经在文档里了）。
                let (_, restText) = splitForPunctFallback(r.op)
                resetAndRebuildRemainder(base: "", text: restText)
                refresh(client)
            } else {
                // daemon 不可达：先补全组词中前缀，再按原 ASCII 字符兜底上屏（绝不吞键）。
                let (head, restText) = splitForPunctFallback(r.op)
                if !head.isEmpty { confirmedText += head }
                if !r.op.text.isEmpty {
                    current = nil
                    client?.insertText(confirmedText + r.op.text,
                                       replacementRange: NSRange(location: NSNotFound, length: 0))
                    confirmedText = ""
                }
                resetAndRebuildRemainder(base: "", text: restText)
                refresh(client)
            }
        case .userDelete:
            showToast("删除失败：daemon 不可达", client: client)
        case .associate:
            break  // 失败不收起联想面板：保留上一次已显示的候选
        case .reset, .resetComposition, .probe:
            break
        case .input, .rebuild, .backspace, .backspaceWord, .nextPage, .prevPage:
            // 保留本地组词与预编辑，进入失联宽限（不弹出乐观项）。
            // 失败的 rebuild 自己出队：看门狗每 200ms 投一个，留着会随故障时长无界增长
            //（computeOptimistic/isLoadingCandidates 每次按键都要扫它）；组词仍由 base/text 重建。
            if r.op.kind == .rebuild { pendingOps.removeAll { $0.seq == r.op.seq } }
            markEngineLost()
        }
    }

    // MARK: - 失联重建（看门狗维持 daemon 存活，保持异步等待/重连，不做硬超时落盘）

    func markEngineLost() {
        engineLost = true
        startEngineLostTimer()
        scheduleRebuild()
    }

    private func scheduleRebuild() {
        guard engineLost else { return }
        let (_, base, text) = computeOptimistic()
        guard !base.isEmpty || !text.isEmpty else {
            // 本地已无组词（失联期间退格删空）：没有重建目标，结束失联态——在飞结果
            // 已按纪元作废、下一键会整串重建；否则 10Hz 定时器空转、上一组候选留在面板上、
            // 焦点离开的守卫（不看 pendingOps/engineLost）也不收尾。
            stopEngineLostTimer()
            engineLost = false
            pendingOps.removeAll()
            pendingSince = 0
            cancelLoadingGraceTimer()
            if current != nil {
                current = nil
                refresh(lastClient)
            }
            return
        }
        let now = Date().timeIntervalSince1970
        if now - lastRebuildAt < EnginePipeline.rebuildInterval { return }
        lastRebuildAt = now
        submitRebuild(text, base: base)
    }

    // MARK: - 连接探测

    func engineAvailable() -> Bool { pipeline.connected }

    func probeEngineIfDown() {
        guard !pipeline.connected else { return }
        let now = Date().timeIntervalSince1970
        if now - lastProbeAt < EnginePipeline.probeInterval { return }
        lastProbeAt = now
        engineSeq += 1
        var op = EngineOp(kind: .probe)
        op.seq = engineSeq
        op.epoch = engineEpoch
        pipeline.submit(op) { [weak self] result in
            self?.handleEngineResult(result)
        }
    }

    // MARK: - 测试

    /// 等待在飞请求全部回投并应用（仅测试使用；生产路径绝不阻塞主线程）。
    func settleEngineForTests(timeout: TimeInterval = 6.0) {
        let deadline = Date().addingTimeInterval(timeout)
        while pipeline.inFlight > 0 && Date() < deadline {
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.001))
        }
        // inFlight 在 completion 之后递减；再转一圈确保最后一次应用完成。
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01))
    }
}
