// ChaosetTIP 生命周期/激活状态机/中英模式/前台钩子（Windows 壳拆分 TU，wave2）。
//
// 从 win32.cpp 的类内 inline 定义逐字拆出：ctor/dtor/QueryInterface/AddRef/
// Release、Activate/ActivateEx/Deactivate、OnSetFocus/OnCompositionTerminated、
// 中英模式与激活状态机（currentEnglish/storeEnglish/updateInputActive/收口路径）、
// 前台钩子（SetWinEventHook 回调只 PostMessage），以及 worker
// 回投入口（message-only 窗口 → 本线程 TIP）。
// TSF 焦点/档案信号 sink（adviseThreadSinks/OnSetThreadFocus/OnActivated/isActiveTip）
// 在 tip_profiles.cpp（2026-11-13 从本文件按职责拆出）。
//
// 模块边界：只依赖 tip.hpp（经它拿到 TIP 声明与叶子模块头）与 tip_thread.hpp 的
// 线程注册表原语；不 include win32.cpp / 其它 tip_*.cpp。

#include "tip.hpp"
#include "tip_display.hpp"

using namespace chaoset::win;

ChaosetTIP::ChaosetTIP() {
    InterlockedIncrement(&g_liveObjects);
    // 引擎 I/O 在每 TIP 的 EnginePump 线程上（issue #149）：本实例不持有
    // 传输/会话，构造时零线程、零窗口（非激活零副作用）；首次按键/激活时
    // ensureEnginePump() 才创建线程并连 daemon。
}

ChaosetTIP::~ChaosetTIP() {
    // 防御性收尾：正常路径由 Deactivate 清理，但宿主也可能在未调用
    // Deactivate 的情况下直接释放 TIP（TSF 不保证成对）。窗口过程与
    // SetWinEventHook 钩子都指向本 DLL 内的代码，不撤会让下次
    // WM_PAINT / 前台事件跳到已卸载内存（宿主进程崩溃）。
    //
    // 必须先摘掉线程注册表：析构后本实例若仍留在 g_tlFgTips 里，前台/模式
    // 消息派发会把它当活对象解引用（悬垂指针 →
    // 宿主进程崩溃）。unregisterTipFromThread 还负责「本线程最后一个 TIP
    // 退出时销毁 message-only 窗口」——漏调会让 g_liveTipMsgWindows 永不
    // 归零、DllCanUnloadNow 恒 S_FALSE（DLL 常驻宿主、窗口类残留）。
    // 该函数幂等：Deactivate 已调用过时是空操作，不会双重销毁。
    // 限制：注册表是 thread_local，只在 TSF 常规路径（同线程 Release）有效；
    // 跨线程 Release 时这里看到的是其它线程的空表（原 Deactivate 路径同样
    // 无法清理），彻底修复需要全局 (tip, 线程 id) 注册表，本轮不做。
    // 引擎线程先停：它只在本对象存活期间调用本类状态的回调（经 message-only
    // 窗口），停在线程退出前能保证之后不再有结果投递进来。
    if (pump_) {
        pump_->stop();
        if (pump_->joinOk()) {
            pump_.reset();
        } else {
            pump_.release();  // 线程未能退出：故意泄漏，绝不让线程引用已销毁对象
        }
    }
    if (engineCtx_ != nullptr) {
        engineCtx_->Release();
        engineCtx_ = nullptr;
    }
    unregisterTipFromThread(this);
    if (fgHook_ != nullptr) unhookForeground();
    // UILess 候选元素：交还 TIP 持有的那份引用（Deactivate 已 endCandidates
    // UiElement，TSF 侧引用已释；此处 Release 后引用归零即销毁，若宿主仍持
    // 引用则由其 Release 收尾——COM 引用计数语义，绝不悬空销毁）。
    endCandidatesUiElement();
    if (candUiElement_ != nullptr) {
        candUiElement_->Release();
        candUiElement_ = nullptr;
    }
    candidateWnd_.destroy();
    // TSF 焦点 sink 必须在释放 tm_ 之前 Unadvise（幂等）：宿主未调 Deactivate
    // 直接 Release 时也成对摘除，避免 TSF 持有指向本对象/已卸载 DLL 的回调。
    unadviseThreadSinks();
    if (tm_ != nullptr) { tm_->Release(); tm_ = nullptr; }
    InterlockedDecrement(&g_liveObjects);
}


