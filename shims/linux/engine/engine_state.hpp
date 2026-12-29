// Linux ibus 引擎状态机的声明与公共小工具（异步管线版，issue #149 三端统一）。
//
// main.cpp 只做入口/按键分发/生命周期（含预编辑与候选呈现）；
// async_pipeline.cpp 放乐观组词态、操作入队、结果按 seq 应用、失败宽限与整串重建。
// 工作线程（EnginePump）绝不触碰 ibus：结果只在主循环的 g_idle 回调里应用。
#pragma once

#include <ibus.h>
#include <glib.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core.hpp"
#include "daemon.hpp"
#include "engine_pump.hpp"

namespace ibus_shell {

using chaoset::EngineOp;
using chaoset::EngineOpKind;
using chaoset::EnginePump;
using chaoset::EngineResult;


struct ShiftTracker {
    int shiftDown = 0;
    bool sinceShift = false;
    void reset() { shiftDown = 0; sinceShift = false; }
    bool feed(guint keyval, guint state);
};

struct EngineOptions {
    std::vector<std::string> dicts;
    std::string importedDict;
    std::string userdict;
    std::string socket;
    std::string config;
    std::string daemonPath;
    std::string log;
    bool fuzzy = false;
    bool traditional = false;
    std::string shuangpin;
    bool associate = true;
    bool associateFlagSet = false;
};

struct UserConfig {
    bool fuzzy = false;
    bool traditional = false;
    std::string shuangpin;
    bool associate = true;
};

extern EngineOptions gOptions;

void logLine(const std::string& text);
bool readUserConfig(const std::string& path, UserConfig* out);
std::string executableDir();
bool knownDpScheme(const std::string& scheme);
std::vector<std::string> splitSyllables(const std::string& s);
chaoset::Daemon::Options makeDaemonOptions(EngineOptions options);

std::int64_t monotonicMs();
void backspaceLocally(chaoset::Comp& comp, std::string& pending, bool shuangpin, bool bySyllable);


class IbusEngineState;
struct ResultWake;
void scheduleResultsIdle(const std::shared_ptr<ResultWake>& wake);

// 工作线程只置 scheduled 并投一个 idle 源；主循环取结果。state 在析构时置空，
// 迟到 idle 只会看到 nullptr，绝不访问已销毁对象。
struct ResultWake {
    std::atomic<IbusEngineState*> state{nullptr};
    std::atomic<bool> scheduled{false};
};

class IbusEngineState {
public:
    explicit IbusEngineState(EngineOptions options, IBusEngine* engine);
    ~IbusEngineState();
    // 结果只能在主循环线程应用：工作线程绝不触碰 ibus API。
    void drainResults();
    bool processKeyEvent(guint keyval, guint keycode, guint state);
    void focusIn();
    void focusOut();
    // 本引擎被选为当前输入法（enable）/ 被切走（disable）：切换到本输入法
    // 时显示当前中英状态（见 maybeShowActivationToast）。三个小方法就地
    // 定义在声明处（main.cpp 已贴行数预算，挪到头文件避免为几行胶水扩预算）。
    void engineEnabled() {
        engineActive_ = true;
        maybeShowActivationToast();
    }
    void engineDisabled() {
        engineActive_ = false;
        activationToastShown_ = false;  // 下次切回来再提示当前模式
    }
    void reset();
    void pageUp();
    void pageDown();
    void candidateClicked(guint index);
    // 设置中心改完模糊音/双拼后由 SIGHUP 触发：更新内存配置并让进行中的组词
    // 按新配置重来（旧解释下的组词继续下去只会与 daemon 不一致）。
    void reloadConfig(const UserConfig& cfg);

private:
    void ensurePump();
    bool engineAvailable();
    // 失联时按节流投一个探测请求（无会话副作用）；恢复后下一键即可正常组词。
    void probeIfDown();
    std::uint64_t submit(EngineOp op);
    std::uint64_t submitNonComposingOp(EngineOp op);
    void submitInput(const std::string& text);
    void submitPunct(const std::string& key);
    void submitPage(bool next);
    void submitRebuild(const std::string& base, const std::string& text);
    // 纪元递增：一切在飞结果作废；清空乐观项与引擎线程积压，再投一次复位。
    void resetPipeline(bool newSession);
    // 会话收尾入口（异步：纪元递增 + 清空壳侧乐观项 + 引擎复位）。名字与旧同步
    // 实现一致，调用方语义不变：sessionReset 清组词与学习上下文，resetComposition
    // 只丢当前组词、保留 prev/history。
    void sessionReset();
    void resetComposition();
    void sessionResetComposition();
    // 按音节回退（Ctrl+Backspace）：入队 + 乐观渲染，绝不等待 daemon。
    void backspaceWord();
    void computeOptimistic(chaoset::Comp* dispOut, std::string* baseOut, std::string* textOut) const;
    bool hasDpPending() const;
    chaoset::Comp optimisticComp() const;
    std::string optimisticInput() const;
    // 只更新显示，不改 last_（last_ 是已应用状态，候选表保持最后一次已应用候选）。
    void display(const chaoset::Comp& disp);
    void refresh(chaoset::Comp comp, int cursor = 0);
    void renderOptimistic();
    // 上屏后若用户已经继续输入，立即用乐观预编辑重建新合成。
    void renderPendingAfterCommit();
    void applyResult(const EngineResult& r);
    void commitPunctFallback(const EngineOp& op);
    void handleSelectPrefixFallback(const EngineResult& r, bool alreadyCommitted);
    void startLostTimer();
    void stopLostTimer();
    bool onLostTimer();
    // 首屏 loading 100ms 宽限一次性定时器：到点若仍无已应用候选且在飞则重绘一次 `...`。
    // 就地定义（与上方小方法同口径，避免给已贴预算的 async_pipeline.cpp / main.cpp 增行）。
    void startLoadingGraceTimer() {
        if (loadingGraceTimerId_ != 0 || loadingGraceElapsed_ || !last_.candidates.empty()) return;
        loadingGraceTimerId_ = g_timeout_add_full(G_PRIORITY_DEFAULT, 100, [](gpointer data) -> gboolean {
            IbusEngineState* self = (*static_cast<std::shared_ptr<ResultWake>*>(data))->state.load();
            if (self == nullptr) return G_SOURCE_REMOVE;
            self->loadingGraceTimerId_ = 0;
            self->loadingGraceElapsed_ = true;
            if (self->isLoadingCandidates() && self->last_.candidates.empty() &&
                (self->isComposing() || !self->last_.dpPending.empty())) self->display(self->optimisticComp());
            return G_SOURCE_REMOVE;
        }, new std::shared_ptr<ResultWake>(wake_), [](gpointer data) { delete static_cast<std::shared_ptr<ResultWake>*>(data); });
    }
    void stopLoadingGraceTimer() {
        if (loadingGraceTimerId_ != 0) { g_source_remove(loadingGraceTimerId_); loadingGraceTimerId_ = 0; }
    }
    void markEngineLost();
    void scheduleRebuild();
    // 显式上屏/标点失败时已在本地写盘，引擎状态不可信：按本地剩余输入整串重建。
    void restartFromLocalState();
    bool isLoadingCandidates() const;
    void updatePreedit(const std::string& text, bool visible);
    void hidePreedit();
    void updateLookupTable(const chaoset::Comp& comp);
    void showLookup(const std::vector<chaoset::Candidate>& cands, int page, int pageCount, int cursor);
    void showLoadingLookup();
    void hideLookupTable();
    void commit(const std::string& text);
    void flushConfirmedAndReset();
    bool associateEnabled();
    // 联想查询只入队；结果回来（kAssociate）再展示候选。
    void enterAssociate(const std::vector<std::string>& sylls);
    void enterAssociateForPrev(const std::string& syllsOrWord);
    void showAssociateTable();
    bool flipAssociate(bool next);
    // 方向键：上/下翻页、左/右页内预选移动；页边界保持不动（仍消费）。
    void moveLookup(int delta);
    // 组词态翻页：上=上一页、下=下一页；边界页保持不动（仍消费按键）。
    void flipPage(bool next);
    void exitAssociate();
    bool selectCandidate(int idx);
    void showToast(const std::string& text);
    // 已启用且已有焦点、且本轮启用周期内还没提示过时，显示当前中英模式：
    // 桌面指示器只显示引擎名、不显示中英模式，不提示用户无从得知（与切中英
    // 时同一出口）。enable 与 focus_in 顺序不保证，两处都尝试、本轮只弹一次；
    // 单纯切换应用（引擎未 disable）不重复弹。
    void maybeShowActivationToast() {
        if (!engineActive_ || !focused_ || activationToastShown_) return;
        activationToastShown_ = true;
        showToast(enMode_ ? "英文模式" : "中文模式");
    }
    bool isComposing() const;
    IBusEngine* engine_ = nullptr;
    EngineOptions options_;
    std::string configPath_;
    std::unique_ptr<EnginePump> pump_;
    std::shared_ptr<ResultWake> wake_;
    std::deque<EngineOp> pendingOps_;
    std::uint64_t seq_ = 0;
    std::uint32_t epoch_ = 0;
    bool engineLost_ = false;
    bool showingLoading_ = false;
    std::int64_t lastRebuildMs_ = 0;
    std::int64_t lastProbeMs_ = 0;
    bool enMode_ = false;
    bool engineActive_ = false;         // ibus 已把本引擎选为当前输入法
    bool focused_ = false;              // 当前有文本焦点（focus_in 后）
    bool activationToastShown_ = false; // 本轮启用周期内是否已提示过模式
    bool assocOn_ = true;
    bool assocFlagSet_ = false;
    std::int64_t assocCheckedAt_ = 0;  // 联想开关兜底读盘的 TTL 时间戳（monotonicMs）
    std::string assocConfigErr_;
    ShiftTracker shift_;
    std::string dpScheme_;
    std::vector<chaoset::Candidate> assoc_;
    int assocPage_ = 0;
    int lookupIndex_ = 0;  // 页内预选序号（lookup cursor，0 起）
    std::string confirmed_;
    std::vector<std::string> selectedSylls_;
    chaoset::Comp last_;
    guint toastId_ = 0;
    guint64 toastSeq_ = 0;
    guint lostTimerId_ = 0;
    bool loadingGraceElapsed_ = false;  // 首屏 100ms 宽限已过（一次性 timer 置位）
    guint loadingGraceTimerId_ = 0;     // 首屏 loading 宽限一次性定时器（非周期）
};

// 存活引擎实例注册表（主循环线程独占，settings_reload.cpp 定义）。
// ibus 每个 InputContext 一个实例；SIGHUP 必须遍历全部实例，不能只重载
// 「最后创建」的那一个，否则多窗口并存时其它窗口继续用旧双拼/模糊音配置。
void registerEngineForReload(IbusEngineState* state);
void unregisterEngineForReload(IbusEngineState* state);
void reloadAllEnginesForConfig(const UserConfig& cfg);
// 接管 SIGHUP：设置中心改完输入行为配置后让常驻引擎重载（见 settings_reload.cpp）。
void installSettingsReload();


}  // namespace ibus_shell
