// 异步引擎管线：操作入队、乐观预编辑回放、结果按序应用、daemon 失联宽限
// （Windows 壳，issue #149；I/O 线程见 engine_pump.*）。
//
// 不变量（由 checkuiparity「异步引擎管线」组断言）：
//   1. TSF 回调只经 submitEngineOp/queuePendingOp 入队，绝不直连 daemon、绝不等待。
//   2. 结果按 seq 顺序应用并丢弃 seq <= 本结果的乐观项；纪元不符直接丢弃。
//   4. 显式选词在失败时用壳侧已显示文本兜底上屏；其余失败保留组词并重建。

#include "tip.hpp"
#include "shell_worker.hpp"  // postDaemonConnect（零等待入队；worker 负责拉起 daemon）

using namespace chaoset::win;

namespace {
constexpr DWORD kRebuildIntervalMs = 200;   // 失联重建请求节流
constexpr DWORD kProbeIntervalMs = 500;     // 失联探测节流
}  // namespace

void ChaosetTIP::ensureEnginePump() {
    if (pump_) return;
    pump_.reset(new EnginePump());
    pump_->warmConnect();  // 单次非阻塞探测：首个内容键不因线程尚未连上而 fail-open
    pump_->start(GetCurrentThreadId());
    // daemon 懒启动交给 worker（AppContainer 宿主里 worker 自己跳过 CreateProcess）。
    postDaemonConnect();
}

bool ChaosetTIP::engineAvailable() {
    ensureEnginePump();
    if (pump_ == nullptr) return false;
    if (releasedIdle_) {
        releasedIdle_ = false;
        pump_->resumeConnection();
    }
    return pump_->connected();
}

void ChaosetTIP::releaseIdleEngine() {  // 失焦时释放闲置 daemon 连接
    engineLost_ = false;
    if (pump_ == nullptr || !pump_->alive()) return;
    releasedIdle_ = true;
    ++engineEpoch_;  // 作废在飞纪元，但不往 pump_ 投新 kReset（releaseIdle 内部已排一个）
    pendingOps_.clear();
    pendingSinceMs_ = 0;
    loadingGraceArmed_ = false;
    comp_.dpPending.clear();
    pump_->releaseIdle();
}

void ChaosetTIP::probeEngineIfDown() {
    if (!pump_ || pump_->connected()) return;
    const DWORD now = ::GetTickCount();
    if (static_cast<LONG>(now - lastProbeTick_) < static_cast<LONG>(kProbeIntervalMs)) return;
    lastProbeTick_ = now;
    EngineOp op;
    op.kind = EngineOpKind::kProbe;
    op.epoch = engineEpoch_;
    op.seq = ++engineSeq_;
    pump_->post(op);  // 不压 pendingOps_：不产生任何 UI 效果
}

void ChaosetTIP::setEngineContext(ITfContext* pic) {
    if (pic == nullptr || engineCtx_ == pic) return;
    if (engineCtx_ != nullptr) engineCtx_->Release();
    engineCtx_ = pic;
    engineCtx_->AddRef();
}

std::uint64_t ChaosetTIP::queuePendingOp(EngineOp op) {
    op.epoch = engineEpoch_;
    op.seq = ++engineSeq_;
    if (pendingOps_.empty()) pendingSinceMs_ = GetTickCount64();
    pendingOps_.push_back(op);
    if (!loadingGraceArmed_ && comp_.candidates.empty() && inputActive_) {
        HWND wnd = ensureTipMsgWnd();
        if (wnd != nullptr && SetTimer(wnd, kLoadingGraceTimerId, 100, nullptr) != 0) loadingGraceArmed_ = true;
    }
    return op.seq;
}

// 首屏 loading 100ms 宽限期：无候选且在飞超宽限期才显示 `...`。
bool ChaosetTIP::pendingLoadingGraceElapsed() const {
    return pendingSinceMs_ == 0 || GetTickCount64() - pendingSinceMs_ >= 100;
}