// IUnknown
HRESULT STDMETHODCALLTYPE ChaosetTIP::QueryInterface(REFIID riid, void** ppv) {
    if (riid == IID_IUnknown) {
        *ppv = static_cast<IUnknown*>(static_cast<ITfTextInputProcessor*>(this));
    } else if (riid == IID_ITfTextInputProcessor) {
        *ppv = static_cast<ITfTextInputProcessor*>(this);
    } else if (riid == IID_ITfTextInputProcessorEx) {
        *ppv = static_cast<ITfTextInputProcessorEx*>(this);
    } else if (riid == IID_ITfKeyEventSink) {
        *ppv = static_cast<ITfKeyEventSink*>(this);
    } else if (riid == IID_ITfCompositionSink) {
        *ppv = static_cast<ITfCompositionSink*>(this);
    } else if (riid == IID_ITfThreadFocusSink) {
        *ppv = static_cast<ITfThreadFocusSink*>(this);
    } else if (riid == IID_ITfActiveLanguageProfileNotifySink) {
        *ppv = static_cast<ITfActiveLanguageProfileNotifySink*>(this);
    } else if (riid == IID_ITfInputProcessorProfileActivationSink) {
        // TSF AdviseSink 会 QI 该接口（2026-11-13 托盘常显收口新增的第三个 sink）。
        *ppv = static_cast<ITfInputProcessorProfileActivationSink*>(this);
    } else if (riid == IID_ITfDisplayAttributeProvider) {
        *ppv = static_cast<ITfDisplayAttributeProvider*>(this);
    } else {
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

ULONG STDMETHODCALLTYPE ChaosetTIP::AddRef() { return InterlockedIncrement(&ref_); }

ULONG STDMETHODCALLTYPE ChaosetTIP::Release() {
    ULONG r = InterlockedDecrement(&ref_);
    if (r == 0) delete this;
    return r;
}


// ITfTextInputProcessor
HRESULT STDMETHODCALLTYPE ChaosetTIP::Activate(ITfThreadMgr* ptim, TfClientId tid) {
    // worker 与 message-only 窗口延迟到「真正激活」（updateInputActive）时
    // 才创建：TSF 会把 TIP 预激活进每个宿主，后台实例不该有线程/窗口/定时器
    //（2026-11-07 用户要求：没激活时不做任何操作）。
    registerTipOnThread(this);
    g_lastOp = kOpActivate;
    // **不在 TSF 宿主进程安装 VEH**（2026-11-07 用户硬要求：输入法不得给
    // 系统/app 增加负担，也绝不能造成宿主 crash）。宿主进程里注册的 VEH
    // 在 TSF FreeLibrary 后会悬空（WER: ChaosetIME.dll_unloaded），且会给
    // 每个宿主的所有 first-chance 异常增加一次回调开销。诊断交给系统 WER；
    // 只有我们自己的 UI 宿主进程（runUiHost）注册 VEH 写 crash.log。
    // 每个宿主进程只记一次 Activate（异步写盘）：字段统一不变，同时避免
    // 反复聚焦耗尽 diagBudget（预算要留给真正的 daemon 失败/渲染失败日志）。
    static volatile LONG activateLogged = 0;
    if (InterlockedCompareExchange(&activateLogged, 1, 0) == 0 && diagBudget()) {
        char host[260];
        diagHostName(host, static_cast<int>(sizeof(host)));
        const HWND fg = GetForegroundWindow();
        DWORD fgPid = 0;
        if (fg != nullptr) GetWindowThreadProcessId(fg, &fgPid);
        const char* fgNote = (fgPid == 0) ? "无前台窗口" : (fgPid == GetCurrentProcessId() ? "本进程" : "其它进程");
        diagPrintf(L"tsf.log",
                   "TIP 已在宿主进程加载并激活：AppContainer=%s 前台进程=%s 构建时间=%s %s\n",
                   diagYes(isAppContainer()), fgNote, __DATE__, __TIME__);
    }
    // UILess 模式探测（2026-10-30 开始菜单候选窗排障）：每进程只记一次。
    static volatile LONG activeFlagsLogged = 0;
    if (ptim != nullptr && InterlockedCompareExchange(&activeFlagsLogged, 1, 0) == 0 &&
        diagBudget()) {
        ITfThreadMgrEx* tme = nullptr;
        DWORD flags = 0;
        HRESULT hrEx = ptim->QueryInterface(IID_ITfThreadMgrEx,
                                            reinterpret_cast<void**>(&tme));
        HRESULT hrFlags = (SUCCEEDED(hrEx) && tme != nullptr)
                              ? tme->GetActiveFlags(&flags)
                              : E_NOINTERFACE;
        if (tme != nullptr) tme->Release();
        char hrBuf[160];
        diagHrText(SUCCEEDED(hrFlags) ? hrFlags : hrEx, hrBuf, static_cast<int>(sizeof(hrBuf)));
        diagPrintf(L"tsf.log", "宿主 UILess 模式检测：查询状态=%s 需要宿主导绘候选=%s\n",
                   hrBuf, diagYes(SUCCEEDED(hrFlags) && (flags & 0x4) != 0));
    }
    // 部分宿主会重复调用 Activate：初始化必须幂等（否则泄漏 ITfThreadMgr、
    // 重复 Advise 会让每个按键投递两次）。换 tm_ 时先把旧 source 上的焦点
    // sink 摘掉，否则 cookie 会指向已释放的旧线程管理器（后续 Unadvise 失效）。
    if (tm_ != nullptr && tm_ != ptim) {
        unadviseThreadSinks();
        tm_->Release();
        tm_ = nullptr;
    }
    if (tm_ == nullptr) {
        tm_ = ptim;
        if (tm_ != nullptr) tm_->AddRef();
    }
    clientId_ = tid;
    if (profileMgr_ == nullptr) {
        const HRESULT hrProfile = CoCreateInstance(
            CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
            IID_ITfInputProcessorProfileMgr, reinterpret_cast<void**>(&profileMgr_));
        static volatile LONG loggedProfileMgr = 0;
        if (InterlockedCompareExchange(&loggedProfileMgr, 1, 0) == 0) {
            if (FAILED(hrProfile)) {
                char hrBuf[160];
                diagHrText(hrProfile, hrBuf, static_cast<int>(sizeof(hrBuf)));
                diagPrintf(L"tsf.log", "档案管理器创建失败（激活判定将不可用）：%s\n", hrBuf);
            }
        }
    }
    // 线程级隔间：把中英模式交给 Windows 输入指示器（任务栏「中/英」）。
    if (tm_ != nullptr && modeCompartment_ == nullptr) {
        ITfCompartmentMgr* compMgr = nullptr;
        if (SUCCEEDED(tm_->QueryInterface(IID_ITfCompartmentMgr,
                                          reinterpret_cast<void**>(&compMgr))) &&
            compMgr != nullptr) {
            compMgr->GetCompartment(GUID_COMPARTMENT_KEYBOARD_OPENCLOSE,
                                    &modeCompartment_);
            compMgr->Release();
        }
    }
    // UILess 官方协商接口（ITfUIElementMgr 是 ThreadMgr 标准接口）：仅
    // uilessThread_ 线程使用（render 协商候选），普通宿主零开销。QI 失败
    // 不致命——render 据此走本壳自绘兜底（Direct2D，失败回退 GDI）。
    if (uilessThread_ && uiElementMgr_ == nullptr && tm_ != nullptr) {
        tm_->QueryInterface(IID_ITfUIElementMgr,
                            reinterpret_cast<void**>(&uiElementMgr_));
    }
    syncModeCompartment();
    // 模式指示器归单例 UI 进程所有（chaoset-ui.exe 托盘图标唯一），TIP 只上报。
    // 只有「本线程激活档案确实是我们」才同步/上报；后台实例在这里就被拦下。
    caretFound_ = false;
    caretFromMouse_ = false;
    if (!keySinkAdvised_) {
        ITfKeystrokeMgr* mgr = nullptr;
        if (SUCCEEDED(tm_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&mgr)))) {
            keySinkAdvised_ = SUCCEEDED(mgr->AdviseKeyEventSink(clientId_, keySink(), TRUE));
            mgr->Release();
        }
    }
    // TSF 焦点/输入法切换原语：挂 ITfThreadFocusSink（线程 UI 焦点）与
    // ITfActiveLanguageProfileNotifySink（输入法之间切换）。焦点判定从此走
    // TSF（ITfThreadMgr::IsThreadFocus），不再用 GetForegroundWindow 的 pid
    // 启发式——UWP/ApplicationFrameHost 宿主的前台窗口属于另一个进程，pid
    // 启发式会误判「没焦点」，表现为托盘不显示。
    adviseThreadSinks();
    // 激活状态迁移：Activate 可能是后台宿主（TSF 会提前把 TIP 装进任意
    // 进程）。焦点交给 updateInputActive 里的 TSF 原语判定（本线程没有焦点时
    // 仍保持非激活）；之后所有按键/焦点回调都以 inputActive_ 为闸门。
    focused_ = true;
    updateInputActive(false);
    // ---- 托盘显示上报（issue #3）----
    // 托盘可见性＝「系统当前选中的输入法是不是本输入法」，与有没有输入焦点解耦：
    //   * 激活迁移（inputActive_ 变 true）已在上面的 updateInputActive 里上报过
    //     active 1，这里只补「本线程没有 TSF 文本焦点（窗口抓不到可编辑上下文/
    //     桌面窗口）但本输入法被选中」的场景——否则用户切回本输入法后托盘不会
    //     重新出现；
    //   * 判据 = 本线程激活档案确实是本输入法 + 本进程就是前台进程。TSF 会把 TIP
    //     预激活进任意宿主进程，后台实例不满足前台条件，不会误点亮托盘；
    //   * 只入队（ShellWorker），不跨进程等待：零阻塞契约。worker 尚未创建时由
    //     postActiveReport 按需启动（见 shell_worker.cpp 的同名注释）。
    if (!inputActive_ && isActiveTip() && foregroundIsSelf()) {
        // 先按作用域应用模式（System 从权威同步 / Process 取本进程状态），
        // 与 updateInputActive 的激活路径保持一致，再上报 active 1。
        applyModeForCurrentScope();
        postActiveReport(true, enMode_, true);
    }
    return S_OK;
}


