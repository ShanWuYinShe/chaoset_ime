// Linux 常驻引擎的配置热重载（2026-11-30）。
//
// 设置中心改模糊音/双拼后，daemon 会在下一次按键被引擎重新拉起；引擎自己的
// dpScheme_/associate 与下次 spawn 的参数也必须一起换成新值，否则新 daemon
// 会被旧配置拉起来（用户改了设置却不生效）。设置中心先发 SIGHUP 再杀 daemon。
#include <glib-unix.h>

#include <algorithm>
#include <vector>

#include "engine_state.hpp"

namespace ibus_shell {

// 存活引擎实例（主循环线程独占：构造/析构与 SIGHUP 回调都在 GLib 主循环）。
// 用 vector 而不是 set：实例数通常个位数，遍历顺序稳定、无额外哈希开销。
namespace {
std::vector<IbusEngineState*> gEngineStates;
}  // namespace

void registerEngineForReload(IbusEngineState* state) {
    if (state == nullptr) return;
    if (std::find(gEngineStates.begin(), gEngineStates.end(), state) == gEngineStates.end()) {
        gEngineStates.push_back(state);
    }
}

void unregisterEngineForReload(IbusEngineState* state) {
    gEngineStates.erase(std::remove(gEngineStates.begin(), gEngineStates.end(), state),
                        gEngineStates.end());
}

void reloadAllEnginesForConfig(const UserConfig& cfg) {
    // 拷贝一份再遍历：reloadConfig 只改自身状态，不增删注册表；拷贝让未来
    // 若加入重入逻辑（例如重载时关闭实例）也不会迭代被修改的容器。
    const std::vector<IbusEngineState*> states = gEngineStates;
    for (IbusEngineState* state : states) {
        if (state != nullptr) state->reloadConfig(cfg);
    }
}

void IbusEngineState::reloadConfig(const UserConfig& cfg) {
    const std::string nextScheme =
        knownDpScheme(cfg.shuangpin) ? cfg.shuangpin : std::string();
    const bool schemeChanged = nextScheme != dpScheme_;
    assocOn_ = cfg.associate;
    assocFlagSet_ = false;
    assocCheckedAt_ = monotonicMs();  // 刚取到新值，兜底读盘的 TTL 重新计时
    dpScheme_ = nextScheme;
    // 引擎侧快照同步更新（daemon 自己读设置，但 traditional 等仍走 options）。
    options_.fuzzy = cfg.fuzzy;
    options_.traditional = cfg.traditional;
    options_.shuangpin = cfg.shuangpin;
    options_.associate = cfg.associate;
    if (pump_ != nullptr) pump_->setShuangpinEnabled(!dpScheme_.empty());
    // 双拼方案变了：进行中的组词按旧方案解码，继续只会与 daemon 不一致；
    // 已确认段先落盘，剩余拼音丢弃、按新配置重来。
    if (schemeChanged && (isComposing() || hasDpPending())) {
        flushConfirmedAndReset();
    }
    logLine("配置已重载：双拼=\"" + dpScheme_ + "\" 联想=" +
            std::string(assocOn_ ? "true" : "false"));
}

// SIGHUP 默认动作是终止进程，必须显式接管；回调只在 GLib 主循环线程改状态。
static gboolean onReloadConfig(gpointer) {
    UserConfig cfg;
    if (!readUserConfig(gOptions.config, &cfg)) {
        logLine("重载配置失败：无法解析 " + gOptions.config);
        return G_SOURCE_CONTINUE;
    }
    gOptions.fuzzy = cfg.fuzzy;
    gOptions.traditional = cfg.traditional;
    gOptions.shuangpin = cfg.shuangpin;
    gOptions.associate = cfg.associate;
    gOptions.associateFlagSet = false;
    reloadAllEnginesForConfig(cfg);
    return G_SOURCE_CONTINUE;
}

void installSettingsReload() {
    g_unix_signal_add(SIGHUP, onReloadConfig, nullptr);
}

}  // namespace ibus_shell