bool ChaosetTIP::onWorkerLoadingGrace() {
    if (!loadingGraceArmed_) return false;
    const bool stillWait = inputActive_ && comp_.candidates.empty() && isLoadingCandidates() && pendingSinceMs_ != 0;
    if (!stillWait) { loadingGraceArmed_ = false; return false; }
    if (!pendingLoadingGraceElapsed()) return true;  // 多 TIP 共享消息窗口时本 TIP 尚未满 100ms
    loadingGraceArmed_ = false;
    render(nullptr);  // 仍无候选且在飞：重绘一次出 `...`（render 内自带 !hasAppliedCandidates + 宽限判定）
    return false;
}

void ChaosetTIP::dispatchPendingOp(std::uint64_t seq) {
    if (!pump_) return;
    for (const EngineOp& op : pendingOps_) {
        if (op.seq == seq) {
            pump_->post(op);
            return;
        }
    }
}

void ChaosetTIP::dropPendingOp(std::uint64_t seq) {
    for (auto it = pendingOps_.begin(); it != pendingOps_.end(); ++it) {
        if (it->seq == seq) {
            pendingOps_.erase(it);
            if (pendingOps_.empty()) pendingSinceMs_ = 0;
            return;
        }
    }
}

std::uint64_t ChaosetTIP::submitEngineOp(EngineOp op) {
    ensureEnginePump();
    const std::uint64_t seq = queuePendingOp(op);
    dispatchPendingOp(seq);
    return seq;
}

std::uint64_t ChaosetTIP::submitNonComposingOp(EngineOp op) {
    ensureEnginePump();
    op.epoch = engineEpoch_;
    op.seq = ++engineSeq_;
    if (pump_) pump_->post(op);
    return op.seq;
}

// 乐观显示：最后一个已应用组词态 + 未应用输入/退格回放；翻页/选词在结果回来前不改预编辑。
void ChaosetTIP::computeOptimistic(chaoset::Comp* dispOut, std::string* baseOut,
                                   std::string* textOut) const {
    chaoset::Comp disp = comp_;
    std::string pending = comp_.dpPending;
    std::string unappliedPreedit;
    const bool shuangpin = !dpScheme_.empty();
    for (const EngineOp& op : pendingOps_) {
        switch (op.kind) {
            case EngineOpKind::kInput:
                pending += op.text;
                unappliedPreedit += op.text;
                break;
            case EngineOpKind::kBackspace:
                backspaceLocally(disp, pending, shuangpin, false);
                if (!unappliedPreedit.empty()) unappliedPreedit.pop_back();
                break;
            case EngineOpKind::kBackspaceWord:
                backspaceLocally(disp, pending, shuangpin, true);
                if (!unappliedPreedit.empty()) unappliedPreedit.pop_back();
                break;
            default:
                break;
        }
    }
    if (baseOut != nullptr) *baseOut = disp.input;
    if (textOut != nullptr) *textOut = pending;
    disp.input += unappliedPreedit;
    disp.preedit += unappliedPreedit;
    if (dispOut != nullptr) *dispOut = std::move(disp);
}

bool ChaosetTIP::hasDpPending() const {
    std::string text;
    computeOptimistic(nullptr, nullptr, &text);
    return !text.empty() && optimisticComp().input.empty();
}

chaoset::Comp ChaosetTIP::optimisticComp() const {
    chaoset::Comp disp;
    computeOptimistic(&disp, nullptr, nullptr);
    return disp;
}

std::string ChaosetTIP::optimisticInput() const { return optimisticComp().input; }

bool ChaosetTIP::isLoadingCandidates() const {
    for (const EngineOp& op : pendingOps_) {
        if (op.kind == EngineOpKind::kInput || op.kind == EngineOpKind::kRebuild ||
            op.kind == EngineOpKind::kBackspace || op.kind == EngineOpKind::kBackspaceWord ||
            op.kind == EngineOpKind::kNextPage || op.kind == EngineOpKind::kPrevPage) {
            return true;
        }
    }
    return false;
}