// ITfTextInputProcessorEx（2026-11-05）：UILess 线程下 TSF 调这个而不是 Activate。
//
// 当前只做两件事：记录 dwFlags（拿到「是否真的存在 UILess 宿主」的第一手
// 数据），然后复用 Activate 的初始化。**渲染路径暂不变**——是否改用
// ITfUIElementMgr 提交候选，等日志出现 uielementonly=1 再决定。
//
// 注意：在 UILess 线程里按微软文档「categorized by GUID_TFCAT_TIPCAP_
// UIELEMENTENABLED 的 TIP 必须用 ITfUIElementMgr 显示所有 UI」。我们尚未
// 注册该类别（注册会全局生效，声明与实现不一致时正是 2026-10-30
// 「开始菜单里候选窗完全消失」的原因），所以这里不会主动走 UI 元素路径。
HRESULT STDMETHODCALLTYPE ChaosetTIP::ActivateEx(ITfThreadMgr* ptim, TfClientId tid,
DWORD dwFlags) {
    // 每进程只记一次（异步写盘）：UILess 宿主会反复激活，避免刷预算。
    static volatile LONG loggedEx = 0;
    if (InterlockedCompareExchange(&loggedEx, 1, 0) == 0 && diagBudget()) {
        diagPrintf(L"tsf.log",
                   "宿主以扩展模式激活 TIP：仅宿主导绘（UILess）=%s 安全模式=%s\n",
                   diagYes((dwFlags & TF_TMAE_UIELEMENTENABLEDONLY) != 0),
                   diagYes((dwFlags & TF_TMAE_SECUREMODE) != 0));
    }
    if ((dwFlags & TF_TMAE_UIELEMENTENABLEDONLY) != 0) {
        uilessThread_ = true;  // UILess 线程：候选经官方 ITfUIElementMgr 协商
        // UILess 线程（Dota 2/CS2/Deadlock 等 Source 2 与 SDL2 宿主以
        // TF_TMF_UIELEMENTENABLEDONLY 激活 TSF）：**照常激活**，候选窗仍由
        // 本壳自绘浮窗呈现（Direct2D，失败回退 GDI），绝不依赖宿主代绘。旧实现在此直接不激活——
        // 本壳不实现 ITfUIElementMgr，等于把整个游戏输入场景让出去：输入法
        // 在游戏里收不到任何按键，表现为「只能输入字母」（2026-11-15 用户
        // 反馈）。Valve 游戏的白名单只挡宿主代绘候选（SDL2 对 BeginUIElement
        // 一律回 pbShow=FALSE，白名单外的输入法不画），**不挡按键路由**；
        // 同类第三方输入法（水杉 msime PR #5983、清风论坛实测）均以「照常
        // 激活 + 自绘候选窗」在白名单之外工作。渲染路径不变：本壳不实现
        // ITfUIElementMgr，也继续不注册 TFCAT_TIPCAP_UIELEMENTENABLED
        // （声明与实现不一致正是 2026-10-30「开始菜单候选窗完全消失」的事故）。
        // 回退开关：HKCU\Software\Chaoset\UILessActivate（DWORD，缺省 1）
        // 设 0 恢复旧「不激活」行为——个别 UILess 宿主异常时可一键让本输入法隐身。
        if (!cachedUilessActivate()) {
            uilessThread_ = false;  // 回退开关：恢复旧「不激活」隐身行为
            return S_OK;
        }
    } else {
        uilessThread_ = false;
    }
    return Activate(ptim, tid);
}


HRESULT STDMETHODCALLTYPE ChaosetTIP::Deactivate() {
    // 停用分两种（2026-11-13 托盘常显收口）：
    //   * 宿主在「切换输入法」时也会调用 Deactivate——此时激活档案已经换人，
    //     失活 sink 可能已摘（本函数稍后成对摘除），OnActivated(FALSE) 永远不会
    //     再来；必须在这里按档案复核补一次 active 0，否则托盘常显。
    //   * 宿主关闭 / TSF 卸载本实例：档案仍是本输入法 → 只退场，不上报
    //    （issue #3：关掉应用不代表切走输入法，托盘必须常显）。
    // isActiveTip() 在查询器缺失时 fail-closed 返回 false，先用 tm_ 确认
    // Activate 确实成功过，避免未激活实例误报。重复上报由 UI 宿主 300ms
    // 防抖吸收（期间任何 active 1 会取消）。
    if (tm_ != nullptr && !isActiveTip()) {
        postActiveReport(false, enMode_, false);
    }
    // 清激活闸门、摘 sink、销毁浮窗（托盘可见性与输入焦点解耦，见 issue #3）。
    inputActive_ = false;
    profileActive_ = false;
    focused_ = false;
    unregisterTipFromThread(this);
    // 焦点 sink 必须在 tm_ 释放前成对摘除（幂等：Activate 失败/重复调用安全）。
    unadviseThreadSinks();
    retireUiCompletely();
    pendingStaleReset_ = false;
    if (profileMgr_ != nullptr) {
        profileMgr_->Release();
        profileMgr_ = nullptr;
    }
    if (uiElementMgr_ != nullptr) {
        uiElementMgr_->Release();
        uiElementMgr_ = nullptr;
    }
    if (modeCompartment_ != nullptr) {
        modeCompartment_->Release();
        modeCompartment_ = nullptr;
    }
    // 已确认段先落盘（与 macOS deactivateServer 语义一致）。
    if (!confirmedPreedit_.empty()) {
        const std::string all = confirmedPreedit_;
        confirmedPreedit_.clear();
        commit(compCtx_, all);
    }
    endComposition();
    resetSession();
    if (engineCtx_ != nullptr) {
        engineCtx_->Release();
        engineCtx_ = nullptr;
    }
    comp_ = chaoset::Comp();
    resetShiftTracking();
    dpScheme_.clear();
    if (keySinkAdvised_ && tm_ != nullptr) {
        ITfKeystrokeMgr* mgr = nullptr;
        if (SUCCEEDED(tm_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&mgr)))) {
            mgr->UnadviseKeyEventSink(clientId_);
            mgr->Release();
        }
        keySinkAdvised_ = false;
    }
    if (tm_ != nullptr) {
        tm_->Release();
        tm_ = nullptr;
    }
    if (probeCtx_ != nullptr) {
        probeCtx_->Release();
        probeCtx_ = nullptr;
        probeCan_ = false;
    }
    return S_OK;
}


// ITfKeyEventSink
HRESULT STDMETHODCALLTYPE ChaosetTIP::OnSetFocus(BOOL fForeground) {
    if (!fForeground) {
        if (contextMenuTracking_) {
            // 菜单模态期间不销毁候选窗（菜单以它为 owner），只记下焦点已丢，
            // 菜单关闭后由 setContextMenuTracking 补做完整退场。
            focused_ = false;
            menuRetirePending_ = true;
            return S_OK;
        }
        focused_ = false;
        // 从未激活的实例：**零动作**（不比较 goal、不清理、不上报）。
        if (!inputActive_) return S_OK;
        // 失焦只退场：关闭按键/候选窗闸门、销毁浮窗、撤钩子，**不上报 active 0**。
        // 托盘可见性＝「本输入法是否被系统选中」（issue #3），与当前窗口是否持有
        // 输入焦点无关——切到没有输入焦点的进程（桌面/任务栏/无文本框窗口）时
        // 托盘必须继续显示。隐藏只由输入法切换通知 OnActivated(FALSE) 触发。
        updateInputActive(false);
        // 失焦即作废一切在飞引擎结果（纪元递增）并让引擎只丢组词：焦点回来后
        // 迟到的结果绝不能在新文档的上下文里重建预编辑。
        const bool hadPendingCompose = isComposing() || hasDpPending();
        resetEnginePipeline(true);
        if (engineCtx_ != nullptr) {
            engineCtx_->Release();
            engineCtx_ = nullptr;
        }
        if (isComposing() || !confirmedPreedit_.empty()) {
            resetSession();
            comp_ = chaoset::Comp();
            if (!confirmedPreedit_.empty()) {
                const std::string all = confirmedPreedit_;
                confirmedPreedit_.clear();
                commit(compCtx_, all);
            } else {
                endComposition();
            }
        } else if (hadPendingCompose || composition_ != nullptr) {
            comp_ = chaoset::Comp();
            endComposition();
        }
        return S_OK;
    }
    // 焦点回来：TSF 已把焦点交给本上下文，不依赖 GetForegroundWindow 是否更新。
    focused_ = true;
    updateInputActive(true);
    if (inputActive_) {
        // 清掉「没有活合成、但本地还挂着组词」的陈旧状态。
        if (composition_ == nullptr && (isComposing() || !confirmedPreedit_.empty())) {
            resetComposition();
            comp_ = chaoset::Comp();
            confirmedPreedit_.clear();
            candidateWnd_.hide();
        }
        shiftHoldSuspended_ = false;  // 焦点回来：按住的 Shift 松开时仍可切换
    } else if (isActiveTip() && foregroundIsSelf()) {
        // 焦点事件没有让 inputActive_ 变 true（本上下文不可合成/没有文本焦点），
        // 但本输入法被选中且本进程在前台——托盘必须显示（issue #3）。
        applyModeForCurrentScope();
        postActiveReport(true, enMode_, true);
    }
    return S_OK;
}


// ITfCompositionSink：合成被外部终止（焦点切换等）
HRESULT STDMETHODCALLTYPE ChaosetTIP::OnCompositionTerminated(TfEditCookie ec,
ITfComposition* pComposition) {
    g_lastOp = kOpCompositionTerminated;
    // 方案 C（issue #1 症状 b 的最后保护）：TSF 外部终止合成时会默认把合成内文本
    //（含未上屏拼音）当正文留在文档里（ITfCompositionSink::OnCompositionTerminated
    // 文档：text service 可用该通知把部分合成文本转成可读文本或整体擦除）。
    // 我们只在**内容与最后一次写入完全一致**时清理：保留 confirmedPreedit_（用户
    // 确认过的字不能丢）、清掉未上屏拼音；取不到/内容被宿主改过/写失败都只记日志，
    // 绝不强改。自己 EndComposition 的路径 composition_ 已置空（或 endTarget_ 非空）
    // 会自然跳过。
    if (composition_ != nullptr && pComposition == composition_ && endTarget_ == nullptr) {
        // 与文档比对的内容必须是**实际显示**的预编辑（含尚未被引擎应用的
        // 乐观按键），否则异步结果回来时看不懂自己写的文本。
        const std::string expected = confirmedPreedit_ + optimisticComp().preedit;
        if (!expected.empty() && expected.size() <= 4096) {
            ITfRange* range = nullptr;
            if (SUCCEEDED(pComposition->GetRange(&range)) && range != nullptr) {
                // 多留 1 个 wchar 给 GetText 的边界；正常预编辑远小于该上限。
                std::wstring actual(expected.size() + 2, L'\0');
                ULONG fetched = 0;
                const HRESULT hrGet = range->GetText(ec, 0, &actual[0],
                                                     static_cast<ULONG>(actual.size()), &fetched);
                const std::wstring wideExpected = toWide(expected);
                actual.resize(SUCCEEDED(hrGet) ? fetched : 0);
                const bool same = SUCCEEDED(hrGet) && actual == wideExpected;
                bool cleaned = false;
                if (same) {
                    const std::wstring keep = toWide(confirmedPreedit_);
                    cleaned = SUCCEEDED(range->SetText(ec, 0, keep.c_str(),
                                                       static_cast<LONG>(keep.size())));
                }
                if (cleaned) clearPreeditDisplayAttributes(nullptr, ec, range);
                range->Release();
                if (diagBudget()) {
                    diagPrintf(L"tsf.log",
                               "宿主外部终止了输入合成：预编辑内容是否原样保留=%s 是否已清理未上屏拼音=%s（预编辑 %lu 字符，已选汉字段 %lu 字符）\n",
                               diagYes(same), diagYes(cleaned),
                               static_cast<unsigned long>(expected.size()),
                               static_cast<unsigned long>(confirmedPreedit_.size()));
                }
            } else if (diagBudget()) {
                diagPrintf(L"tsf.log", "宿主外部终止合成后读取文本范围失败：保留文档现状不强改\n");
            }
        }
    }
    endCandidatesUiElement();  // 合成被外部终止：UILess 协商一并收口
    if (!contextMenuTracking_) {
        candidateWnd_.hide();
    }
    // 引用所有权：TSF 只在「本服务以外的人」结束合成时回调（Microsoft
    // SampleIME Composition.cpp 注释原文：whenever someone other than
    // this service ends a composition）。这时成员仍持有引用，必须在此
    // 释放；自己 EndComposition 的路径已先把成员摘成局部引用并自行
    // Release，看到 nullptr 就不能再释放（否则二次释放）。
    if (composition_ != nullptr) {
        composition_->Release();
        composition_ = nullptr;
    }
    releaseCompositionContext();
    // 外部终止：作废一切在飞结果（纪元递增）并让引擎清空组词；窗口过程/
    // 候选菜单跟踪期间也不允许迟到结果重建预编辑。
    resetEnginePipeline(true);
    if (!contextMenuTracking_) {
        comp_ = chaoset::Comp();
        // 合成被宿主终止时 TSF 会把合成内文本（含已确认段）留在文档里，
        // 缓冲使命已结束，必须清空——绝不能串进下一轮组词的预编辑。
        confirmedPreedit_.clear();
    }
    return S_OK;
}

ITfKeyEventSink* ChaosetTIP::keySink() { return static_cast<ITfKeyEventSink*>(this); }

ITfCompositionSink* ChaosetTIP::compositionSink() { return static_cast<ITfCompositionSink*>(this); }


// 组词中 = 引擎已确认的输入串**或**已入队但尚未应用的按键（乐观预编辑）。
// 异步管线下首个按键的结果回来前 comp_.input 还是空的，若只看 comp_ 会把
// 紧随其后的按键放行成宿主英文。
bool ChaosetTIP::isComposing() const { return !optimisticComp().input.empty(); }

bool ChaosetTIP::hasCandidates() const { return !comp_.candidates.empty(); }


// Process 档的进程级状态（进程各自独立）：故意放在进程静态区——TSF 会在
// 同一宿主进程里创建多个 TIP 实例（explorer 实测 4 个），Process 档要求它们
// 共享同一个中英状态；同进程的多个窗口也共享（用户澄清：一窗口通常就是一
// 进程，不需要更细的窗口粒度）。
bool& ChaosetTIP::processEnglish() {
    static bool english = false;
    return english;
}


// 读当前中英模式（所有判断都走这里，不要直接读 enMode_）。
//
// 性能约束（2026-11-06 用户要求）：按键热路径只读本地缓存，绝不做跨进程
// 查询；ModeScope 查询也走 TTL 缓存（cachedModeScope）。它在每个按键的
// OnTestKeyDown 里都会被调用，这里的唯一 IO 是 System 档超过 300ms 时补一次
// HKCU UiEnglish 镜像读（注册表微秒级，不跨进程、不阻塞）。
bool ChaosetTIP::currentEnglish() {
    if (cachedModeScope() != ModeScope::System) return processEnglish();
    const DWORD now = GetTickCount();
    // 本地刚 Shift 切完：500ms 内不得被权威旧值回退（HKCU 由 UI 宿主异步写回）。
    if (lastLocalToggleTick_ != 0 && now - lastLocalToggleTick_ < 500) return enMode_;
    // 权威 TTL 复读：≤300ms 跟一次 HKCU 镜像（托盘左键切换后本进程及时跟上）。
    if (lastAuthoritySyncTick_ == 0 || now - lastAuthoritySyncTick_ > 300) {
        bool english = false;
        if (readHkcuEnglish(&english)) enMode_ = english;
        lastAuthoritySyncTick_ = now;
    }
    return enMode_;
}