void ChaosetTIP::onWorkerEngineResult() { applyEngineResults(); }

bool ChaosetTIP::onWorkerEngineTimer() {
    if (!inputActive_ || !engineLost_) return false;
    scheduleRebuild();
    return engineLost_;
}

// 上屏后若已有后续按键在队列里，立即用乐观预编辑重建新合成。
void ChaosetTIP::renderAfterCommit(ITfContext* ctx) {
    if (pendingOps_.empty()) return;
    render(ctx);
}

void ChaosetTIP::applyEngineResults() {
    if (!pump_ || !inputActive_) return;  // 非激活零副作用：结果留到下次激活再丢
    EngineResult r;
    while (pump_->popResult(&r)) {
        if (r.op.epoch != engineEpoch_) continue;  // 过期（失焦/取消后的结果）
        if (r.op.kind == EngineOpKind::kProbe) {
            if (r.ok && engineLost_) scheduleRebuild();
            continue;
        }
        applyEngineResult(r);
    }
}

bool ChaosetTIP::applyCommitted(const std::string& text) {
    if (text.empty()) {
        endComposition();
        return false;
    }
    ITfContext* ctx = (compCtx_ != nullptr) ? compCtx_ : engineCtx_;
    const bool ok = commit(ctx, text);
    if (!ok && diagBudget()) {
        diagPrintf(L"tsf.log",
                   "异步上屏写入文档失败：待上屏文本 %lu 字符（宿主上下文可能已失焦或只读）\n",
                   static_cast<unsigned long>(text.size()));
    }
    return ok;
}

// 显式上屏兜底已在本地写入文档后：作废在飞结果并按本地剩余输入整串重建（须在 commit 后调用）。
void ChaosetTIP::restartEngineFromLocalState() {
    std::string base, text;
    computeOptimistic(nullptr, &base, &text);
    comp_ = chaoset::Comp();
    confirmedPreedit_.clear();
    resetEnginePipeline(false);
    if (base.empty() && text.empty()) return;
    EngineOp op;
    op.kind = EngineOpKind::kRebuild;
    op.base = base;
    op.text = text;
    submitEngineOp(op);
}

void ChaosetTIP::commitPunctFallback(const EngineOp& op) {
    chaoset::Comp dispBefore = comp_;
    std::string pendingBefore = comp_.dpPending;
    bool modifiedBefore = false;
    chaoset::Comp restComp;
    std::string restPending;
    const bool shuangpin = !dpScheme_.empty();
    for (const EngineOp& pending : pendingOps_) {
        if (pending.seq < op.seq) {
            switch (pending.kind) {
                case EngineOpKind::kInput:
                    pendingBefore += pending.text;
                    modifiedBefore = true;
                    break;
                case EngineOpKind::kBackspace:
                    backspaceLocally(dispBefore, pendingBefore, shuangpin, false);
                    modifiedBefore = true;
                    break;
                case EngineOpKind::kBackspaceWord:
                    backspaceLocally(dispBefore, pendingBefore, shuangpin, true);
                    modifiedBefore = true;
                    break;
                default:
                    break;
            }
        } else if (pending.seq > op.seq) {
            switch (pending.kind) {
                case EngineOpKind::kInput:
                    restPending += pending.text;
                    break;
                case EngineOpKind::kBackspace:
                    backspaceLocally(restComp, restPending, shuangpin, false);
                    break;
                case EngineOpKind::kBackspaceWord:
                    backspaceLocally(restComp, restPending, shuangpin, true);
                    break;
                default:
                    break;
            }
        }
    }
    const std::string head =
        (!modifiedBefore && !dispBefore.candidates.empty())
            ? (dispBefore.candidates[0].text + pendingBefore)
            : (dispBefore.input + pendingBefore);
    const std::string all = confirmedPreedit_ + head + op.text;
    confirmedPreedit_.clear();
    comp_ = chaoset::Comp();
    resetEnginePipeline(false);
    if (!all.empty()) applyCommitted(all);
    if (!restPending.empty()) {
        EngineOp rebuild;
        rebuild.kind = EngineOpKind::kRebuild;
        rebuild.text = restPending;
        submitEngineOp(rebuild);
        render(engineCtx_);
    }
}

void ChaosetTIP::handleSelectPrefixFallback(const EngineResult& r) {
    const std::string text = r.committed.empty() ? r.op.text : r.committed;
    if (text.empty()) {
        for (auto it = pendingOps_.begin(); it != pendingOps_.end(); ++it) {
            if (it->seq == r.op.seq) {
                pendingOps_.erase(it);
                break;
            }
        }
        if (!r.ok) {
            markEngineLost(r);
        } else if (optimisticComp().input.empty() && !hasDpPending()) {
            if (!confirmedPreedit_.empty()) {
                const std::string all = confirmedPreedit_;
                confirmedPreedit_.clear();
                comp_ = chaoset::Comp();
                commit(engineCtx_, all);
            } else {
                endComposition();
            }
        } else {
            render(engineCtx_);
        }
        return;
    }
    chaoset::Comp restComp;
    std::string restPending;
    const bool shuangpin = !dpScheme_.empty();
    if (!r.op.syllables.empty()) {
        const std::string rem =
            chaoset::consumePrefixFallback(comp_.input, splitSyllables(r.op.syllables));
        if (!rem.empty()) {
            restComp.input = rem;
            restComp.preedit = rem;
            restPending = comp_.dpPending;
        }
    }
    for (const EngineOp& pending : pendingOps_) {
        if (pending.seq == r.op.seq) continue;
        switch (pending.kind) {
            case EngineOpKind::kInput:
                restPending += pending.text;
                break;
            case EngineOpKind::kBackspace:
                backspaceLocally(restComp, restPending, shuangpin, false);
                break;
            case EngineOpKind::kBackspaceWord:
                backspaceLocally(restComp, restPending, shuangpin, true);
                break;
            default:
                break;
        }
    }
    const std::string all = confirmedPreedit_ + text;
    confirmedPreedit_.clear();
    comp_ = chaoset::Comp();
    resetEnginePipeline(false);
    if (!r.ok) {
        applyCommitted(all);
    } else {
        ITfContext* ctx = (compCtx_ != nullptr) ? compCtx_ : engineCtx_;
        commit(ctx, all);
    }
    if (!restComp.input.empty() || !restPending.empty()) {
        EngineOp rebuild;
        rebuild.kind = EngineOpKind::kRebuild;
        rebuild.base = restComp.input;
        rebuild.text = restPending;
        submitEngineOp(rebuild);
        render(engineCtx_);
    } else if (r.ok) {
        renderAfterCommit(engineCtx_);
    }
}