// 按当前作用域应用中英模式——两档语义的唯一出口：
//   System：托盘是权威 → 从 HKCU 镜像同步（worker 异步 query 校准），
//           enMode_ 跟随，**不上报 mode**（托盘本来就是权威）；
//   Process：进程各自独立 → 取本进程状态写入 enMode_ + 隔间，并上报 mode
//            让托盘显示本进程的实际状态。
void ChaosetTIP::applyModeForCurrentScope() {
    if (cachedModeScope() == ModeScope::System) {
        syncEnglishFromAuthority();
        syncModeCompartment();
        return;
    }
    enMode_ = processEnglish();
    syncModeCompartment();
    reportModeToUi(enMode_, true);
}


// 从权威源同步一次（只在获得焦点/激活时调用）。
//
// 2026-11-06 零阻塞审计（P0）：旧实现同步跨进程查询中英状态，真机实测其
// 「200ms 上限」是死代码（同步句柄 + OVERLAPPED），UI 宿主挂起时可无限
// 阻塞宿主 UI 线程。现在：HKCU UiEnglish 镜像微秒级读 + worker 异步校准
// （结果经 message-only 窗口的 kTipModeAuthorityMsg 回投）。
void ChaosetTIP::syncEnglishFromAuthority() {
    if (cachedModeScope() != ModeScope::System) return;
    const DWORD now = GetTickCount();
    lastAuthoritySyncTick_ = now;
    // 本地刚切换的 500ms 防回抖窗内跳过：HKCU 还是旧值，同步会把刚切的状态翻回去。
    if (lastLocalToggleTick_ != 0 && now - lastLocalToggleTick_ < 500) return;
    bool english = false;
    if (readHkcuEnglish(&english)) {
        enMode_ = english;
        syncModeCompartment();  // 让系统输入指示器/隔间也跟上
    }
    postModeQuery();
}


// 写当前中英模式（所有切换都必须走这里）。
void ChaosetTIP::storeEnglish(bool english) {
    const DWORD now = GetTickCount();
    enMode_ = english;
    // 本地切换记账：500ms 防回抖窗 + 刷新权威同步时刻（currentEnglish 的
    // 300ms TTL 不得立刻用 HKCU 旧值把刚切的状态覆盖回去）。
    lastLocalToggleTick_ = now;
    lastAuthoritySyncTick_ = now;
    switch (cachedModeScope()) {
        case ModeScope::System:
            // 权威在 UI 宿主：上报 mode 即写入（UI 宿主更新 g_uiEnglish + HKCU）。
            break;
        case ModeScope::Process:
            processEnglish() = english;
            break;
    }
    syncModeCompartment();
    // 上报托盘：模式变化本身也是一次 TSF 事件——先重播 active（UI 宿主重启后
    // 靠它重新认领 owner），再发 mode；System 档让 UI 宿主更新权威，Process 档
    // 把本进程状态送到托盘。只入队（ShellWorker 写管道），零阻塞。
    postActiveReport(true, enMode_, true);
    reportModeToUi(english, true);
}


// 前台钩子回调 → TIP 线程的映射。SetWinEventHook 没有 user data；这是
// WINEVENT_OUTOFCONTEXT，回调在注册线程上派发，所以用 thread_local 容器。
//
// 2026-11-06 零阻塞审计（T6）：每线程只挂一个系统级钩子（多个 TIP 实例
// 共用）；回调体内只 PostMessage（不 hide、不写盘）；真正的清理在 TIP
// 线程消息处理里做，且前台离开本进程时自动撤钩子（shell 宿主不发
// OnSetFocus(FALSE)，旧实现会让钩子整会话常驻并放大每次前台派发）。
void CALLBACK ChaosetTIP::fgHookProc(HWINEVENTHOOK /*hook*/, DWORD event, HWND hwnd, LONG, LONG,
DWORD, DWORD) {
    if (event != EVENT_SYSTEM_FOREGROUND) return;
    if (g_tlTipMsgWnd != nullptr) {
        PostMessageW(g_tlTipMsgWnd, kTipForegroundMsg,
                     reinterpret_cast<WPARAM>(hwnd), 0);
    }
}


namespace {

// P3（issue #1）：本 DLL 自己的浮窗（候选窗/模式提示条）成为前台，是本 TIP 自身
// 程序化激活浮窗的副作用（正常用户点击不会激活 WS_EX_NOACTIVATE 浮窗），不是宿主
// 焦点信号；前台钩子必须忽略，别据此改 focused_/inputActive_（否则会把自身激活误判
// 成「前台回到本进程」而重播激活，或把真正的宿主切换误判成离开）。类名基串与
// candidate_window.cpp / mode_toast.cpp 的 windowClassName() 保持一致。
bool isOwnFloatingWindowClass(HWND wnd) {
    if (wnd == nullptr) return false;
    wchar_t cls[96] = {};
    if (GetClassNameW(wnd, cls, 96) <= 0) return false;
    const std::wstring candidateCls = windowClassName(L"ChaosetCandidateWndClass", g_hInst);
    if (candidateCls == cls) return true;
    const std::wstring toastCls = windowClassName(L"ChaosetModeToastWndClass", g_hInst);
    return toastCls == cls;
}

}  // namespace


// 在 TIP 线程处理前台变化（由 message-only 窗口回调）。
void ChaosetTIP::onForegroundChanged(HWND fg) {
    if (fg == nullptr) return;
    if (isOwnFloatingWindowClass(fg)) return;
    if (composeHostWnd_ != nullptr && fg == composeHostWnd_) return;
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    if (fgPid == GetCurrentProcessId()) {
        // 前台回到本进程：恢复处理并按当前 app 的本地模式上报托盘
        //（Process 作用域下托盘跟 app 对齐）。
        focused_ = true;
        updateInputActive(true);
        // 菜单期间记下的「待退场」作废：前台已经回到本进程，焦点事件会重新激活。
        menuRetirePending_ = false;
        if (!inputActive_ && isActiveTip() && foregroundIsSelf()) {
            // 前台回到本进程但没有 TSF 文本焦点：仍然必须显示托盘（issue #3）。
            applyModeForCurrentScope();
            postActiveReport(true, enMode_, true);
        }
        return;
    }
    // 前台离开本进程：开始菜单/搜索等宿主不投递 OnSetFocus(FALSE)，靠这里收口。
    // **只退场、不隐藏托盘**（issue #3）：前台换到别的进程（含桌面/任务栏）不代表
    // 用户切走了输入法，托盘必须继续显示；隐藏只由 OnActivated(FALSE) 触发。
    if (contextMenuTracking_) {
        // 菜单模态期间不销毁候选窗，只记下待退场；菜单关闭后按当前前台补做（setContextMenuTracking）。
        menuRetirePending_ = true;
        return;
    }
    const bool wasActive = inputActive_;
    inputActive_ = false;
    focused_ = false;
    if (wasActive) {
        retireUiCompletely();
        suspendShiftHoldOnFocusLost();
    }
    candidateWnd_.hide();
    toast_.hide();
    if (isComposing() || hasDpPending() || !confirmedPreedit_.empty() ||
        !assoc_.candidates.empty() || !pendingOps_.empty()) {
        pendingStaleReset_ = true;
        // 作废在飞异步结果（不立刻清 confirmedPreedit_，由下次按键 applyPendingStaleReset 落盘）。
        resetSession();
        // 限流诊断（异步写盘）：前台风暴时不再每个事件写一行（审计 T5）。
        static DWORD lastLog = 0;
        const DWORD now = GetTickCount();
        if (diagBudget() && (lastLog == 0 || now - lastLog >= 5000)) {
            lastLog = now;
            diagPrintf(L"tsf.log", "前台窗口切到其它进程：已丢弃挂起的组词状态，防止串到别的文档\n");
        }
    }
    unhookForeground();
}