void ChaosetTIP::applyEngineResult(const EngineResult& r) {
    if (!r.ok) {
        // 失败结果**不**弹出乐观项：本键的效果仍在本地显示里，等其后的整串
        // 重建结果（seq 更大）再一并覆盖，绝不能凭空抹掉用户刚输入的拼音。
        // 显式选词/标点/联想失败：用壳侧已显示的文本兜底上屏，绝不静默丢键。
        if (r.op.kind == EngineOpKind::kSelectPrefix) {
            handleSelectPrefixFallback(r);
            return;
        }
        if (r.op.kind == EngineOpKind::kAssociateSelect) {
            if (!r.op.text.empty()) applyCommitted(r.op.text);
            clearAssociate();
            restartEngineFromLocalState();
            return;
        }
        if (r.op.kind == EngineOpKind::kPunct) {
            commitPunctFallback(r.op);
            return;
        }
        if (r.op.kind == EngineOpKind::kUserDelete) {
            showToast(L"删除失败：daemon 不可达", true);
            return;
        }
        if (r.op.kind == EngineOpKind::kAssociate) return;
        if (r.op.kind == EngineOpKind::kReset || r.op.kind == EngineOpKind::kResetComposition) return;
        // input/backspace/page/rebuild：保留本地组词，进入失联宽限。
        // 失败的 kRebuild 自己出队：看门狗每 200ms 投一个，若留在 pendingOps_ 里会
        // 随故障时长无界增长（computeOptimistic/isLoadingCandidates 每次按键都要扫它）。
        // 组词本身仍由 base/text（comp_ + 乐观回放）重建，不依赖这条记录。
        if (r.op.kind == EngineOpKind::kRebuild) dropPendingOp(r.op.seq);
        markEngineLost(r);
        return;
    }

    // 成功结果按 seq 顺序到达：seq <= 本结果的乐观项都已被引擎覆盖（失败请求
    // 也已包含在重建整串里），出队后再应用本次结果。
    while (!pendingOps_.empty() && pendingOps_.front().seq <= r.op.seq) pendingOps_.pop_front();
    if (pendingOps_.empty()) pendingSinceMs_ = 0;
    engineLost_ = false;
    ITfContext* ctx = engineCtx_;
    switch (r.op.kind) {
        case EngineOpKind::kInput:
        case EngineOpKind::kRebuild:
        case EngineOpKind::kBackspace:
        case EngineOpKind::kBackspaceWord: {
            comp_ = r.comp;
            syncDpScheme(comp_);
            if (!comp_.committed.empty()) {
                // 双拼 ';' 把「首选 + 标点」放进 committed：与已确认段拼接后一次落盘
                const std::string all = confirmedPreedit_ + comp_.committed;
                confirmedPreedit_.clear();
                commit(ctx, all);
                renderAfterCommit(ctx);
                return;
            }
            // 用**乐观输入**判定是否还有组词：结果回来前用户可能已经继续输入，
            // 只按 comp_.input 结束合成会让后续按键的预编辑闪断/丢失。
            if (optimisticComp().input.empty() && !hasDpPending()) {
                if (!confirmedPreedit_.empty()) {
                    const std::string all = confirmedPreedit_;
                    confirmedPreedit_.clear();
                    comp_ = chaoset::Comp();
                    commit(ctx, all);
                } else {
                    endComposition();
                }
            } else {
                render(ctx);
            }
            return;
        }
        case EngineOpKind::kNextPage:
        case EngineOpKind::kPrevPage:
            comp_ = r.comp;
            syncDpScheme(comp_);
            render(ctx);
            return;
        case EngineOpKind::kSelectPrefix: {
            if (r.comp.committed.empty()) {
                // 语义失败（越界等）：用壳侧已显示候选文本兜底上屏，绝不静默丢键。
                handleSelectPrefixFallback(r);
                return;
            }
            syncDpScheme(r.comp);
            confirmedPreedit_ += r.comp.committed;
            comp_ = r.comp;
            if (!comp_.input.empty() || !comp_.dpPending.empty()) {
                render(ctx);
                return;
            }
            comp_ = chaoset::Comp();
            const std::string all = confirmedPreedit_;
            confirmedPreedit_.clear();
            commit(ctx, all);
            if (!r.op.syllables.empty()) enterAssociate(r.op.syllables);
            renderAfterCommit(ctx);
            return;
        }
        case EngineOpKind::kPunct: {
            const std::string all = confirmedPreedit_ + r.committed;
            confirmedPreedit_.clear();
            commit(ctx, all);
            renderAfterCommit(ctx);
            return;
        }
        case EngineOpKind::kAssociateSelect: {
            const std::string text = r.committed.empty() ? r.op.text : r.committed;
            if (!text.empty() && applyCommitted(text)) {
                clearAssociate();
                if (!r.op.syllables.empty()) enterAssociate(r.op.syllables);
                renderAfterCommit(ctx);
            }
            return;
        }
        case EngineOpKind::kAssociate: {
            if (isComposing() || hasDpPending()) return;
            if (r.comp.candidates.empty()) {
                clearAssociate();
                return;
            }
            syncDpScheme(r.comp);
            assoc_ = r.comp;
            assocSylls_ = r.op.syllables;
            assocPage_ = 0;
            showAssociatePage();
            return;
        }
        case EngineOpKind::kUserDelete: {
            if (!r.deleted) {
                showToast(L"未找到该词的学习记录", true);
                return;
            }
            if (r.op.associate) {
                // 联想态：收起旧面板，按同一联想来源音节重查
                assoc_ = chaoset::Comp();
                assocPage_ = 0;
                candidateWnd_.hide();
                if (!r.op.aux.empty()) {
                    EngineOp op;
                    op.kind = EngineOpKind::kAssociate;
                    op.syllables = r.op.aux;
                    submitNonComposingOp(op);
                }
                return;
            }
            // 组词态：整串重建刷新候选（不再同步重放 input）
            std::string base, text;
            computeOptimistic(nullptr, &base, &text);
            if (!base.empty() || !text.empty()) {
                EngineOp op;
                op.kind = EngineOpKind::kRebuild;
                op.base = base;
                op.text = text;
                submitEngineOp(op);
            }
            return;
        }
        case EngineOpKind::kReset:
        case EngineOpKind::kResetComposition:
            syncDpScheme(r.comp);
            return;
        default:
            return;
    }
}