// 前台钩子的按需注册：只有「本线程确实在用我们的输入法 + 本进程是前台」
// 时才挂；每线程最多一个系统级钩子（多 TIP 实例共用，审计 T6）。
bool ChaosetTIP::shouldWatchForeground() const {
    if (!shellHostNeedsOwner()) return false;
    if (!const_cast<ChaosetTIP*>(this)->isActiveTip()) return false;
    const HWND fg = GetForegroundWindow();
    if (fg == nullptr) return false;
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    return fgPid == GetCurrentProcessId();
}


void ChaosetTIP::ensureForegroundHook() {
    if (fgHook_ != nullptr || !shouldWatchForeground()) return;
    if (g_tlFgHook == nullptr) {
        g_tlFgHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                                     nullptr, fgHookProc, 0, 0, WINEVENT_OUTOFCONTEXT);
        if (g_tlFgHook == nullptr) {
            if (diagBudget()) {
                char errBuf[192];
                diagErrText(GetLastError(), errBuf, static_cast<int>(sizeof(errBuf)));
                diagPrintf(L"tsf.log", "注册前台窗口变化监听失败：%s\n", errBuf);
            }
            return;
        }
    }
    fgHook_ = g_tlFgHook;
    addTipToThreadHookList(this);
}


void ChaosetTIP::unhookForeground() {
    removeTipFromThreadHookList(this);
    fgHook_ = nullptr;
    if (g_tlHookTips.empty() && g_tlFgHook != nullptr) {
        UnhookWinEvent(g_tlFgHook);
        g_tlFgHook = nullptr;
    }
}


bool ChaosetTIP::foregroundIsSelf() {
    const HWND fg = GetForegroundWindow();
    if (fg == nullptr) return false;
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    return fgPid == GetCurrentProcessId();
}


// 唯一的**按键/候选窗**激活状态迁移出口（inputActive_ 闸门）。
//
// 焦点判定改用 TSF 原语（spec §2.5）：ITfThreadMgr::IsThreadFocus 是「本线程
// 是否持有 TSF 焦点」的权威答案；取代 GetForegroundWindow 的 pid 启发式
//（UWP/ApplicationFrameHost 宿主的前台窗口 pid != TIP 进程 pid，会误判）。
// IsThreadFocus 失败（tm_ 为空/老系统）才回退旧判据；fromFocusEvent 只在
// 回退路径里使用（OnSetFocus(TRUE) 时 TSF 已把焦点交给本上下文，允许不等
// GetForegroundWindow 更新）。
//
// 托盘可见性（issue #3）：这里的激活迁移会顺带上报 active 1，但**失活分支绝不
// 上报 active 0**——失焦/停用/前台离开只退场，托盘继续显示（系统当前选中的
// 输入法仍是本输入法）。隐藏只由输入法切换路径 OnActivated(FALSE) /
// switchToInactiveProfile 触发。
void ChaosetTIP::updateInputActive(bool fromFocusEvent) {
    bool threadFocused = false;
    bool haveThreadFocus = false;
    if (tm_ != nullptr) {
        BOOL focus = FALSE;
        if (SUCCEEDED(tm_->IsThreadFocus(&focus))) {
            threadFocused = focus != FALSE;
            haveThreadFocus = true;
        }
    }
    if (!haveThreadFocus) threadFocused = fromFocusEvent || foregroundIsSelf();
    // B3（issue #1）：焦点事件是 TSF 明确告知「本服务接收键盘焦点」的信号
    //（OnSetFocus(TRUE)/OnSetThreadFocus/OnActivated(TRUE)，以及前台回到本进程的
    // onForegroundChanged）；IsThreadFocus 的更新时机可能晚于事件派发，此时不能丢弃
    // 事件结论，否则恢复会被永久卡住
    //（用户表现为「切回应用后仍打英文、要多切几次/点托盘才恢复」）。事件路径只
    // 把 focused_ 之后的状态推向激活，失焦路径仍由 focused_=false 主导，不会
    // 恢复 issue#3 已修掉的「失焦上报 active 0」语义（本函数失活分支不上报）。
    if (fromFocusEvent && !threadFocused) {
        static volatile LONG loggedTrustFocusEvent = 0;
        if (InterlockedCompareExchange(&loggedTrustFocusEvent, 1, 0) == 0 && diagBudget()) {
            diagPrintf(L"tsf.log",
                       "收到 TSF 焦点恢复通知时 IsThreadFocus 暂为否：以 TSF 事件为准开启按键处理\n");
        }
        threadFocused = true;
    }
    const bool profileOk = isActiveTip();  // 始终查询并刷新 profileActive_ 缓存，避免短路陈旧
    const bool next = focused_ && profileOk && threadFocused;
    if (next == inputActive_) {
        if (!next) {
            candidateWnd_.setActiveGate(false);
            unhookForeground();
        } else {
            candidateWnd_.setActiveGate(true);
            // 焦点事件重复到达（状态没变）：重新播报一次 active，并按作用域重新
            // 应用模式——UI 宿主被杀/重启后靠这次事件重发自愈（无心跳/定时器）。
            postActiveReport(true, enMode_, true);
            applyModeForCurrentScope();
        }
        return;
    }
    inputActive_ = next;
    if (next) {
        // 第一次真正激活：创建后台 worker + TIP 线程 message-only 窗口
        //（之后所有异步上报/守卫都依赖它们；未激活实例不创建）。
        shellWorkerStart();
        ensureTipMsgWnd();
        // 先按作用域应用模式（System 同步权威 / Process 取本进程值），再上报：
        // 先 active 后 mode，UI 宿主只有收到 active 1 才显示托盘。
        applyModeForCurrentScope();
        const bool mode = enMode_;
        postActiveReport(true, mode, true);
        if (cachedModeScope() == ModeScope::Process) reportModeToUi(mode, true);
        candidateWnd_.setActiveGate(true);
        ensureForegroundHook();
        // 异步管线：激活时预起引擎线程并让 worker 懒启动 daemon（零等待），
        // 首个内容键到来前连接通常已就绪。
        ensureEnginePump();
        if (releasedIdle_) {
            releasedIdle_ = false;
            pump_->resumeConnection();
        }
        warmDaemonInBackgroundOnce();
        static volatile LONG loggedOn = 0;
        if (InterlockedCompareExchange(&loggedOn, 1, 0) == 0 && diagBudget()) {
            diagPrintf(L"tsf.log", "按键处理已开启：本输入法处于激活档案，当前模式=%s\n",
                       diagModeText(enMode_));
        }
    } else {
        // 失焦/停用/前台离开：**只退场、不上报 active 0**（托盘继续显示，
        // 因为系统当前选中的输入法仍是本输入法——issue #3 用户要求）。
        retireUiCompletely();
        // 保留旧的「焦点抖一下不丢 Shift 会话」语义：物理键仍按着则挂起，
        // 释放后由下一次按键按「挂起」规则收口（真切走应用时不会误切中英）。
        suspendShiftHoldOnFocusLost();
        static volatile LONG loggedOff = 0;
        if (InterlockedCompareExchange(&loggedOff, 1, 0) == 0 && diagBudget()) {
            diagPrintf(L"tsf.log", "按键处理已暂停（失去焦点或切换中）：按键将原样透传给宿主\n");
        }
    }
}


// 按键路径的按需激活（issue #162）：
// TSF 已把内容键投递到本实例，说明本线程就是当前输入线程；但部分宿主
// （WinUI / Windows 11 新版记事本等）只投递按键、不投递 OnSetFocus /
// OnSetThreadFocus，inputActive_ 会永久停在 false，用户表现为「打开程序
// 后不能立马输入中文，等一会有的能恢复、有的等也没用」。
//
// 只在 OnTestKeyDown/OnKeyDown 入口调用；用 isActiveTip() 的最近缓存
// （profileActive_）做零查询预筛，只有「档案仍是本输入法 + 本进程在前台」
// 才补一次激活。非本输入法/后台预激活实例保持零动作；真正的档案复核仍由
// updateInputActive 内的 isActiveTip() 完成（失败即不激活）。
void ChaosetTIP::ensureActiveForKeyDown() {
    if (inputActive_) return;
    // 判据用 TSF 线程焦点（IsThreadFocus）而非 GetForegroundWindow 的 pid：
    // UWP/WinUI/跨进程嵌入窗口的前台 HWND 属于其它进程，用 foregroundIsSelf 会把
    // 记事本/开始菜单等宿主的正常输入永久判成「非前台」而整键放行成英文。
    bool threadFocused = false;
    if (tm_ != nullptr) {
        BOOL f = FALSE;
        if (SUCCEEDED(tm_->IsThreadFocus(&f))) threadFocused = (f != FALSE);
    }
    if (!threadFocused && !foregroundIsSelf()) return;
    // profileActive_ 可能因前一次后台短路由未刷新：持焦点按键到达时实时复核一次档案
    //（isActiveTip 非本输入法即置 profileActive_=false 并放行，非本输入法零副作用）。
    if (!isActiveTip()) return;
    focused_ = true;
    updateInputActive(true);
    if (inputActive_) {
        static volatile LONG loggedRecover = 0;
        if (InterlockedCompareExchange(&loggedRecover, 1, 0) == 0 && diagBudget()) {
            diagPrintf(L"tsf.log",
                       "宿主漏报焦点回调，按键入口按需补激活成功：当前模式=%s\n",
                       diagModeText(enMode_));
        }
    }
}


// daemon 预热（保留原函数名/调用形态作为 checkuiparity 契约）：只入队，
// CreateProcessW 在 ShellWorker 线程执行。每实例只发一次：旧实现每次焦点
// 回来都发，连接失败时 worker 每次都 spawn chaosetd（tsf.log 大量
// "daemon lazy start"、daemon.log 反复 "已有 chaosetd 在运行"）。
void ChaosetTIP::warmDaemonInBackgroundOnce() {
    if (warmed_) return;
    warmed_ = true;
    postDaemonWarm();
}

// ---- 「完全退场」：让用户感觉不到这个输入法的存在 ----
//
// 2026-11-06 用户要求：非激活 / 窗口失去焦点时，候选窗、提示条、钩子、定时器
// 都必须消失，不留任何会在屏幕上或系统派发里冒头的东西。
//
// 与「只是 hide()」的区别：
//   * hide()  只是 ShowWindow(SW_HIDE)，窗口对象还在、类还注册着，一旦哪条
//     路径漏判又 ShowWindow 就会重新冒出来；TOPMOST 窗口还活着本身就是
//     用户能感知的存在。
//   * retire() 直接 destroy() 窗口 + 撤掉所有钩子 + 停掉定时器，下次真正
//     激活时按需重建（建窗成本远小于「挡住用户鼠标」的代价）。
void ChaosetTIP::retireUiCompletely() {
    if (contextMenuTracking_) {
        // 菜单模态期间只记下待退场（切走输入法 / 失活通知都走这里），不销毁以菜单
        // owner 身份的候选窗；菜单关闭后由 setContextMenuTracking 补做。
        menuRetirePending_ = true;
        return;
    }
    // 1) 候选窗/提示条：销毁而不是隐藏（destroy 内部会把 g_live* 计数归还）。
    endCandidatesUiElement();  // UILess 协商一并收口（EndUIElement 幂等）
    candidateWnd_.setActiveGate(false);
    candidateWnd_.destroy();
    toast_.destroy();
    // 2) 所有钩子（全局前台钩子只在激活时挂，这里撤销即回到「零钩子」）。
    unhookForeground();
    // 3) 释放后台闲置的 daemon 连接：失焦/后台预激活实例不得长期霸占管道连接（FIFO 入队，
    //    不打断任何在飞请求；重新激活时由 ensureEnginePump/engineAvailable 自动恢复）。
    releaseIdleEngine();
    // 4) 焦点锚点与联想态作废：它们只对「刚才那个窗口」有意义。
    caretFound_ = false;
    caretFromMouse_ = false;
    clearAssociate();
}


// TSF 档案信号确认切走时的统一收口：上报 active 0（托盘隐藏）+ 彻底退场
//（事件驱动，无心跳）。调用方只有两个档案 sink 的失活/其它档案激活分支
//（tip_profiles.cpp）；激活状态迁移只由通知驱动，按键路径零查询。
void ChaosetTIP::switchToInactiveProfile() {
    inputActive_ = false;
    profileActive_ = false;
    focused_ = false;
    postActiveReport(false, enMode_, false);
    retireUiCompletely();
    suspendShiftHoldOnFocusLost();
    static volatile LONG logged = 0;
    if (InterlockedCompareExchange(&logged, 1, 0) == 0 && diagBudget()) {
        diagPrintf(L"tsf.log",
                   "输入法档案已切走（切换到其它输入法或键盘布局）：停止处理按键并隐藏托盘\n");
    }
}


bool ChaosetTIP::bailOutIfInactive() {
    if (inputActive_) {
        candidateWnd_.setActiveGate(true);
        return false;
    }
    // 非激活：**绝对零动作**（2026-11-07 用户要求：没激活时不要处理任何
    // 东西、不要拦截按键、不要获取鼠标事件）。这里不 retire、不查询档案、
    // 不写盘、不动钩子/候选窗——清理已在 active→inactive 迁移时完成。
    static DWORD lastInactiveLog = 0;
    const DWORD nowLog = GetTickCount();
    if (diagBudget() && (lastInactiveLog == 0 || nowLog - lastInactiveLog >= 5000)) {
        lastInactiveLog = nowLog;
        diagPrintf(L"tsf.log",
                   "按键原样透传（未匹配拼音的原因）：TIP 输入闸门未开启（focused_=%s，档案缓存=本输入法 %s）。若此时确实在本输入法中文模式，请把本行反馈给开发者\n",
                   diagYes(focused_), diagYes(profileActive_));
    }
    return true;
}


void ChaosetTIP::applyPendingStaleReset() {
    if (!pendingStaleReset_) return;
    pendingStaleReset_ = false;
    // 用户用数字键确认过的段不能丢：与 OnSetFocus(FALSE) 同语义，先落盘
    //（挂起清理只该丢未确认的拼音，不该丢已确认文本）。
    if (!confirmedPreedit_.empty() && composition_ != nullptr) {
        const std::string all = confirmedPreedit_;
        confirmedPreedit_.clear();
        commit(compCtx_, all);
    }
    // **必须先结束 TSF 合成本身**（2026-11-05 实机）：只清本地状态的话，
    // 宿主文档里的预编辑文本会原样留着——开始菜单失焦重开后旧拼音还在，
    // 原因就在这里。endComposition 会对合成所属上下文发编辑会话，
    // 把预编辑文本从文档里删掉。
    endComposition();
    resetSession();
    comp_ = chaoset::Comp();
    confirmedPreedit_.clear();
    clearAssociate();
    candidateWnd_.hide();
}