void ChaosetTIP::markEngineLost(const EngineResult& r) {
    // 非激活/闲置释放后的断连不进入失联重建循环、不触发 daemon 拉起。
    if (!inputActive_ || r.op.aux == "idle") return;
    if (!engineLost_) {
        engineLost_ = true;
        if (diagBudget()) {
            diagPrintf(L"tsf.log",
                       "daemon 连接中断或请求超时（当前组词已保留在本地，进入自动重连恢复）\n");
        }
    }
    postDaemonConnect();  // 零等待：worker 负责拉起 daemon（AC 宿主自行跳过）
    startEngineLostTimer();
    scheduleRebuild();
}

void ChaosetTIP::scheduleRebuild() {
    if (!engineLost_ || !pump_) return;
    std::string base, text;
    computeOptimistic(nullptr, &base, &text);
    if (base.empty() && text.empty()) {
        // 本地已无组词（失联期间退格删空）：没有重建目标，结束失联态（看门狗定时器
        // 随之停止）；在飞结果已按纪元作废，下一键会重新进入失联/重建流程。
        engineLost_ = false;
        return;
    }
    const DWORD now = ::GetTickCount();
    if (static_cast<LONG>(now - lastRebuildTick_) < static_cast<LONG>(kRebuildIntervalMs)) return;
    lastRebuildTick_ = now;
    EngineOp op;
    op.kind = EngineOpKind::kRebuild;
    op.base = base;
    op.text = text;  // base=已解码前缀，text=未解码按键（双拼不二次解码）
    submitEngineOp(op);
}

// 管线重置：纪元递增（在飞结果全部作废）+ 清空壳侧待应用项 + 丢弃引擎线程
// 尚未开始执行的积压，最后投一个引擎复位请求。
//   newSession=true  → kReset：组词与学习上下文一起清（失焦/停用/合成被宿主终止）
//   newSession=false → kResetComposition：只丢组词，保留 prev/history（Esc/透传）
void ChaosetTIP::resetEnginePipeline(bool newSession) {
    ++engineEpoch_;
    pendingOps_.clear();
    pendingSinceMs_ = 0;
    comp_.dpPending.clear();
    engineLost_ = false;
    lastRebuildTick_ = 0;
    if (!pump_) return;
    pump_->clearPending();
    EngineOp op;
    op.kind = newSession ? EngineOpKind::kReset : EngineOpKind::kResetComposition;
    op.epoch = engineEpoch_;
    op.seq = ++engineSeq_;
    pump_->post(op);
}