// AppContainer 宿主不能 CreateProcess：请求 daemon 代拉起 UI 宿主（IPC ui）。
// **只入队**（ShellWorker 线程执行）；保留函数名/调用形态供 checkuiparity
// 静态契约，实际实现见 ensureUiHostByDaemonWorker / session_.ensureUiHost。
bool ChaosetTIP::ensureUiHostStartedByDaemon(bool settings) {
    postEnsureUiHostByDaemon(settings);
    return true;
}


// 把当前中英模式写进线程级隔间，供 Windows 输入指示器显示。
// 语义（微软《predefined compartments》）：非零 = 键盘打开（中文输入）。
// 值直接取 enMode_（不经过 currentEnglish()）：避免作用域/权威同步逻辑
// 在隔间写入路径上递归，也保证写完的值就是本实例刚应用的模式。
void ChaosetTIP::syncModeCompartment() {
    if (modeCompartment_ == nullptr) return;
    VARIANT var;
    ZeroMemory(&var, sizeof(var));
    var.vt = VT_I4;
    var.lVal = enMode_ ? 0 : 1;  // 非零 = 键盘打开（中文）
    const HRESULT hr = modeCompartment_->SetValue(clientId_, &var);
    VARIANT back;
    ZeroMemory(&back, sizeof(back));
    const HRESULT hrGet = modeCompartment_->GetValue(&back);
    // 日志只留失败（2s 限流、异步写盘）：成功路径不再每进程写一条。
    const bool failed = FAILED(hr) || FAILED(hrGet);
    static DWORD lastFailLog = 0;
    const DWORD now = GetTickCount();
    if (failed && diagBudget() && (lastFailLog == 0 || now - lastFailLog >= 2000)) {
        lastFailLog = now;
        char hrBuf1[160], hrBuf2[160];
        diagHrText(hr, hrBuf1, static_cast<int>(sizeof(hrBuf1)));
        diagHrText(hrGet, hrBuf2, static_cast<int>(sizeof(hrBuf2)));
        diagPrintf(L"tsf.log",
                   "写入系统「中/英」线程隔间失败：当前目标模式=%s 写入结果=%s 回读结果=%s 回读值=%ld\n",
                   diagModeText(enMode_), hrBuf1, hrBuf2,
                   static_cast<long>(SUCCEEDED(hrGet) ? back.lVal : -1));
    }
}


void ChaosetTIP::toggleEnMode(ITfContext* pic) {
    // 翻转：读当前（可能来自 UI 宿主的权威值）→ 取反 → 写回。
    storeEnglish(!currentEnglish());
    if (diagBudget()) {
        // 记录切换后的模式（中文/英文）、作用域与是否有未上屏组词——替代原先晦涩的
        // enMode=0/1（1 其实是英文）与 comppid/samewnd 组合。
        bool prevEn = !enMode_;
        const char* scopeText = (cachedModeScope() == ModeScope::Process) ? "每进程独立" : "全局共享";
        diagPrintf(L"tsf.log",
                   "Shift 切换中英模式：%s → %s（作用域：%s，切换时有未上屏组词：%s）\n",
                   diagModeText(prevEn), diagModeText(enMode_), scopeText,
                   diagYes(isComposing() || !confirmedPreedit_.empty()));
    }
    // 模式切换收尾：已确认段先落盘，纯拼音按旧语义丢弃。
    //
    // 没有未上屏内容时切中英纯本地处理，零 IPC（少一次无意义往返）。
    //
    // 保留 resetComposition 语义：只丢组词、**保留** prev/history，
    // 所以「切模式把刚上屏的词也忘掉」的问题不会回来。
    const bool pending = isComposing() || !confirmedPreedit_.empty();
    if (pending) {
        flushOrCancel(pic);
    } else if (!dpScheme_.empty()) {
        // 双拼例外：引擎可能持有「暂存首键」(dpPending)，壳侧 comp_ 为空
        // 也看不见它，必须让 daemon 清一次，否则下一轮会拿旧首键解码。
        resetComposition();
        comp_ = chaoset::Comp();
    } else {
        comp_ = chaoset::Comp();  // 全拼且无未上屏内容：零 IPC
    }
    candidateWnd_.hide();
    // 模式提示只有一个出口：单例 UI 进程的任务栏指示器。不再有浮动 toast
    // 兜底——那正是用户看到的「输入光标附近 / 鼠标附近也在提示」的来源
    //（2026-11-05 用户反馈：三处同时提示 + 任务栏多个图标）。
    // storeEnglish() 已经上报过，这里不再重复（每次按键一次管道往返太贵）。
}

// ---- worker 消息回投入口（message-only 窗口 → TIP 线程）----
// 托盘可见性与中英状态完全由 TSF 信号事件驱动（无周期定时器/心跳）：
//   * 显示（active 1）：Activate / ITfActiveLanguageProfileNotifySink 激活通知 /
//     ITfThreadFocusSink / ITfKeyEventSink::OnSetFocus(TRUE) / 前台回到本进程，
//     在「激活档案是本输入法 + 本进程在前台」或激活迁移时上报（见 updateInputActive
//     与 Activate 的托盘显示上报注释）；重复事件重播用于 UI 宿主重启后自愈；
//   * 隐藏（active 0）：只有输入法被切走——档案 sink（失活通知 /
//     ITfInputProcessorProfileActivationSink）与 Deactivate 档案复核收口到
//     switchToInactiveProfile；失焦/停用/前台离开一律不上报（issue #3）。
// 模式变化另发 mode 命令。
void ChaosetTIP::onWorkerForeground(HWND fg) { onForegroundChanged(fg); }

// worker 异步查到的权威模式（System 档校准）：只在没有「本地刚切换」时采纳。
// 否则 Shift 切换后、UI 宿主还没把新值写回 HKCU 的窗口期内，这个旧结果会把
// 刚切的状态翻回去（500ms 防回抖窗，与 currentEnglish 的 TTL 同步刷新配合）。
void ChaosetTIP::onWorkerModeAuthority() {
    if (cachedModeScope() != ModeScope::System) return;
    const DWORD now = GetTickCount();
    if (lastLocalToggleTick_ != 0 && now - lastLocalToggleTick_ < 500) return;
    if (g_modeAuthorityValid.load() != 0) {
        enMode_ = g_modeAuthorityEnglish.load() != 0;
        lastAuthoritySyncTick_ = now;
        syncModeCompartment();
    }
}

void ChaosetTIP::onWorkerShowToast(int id) {
    if (id == 1) showToast(L"设置窗口打不开：chaoset-ui.exe 未运行", true);
}

// 每 TIP 的引擎线程把结果回投到本线程：取走并按序应用（tip_async.cpp）。
// 这里只做内存/TSF 编辑，绝不再发 IPC。


// UiElementHost：UILess 宿主经 ITfUIElement::Show 通知显示/隐藏。
// shown=FALSE（宿主要求隐藏候选 UI）时收起自绘浮窗——宿主接管渲染场景
// 本壳浮窗本就未显示，hide 幂等；shown=TRUE 无需动作（数据经
// UpdateUIElement 持续刷新）。
void ChaosetTIP::onUiElementShow(BOOL shown) {
    if (!shown) candidateWnd_.hide();
}
