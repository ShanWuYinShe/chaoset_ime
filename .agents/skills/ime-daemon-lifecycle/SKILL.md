---
name: ime-daemon-lifecycle
description: chaoset_ime 守护进程（chaosetd）与 macOS 输入源（TIS）/ Windows TSF 的生命周期排障：多实例、僵尸套接字、首字母丢失、菜单栏重复条目、LaunchAgent 自启、输入源被杀、Windows 安装后只有英文、命名管道/懒启动失败。触发：活动监视器里出现多个 chaosetd、切换输入法后首字母丢失或打不出字、菜单栏/系统设置出现多个 Chaoset、装完输入法从菜单栏消失、kill daemon 后不自动恢复、TIS 条目数不是 2、Windows 首键无候选。
---

# 守护进程与输入源生命周期（本项目专用）

两类高频现象根因相通：后台出现多个 chaosetd；切换到这个输入法后首字母丢失、打不出字。
按下面的顺序查最快。

## 零、系统高负载时打字卡顿 / 候选窗慢半拍

**先查 daemon 的 QoS，不要先怀疑引擎或语言性能。**

- 现象：系统忙（编译/渲染/多任务满载）时按键明显延迟、候选窗慢半拍，
  空闲时一切正常。
- 根因：macOS LaunchAgent 未声明 `ProcessType` 时按 **Background** 调度，
  系统高负载下 CPU 被节流，daemon 的 IPC 往返 p99 从 ~7ms 恶化到数百毫秒，
  候选/预编辑更新肉眼可见地落后于按键。
- **慢响应不丢键、不断连**：三端读路径都没有硬超时（macOS 异步管线
  `unboundedRead`、Linux `Daemon::setDeadlineMs(0)`、Windows 引擎线程
  `setDeadlineMs(INFINITE)`）；macOS 的 250ms 只是**写超时**
  （`DaemonTransport.swift` 的 `SO_SNDTIMEO`）。首字母丢失/打不出字是另一条
  链路，见第一章，不要记到 QoS 账上。
- 检查：`plutil -p ~/Library/LaunchAgents/ime.chaoset.daemon.plist | grep ProcessType`
  必须看到 `"ProcessType" => "Interactive"`。
- 修复：`shims/macos/install.sh` 生成 plist 时已带
  `<key>ProcessType</key><string>Interactive</string>`；手工补 key 后
  `launchctl bootout gui/$(id -u) <plist>` + `launchctl bootstrap gui/$(id -u) <plist>`
  让新调度生效。
- 实测口径：同机 8 核 `yes` 满载、600 次 IPC 采样比较 p99（不写死数字）——未声明
  ProcessType 时 p99 会恶化到数百毫秒；声明 `Interactive` 后回到毫秒级。换机或负载
  变化按同一口径重测。

## 一、「打不出字 / 首字母丢失」的排查顺序

**不要一上来怀疑壳的按键逻辑**，先确认 IPC 通道是否真的通。

### 第 1 步：套接字是不是僵尸

```bash
SOCK="$HOME/Library/Application Support/chaoset/chaoset.sock"
ls -li "$SOCK"                                   # 磁盘 inode
lsof -p $(pgrep -f 'Application Support/chaoset/chaosetd') | grep unix
python3 -c "
import socket,sys
s=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM); s.settimeout(3)
try: s.connect('$SOCK'); print('可连接')
except Exception as e: print('失败:',e)
"
```

判定：**套接字文件存在 ≠ 有进程在 listen**。若 connect 报
`ECONNREFUSED (errno 61)` 而 daemon 进程还在跑，就是僵尸——daemon 持有的
unix socket 对象（lsof 里那串 `0x...`）与磁盘上的 inode 不是同一个。

成因：daemon 启动时若在 listen 前删除套接字文件，会误删另一个运行中
daemon 的套接字。现行实现（Rust）用 flock 单实例锁规避（`crates/chaosetd/src/singleton.rs`）。

### 第 2 步：daemon 是否被 SIGTERM 打断

```bash
launchctl print "gui/$(id -u)/ime.chaoset.daemon" | grep -E 'state|last exit'
```

`launchctl kickstart -k` 与各平台 init 都用 **SIGTERM**。反例：只监听 SIGINT——进程被
直接杀死 → 用户词典来不及落盘、套接字残留成僵尸。现行实现同时监听 SIGTERM 并在退出时
删除套接字。

### 第 3 步：壳在 IPC 失败时是否吞键

见 `shims/macos/src/KeyRouter.swift` 的字母分支（`ChaosetController.swift` 只保留 IMK 核心/生命周期）。**铁律：任何情况下
都不能丢键**——daemon 不可达时必须 `passThrough` 放行原键，绝不能
`current = nil; return true`（那正是首字母凭空消失的直接原因）。

### 第 4 步：慢响应是否与 daemon 侧尖峰咬合

```bash
# daemon（Rust）没有 GC 停顿，单键处理在微秒级。若壳偶发拿不到响应，先查：
# daemon 是否刚启动/正在重建词库 .bin 缓存（首次解析大 TSV 的短暂窗口）、
# 系统是否高负载、是否多个 daemon 在抢单实例锁。
```

现行实现（三端契约见 `chaoset-architecture` skill「零阻塞契约」与 `docs/ui-parity.md`）：

- **读路径无硬超时**：请求完整发出后一直等 daemon 回包——macOS 异步管线
  `unboundedRead`（`DaemonTransport.swift` 用 `poll` 等数据或 `abort()` 唤醒）、
  Linux `Daemon::setDeadlineMs(0)`、Windows 引擎线程 `setDeadlineMs(INFINITE)`。
  慢响应不丢键、不丢组词，只让候选/预编辑更新变慢。
- **250ms 只是写超时**（macOS `SO_SNDTIMEO`，`DaemonTransport.swift`）：请求帧写不完
  才断连——帧不完整，字节流无法再对齐。
- **只有有界读路径有读超时**（Windows worker/设置窗 200ms、Linux 默认 300ms、
  Rust 客户端 `crates/chaoset-ipc` 默认 5s）：读超时**保留连接与会话**，迟到响应记入
  `staleResponses` 后按帧长丢弃；只有「一个字节都没消费」的干净超时才保留，部分读取 /
  EOF / 写超时 / 对端关闭必须断连。
- **重试纪律**：幂等方法（`nextPage` 等）可重试；`input`/`backspace`/`selectPrefix`
  等有状态方法不得盲目重发，必须用 `base` 做幂等重放（macOS
  `EngineClient.input(_:base:rebuild:)`、Linux `EnginePump` 的 `kRebuild`（走
  `Session::input(..., base)`）、
  Windows `kRebuild`）。
- 连接真断了才靠壳的懒启动/重连逻辑恢复。

## 二、多实例 / 重复条目的排查

### 进程重复

```bash
pgrep -fl 'Application Support/chaoset/chaosetd'   # 应恰好 1 条
```

若 >1：先看是否**自己探测时起的临时进程**（路径是 /tmp/xxx.sock 而非
Application Support），别急着当成 bug。真正的双实例是单实例锁缺失导致的，
现在 `<socket>.lock` 的 flock 会拒绝第二个。

若 daemon 路径是仓库 `shims/macos/build/chaosetd` 而不是已安装 app 的
`Contents/Resources/chaosetd`，是开发机旧构建产物被 IME 拉起：kill 掉并删除
`shims/macos/build` 里的旧 app/daemon，再启动 app 内 daemon；发布包用户不会遇到。

### 菜单栏/系统设置出现多个 Chaoset

两个独立原因，都要查：

1. **TIS 表里有重复实例**（同一 InputSourceID 出现多条属性相同、指针不同的记录）：
   ```bash
   cd shims/macos && ./build/tis list | grep -c chaoset   # 应为 2（父容器 + Pinyin）
   ```
   根因是重复调用 `TISRegisterInputSource`：TIS 没有反注册 API，同一 bundle 每多调
   一次，**当前登录会话**的输入源表就多一条记录。预防靠安装/升级幂等：`tis register`
   先按 bundle id 查 TIS 表、已登记则跳过；`install.sh` / GUI 安装器 / `reregister.sh`
   统一走随包 `tis register`，**不要在安装/重注册代码里直接调 `TISRegisterInputSource`**
   （由 `checkuiparity` 的「macOS 输入源登记幂等」组断言）。
   已出现重复时：`./build/tis dedupe` 是尽力而为（全部 disable 让 TIS 合并、再只启用
   一个，直接 enable 无效）；**当前 macOS 实测同一登录会话内（含跨进程重试）条目数不变**，
   此时唯一可靠修法是**注销重登**——登录扫描会按「已装 app + HIToolbox 首选项」重建表。
   `tis dedupe` 在仍无法合并时会明确提示需要注销重登，不再谎报“已消除”。
   升级/覆盖安装前 `install.sh` 会先停旧 IME 与旧 daemon 再替换 app，并把用户词典备份到
   `~/Library/Application Support/chaoset/backups/userdict-<时间>.json`（保留 5 份）：
   旧 IME 存活时替换 bundle 可能重复登记；旧 daemon 退出时可能把旧格式用户词典写回。
   重登前先确认 `AppleEnabledInputSources` 里只有 1 个父容器 + 1 个 Pinyin 条目：
   `defaults export com.apple.HIToolbox - | grep -c Chaoset`（备份用同一命令导出到文件）。
2. **父容器被禁用**：反例是 `tis sync` 把父容器 `ime.chaoset.inputmethod.ChaosetIME`
   也 disable——它是 TIS 骨架节点（系统「简体拼音」同样是 mode+container
   两条且都启用）。禁用会触发系统清空 `AppleEnabledThirdPartyInputSources`，
   表现为**装完输入法从菜单栏整个消失**。现行 `tis sync` 只禁用 .Hans 历史模式。

正确的 TIS 结构（与系统输入法一致）：

| 条目 | type | selectable |
|---|---|---|
| `...ChaosetIME` | TISTypeKeyboardInputMethodModeEnabled | false（容器） |
| `...ChaosetIME.Pinyin` | TISTypeKeyboardInputMode | true（可点） |

**菜单栏只会列出 selectable 的那条**。若 `tis list` 是 2 条但菜单栏显示更多，
是 `TextInputMenuAgent` 持有陈旧缓存——`killall TextInputMenuAgent` 让它重建。

## 三、安装/自启相关

- **LaunchAgent 必须由 install.sh 写入**：反例是只 kickstart 已存在的 plist——全新机器
  没有该 plist，打不出中文。检查：`launchctl print gui/$(id -u)/ime.chaoset.daemon`。
- **三端都有懒启动兜底**：LaunchAgent 缺失/被 bootout/安装后未重新登录时，
  `EngineClient.spawnDaemonIfNeeded` 会在连接失败后拉起 app 内 daemon（5 秒节流、
  不阻塞主线程），与 Windows TSF、Linux 引擎一致。排查时看
  `log show --predicate 'subsystem == "ime.chaoset.inputmethod"' --last 5m`：
  出现「chaosetd 懒启动已发起」说明是兜底路径在起作用，应回头查 LaunchAgent；
  出现「懒启动 daemon 失败」是 app 内 `Contents/Resources/chaosetd` 缺失或不可执行。
  launchd 已在跑时多起的实例会因 `<socket>.lock` flock 失败立刻退出，属正常。
- `bootout → bootstrap → kickstart` 三层有竞争：bootout 是异步的，要等它在域里
  真正消失再 bootstrap，且不要紧跟 kickstart（会杀掉刚拉起的进程）。
- 就绪判定**必须用真实 IPC 往返**（`build/smoke`），不能只看套接字文件存在
  或盲目 sleep。

## Windows 守护进程

安装器不启动 daemon。daemon 由当前交互用户启动，两处入口：登录时的
`HKLM\...\Run` 值（REG_EXPAND_SZ，按用户展开 `%LOCALAPPDATA%`）与 TSF 首次
激活/首键的懒启动；都传 `-pipe -seeddict`。

- 管道名 `\\.\pipe\chaoset-<当前用户 SID>`；安全描述符 = DACL（当前用户 +
  SYSTEM + ALL APPLICATION PACKAGES）+ 低完整性标签 `S:(ML;;NW;;;LW)`。
  只有命名管道，没有 TCP 传输/端口。
- **AppContainer 宿主（Windows 11 开始菜单、搜索框、UWP）**：壳在
  AppContainer 里**不发起进程**（`CreateProcessW` 会让子进程继承 AppContainer
  身份，写错用户目录、抢同一管道名），只负责连已在运行的 daemon。所以：
  - 「开始菜单/搜索框里打不出中文、普通程序里正常」= AppContainer 连不上或写不进。
    查点按顺序：① daemon 在不在（`%LOCALAPPDATA%\Chaoset\chaosetd.log`）；
    ② 管道安全描述符是否含低完整性标签（缺了就是「能连不能写」，见
    `crates/chaosetd/src/server/pipe.rs` 的 SDDL 构造）；③ AppContainer 宿主日志（可能在
    `%LOCALAPPDATA%\Packages\<包族>\LocalState\Chaoset\`）。
  - 恢复手段：在任意**普通程序**（记事本、浏览器）里打一次字触发懒启动，
    之后 AppContainer 宿主即可用。
- 候选只有英文：先看 daemon 日志是否启动、是否有 `ipc 连接 network=pipe`；
  再看 `tsf.log` 的 `daemon lazy start`、`pipe connect failed`、
  `daemon request failed`。
- 手动复现：`chaosetd.exe -pipe -dict ... -seeddict ... -userdict ... -log ...`，
  再用 `chaosetctl.exe client -pipe` 验 IPC（唯一命令行工具；不认 `chaoset-cli.exe`）；
  不要以管理员身份启动 daemon。
- **「打开程序后不能立马输入中文 / 记事本打不出字，其它程序正常」**：先看 `tsf.log` 里该
  宿主进程有没有 `input active=1`（每进程只记一次）——没有就是激活闸门从未打开。闸门
  `inputActive_` 由焦点 sink（`OnSetFocus`/`OnSetThreadFocus`/`OnActivated`）推进，
  WinUI/XAML 宿主可能只投递按键、不投递焦点 sink；`OnTestKeyDown`/`OnKeyDown` 入口按
  `isActiveTip()` 最近缓存 `profileActive_` 预筛补一次激活（`ensureActiveForKeyDown`），生效会记
  `input active=1 via key recovery`。若日志里是 `activetip query hr=... match=0`，说明
  `GetActiveProfile` 在该宿主里返回的不是本输入法——根因在档案查询而不是焦点 sink，
  按需激活救不了，要另开 issue。
  「等一会就能输入」属 daemon 懒启动窗口（引擎线程连接 → 重建），不是本条。
- **候选窗位置闪烁 / 宿主输入框跟着抖**：XAML/CoreText 宿主没有 GDI caret，对刚 `SetText`
  的范围 `GetTextExt` 会间歇失败；同一次合成内 `render` 探不到锚点时保留已探到的锚点
  （只有从未探到才走鼠标兜底），候选窗 `SetWindowPos` 带 `SWP_NOOWNERZORDER`（不抬升 owner
  窗口组）。排障看 `candidate window create FAILED` / `render: preedit not written`；
  复现必须在 Win11 新版记事本（Win10 经典记事本是 EDIT+CUAS，不是 XAML 宿主，不复现）。
- 安装/升级不得强杀用户程序或系统输入宿主；被占用 DLL 由改名/重启替换。
- 设置窗导入词库后重启 daemon 走 detached 启动，不能用等待进程退出的
  `settingsRunProcess`。

## IPC 超时与断连韧性（三端）

契约在 `shims/common/ipc/core.{hpp,cpp}`、`shims/windows/src/transport.hpp`、
`shims/macos/src/DaemonTransport.swift`。引擎线程本身用**无界读**（见第一章第 4 步），
不会产生读超时；下面这些分支管的是**有界** I/O 路径（Windows worker/设置窗 200ms、
Linux 默认 300ms、Rust 客户端 `crates/chaoset-ipc` 5s）与 `core_test` 的脚本化传输：

- **读超时 ≠ 连接坏了**：请求已完整发出，daemon 只是慢。保留连接与会话，把这次响应
  记为「迟到待丢」（`staleResponses_`）——daemon 的 `Session` 原地保留，下一键就是
  正常增量输入。断连会让会话随连接消失、已输入拼音全丢。
- **退格/翻页失败时的处置（输入法铁律：不丢键、不误删、失败路径不长副作用）**：
  - 退格类（`backspace`/`backspaceWord`）失败要**保留组词与按键**：放行给宿主会误删文档内容，
    而把 `current` 置空 + `flushConfirmed` 则会在失败路径上把已确认段强行上屏；两者都是错的。
    macOS `KeyRouter` 用 `guard let comp = engine.backspace…else { refresh(client); return true }`，
    Linux `handleBackspace` 在 `!comp.ok` 时直接 `return true`。下一次 `input` 带 base 重放会
    把 daemon 侧状态修正回来。
  - 翻页失败**原样放行**（`passThrough`）：翻页键在宿主里无破坏性，绝不吞键；方向键翻页在
    组词态已消费时失败则保持不动（不放行，否则光标会跑）。
  - Windows 异步管线：退格先在本地乐观回放（`backspaceLocally`，`tip_desync.cpp` 只保留
    这个与引擎无关的编辑原语），失败结果不弹出乐观项，按键与组词都不丢；引擎线程侧用
    `sessionDesynced_`（`shims/windows/src/engine_pump.cpp`）+ `kRebuild` 整串重建恢复
    （`tip_async.cpp` 的 `markEngineLost` → `scheduleRebuild`，`base`=壳侧已解码前缀、
    `text`=未解码按键）。
- **读超时后不得原样重放增量 `input`**：daemon 可能已经执行、只是响应迟到，原样重发
  会把同一段字符追加两次（预编辑 `aa`、上屏错字）。三端都必须把「壳侧已知的完整
  输入串」作为 `base` 传下去做**幂等重放**（daemon 先把引擎输入串整体置为 base 再追加
  text，与逐键输入同构）：macOS `EngineClient.input(_:base:rebuild:)`（`call` 层读超时
  直接返回、由 `input` 用 base 重放）、Linux `EnginePump` 的 `kRebuild`（`base` +
  壳侧完整输入串重放）、Windows 引擎线程的 `kRebuild`（`base` + 壳侧完整输入串重放）。
  新增读/写方法时先判断它是否
  幂等：非幂等方法（`input`/`backspace`）读超时后只能重建，不能盲目重试。
- **只有「一个字节都没消费」的超时才保留连接**：读超时若本次 `readAll` 已读进过字节
  （帧头部分到达、或跨 chunk 的前一段已完成），这些字节已从管道/socket 取出，随失败
  丢弃会让**帧边界永久错位**——保留连接只会让后续每次读取都解析到垃圾。三端判据：
  Windows `nothingConsumed = off == 0 && cancelled == 0`（`GetOverlappedResult` 取取消前
  已传输字节）、macOS/Linux `off == 0`；部分读取与 EOF 都必须断连，
  `drainStaleResponse` 遇到非干净超时也必须 `closeConn`（不能只清计数）。
- **写超时 / 对端关闭 / 帧体读到一半才超时 → 必须断连**：请求帧或响应帧已不完整，
  字节流无法再对齐。
- **连续读超时超过 2 次 → 断连重整**：daemon 持续跟不上时避免请求无限积累。
- **迟到响应靠响应循环兜住，不能只靠「发请求前 drain 一次」**：drain 自身也可能超时，
  迟到帧可能直到本次请求发出后才到。`call` 读响应时若 id 不匹配且 `staleResponses_ > 0`，
  按计数丢弃该帧并继续读本次响应；计数为 0 的 id 错位才是真协议错位，仍断连。
- drain 的失败分流：头读**超时保留计数**（下次再试）、真断/EOF **清零**（待丢帧随连接
  消失，否则新连接会一直等一个永不来的旧帧）、帧体不完整断连。
- 判断「超时还是断开」的开关必须区分两者：Windows 看 `WaitForSingleObject`/`GetLastError`，
  macOS/Linux 看 `recv` 的 `EAGAIN`/`EWOULDBLOCK` 与 `n == 0`。三端都要实现
  `Transport::lastReadTimedOut()`（Linux 在 `UnixTransport`，声明在 `daemon.hpp`）。

### UT 纪律（`core_test.cpp` 的 `ScriptedTransport`，不依赖真实 daemon）

1. **「降级路径自身再失败」是必测时序**：drain 自身也会超时、迟到帧可能直到本次请求
   发出后才到——只测「drain 成功」会漏掉整条路径，表现就是「按不断连设计，仍然断连」。
2. **每条断连/保留分支都要有独立断言**：读超时不断连、迟到帧被丢弃后本次请求拿到
   自己的响应（不上屏错字）、连续超时超限断连、写失败断连、drain 头读超时保留计数、
   无待丢计数时仍断连、**部分读取后超时断连**、**drain 遇部分读取断连**。
3. 脚本化传输换脚本时必须重置消费游标（`resetSteps`）：只 `clear()` 不重置 `next_`
   会让下一轮从错误的 step 开始读，断言莫名失败。

### 全局热键与 Shift 记账的交互（Windows，改热键必看）

- UI 宿主 `RegisterHotKey` 成立时，系统**吞掉主键**（如 Space），但 Ctrl/Shift 的按下
  释放仍会投递给 TIP。TIP 的 Shift 空按状态机因此可能把「Ctrl+Shift+Space」误判成
  「单独轻按 Shift」，松 Shift 时再切一次中英 → **双翻转**（等于没切）并误 flush 当前组词；
  `mode_scope=process` 下还会绕过 UI 宿主的 no-op 改当前进程状态。
- 现行守卫：开始一次 Shift 按住会话时用 `GetAsyncKeyState` 查 Ctrl/Alt/Win 物理状态，
  已按住则 `sinceShift_ = true`（不是空按）；只在会话开始时查一次，正常打字零额外开销。
  由 `checkuiparity`「Shift 记账」组断言。
- 注册失败（组合键被占用）只记日志并降级为托盘左键；`MOD_NOREPEAT` 防按住重复切换；
  窗口销毁前必须 `UnregisterHotKey`（全局独占资源）。

## 四、验证命令（改完这一块必跑）

```bash
cd shims/macos
./verify.sh                    # 退出码 0=通过
./tests/equivalence.sh         # A 同源 / B 导入等价 / C 判定等价 / D 图标 / E 渲染尺寸 / F 双端视觉
./build/tis dedupe             # TIS 重复实例尽力合并（无效则注销重登）
```

## 五、CI 相关

### 本地只跑轻量项，重活交给 CI

提交前本地只需 `gofmt -l $(git ls-files '*.go')`（应无输出；剩余 Go = `cmd/chaoset-dictgen` 与
`tools/check*`）、`go build ./...` 与 `make vet`（静态契约检查，均秒级）；
`make build` 是 Go-free 的 Rust 构建（CLI + daemon + dictc），词库生成器另用 `make build-tools`。
本地跑测试会占用 CPU 影响正常使用电脑。其余由 CI 的并行 job 覆盖（各 job 结论与耗时以 `gh run view` 现取；
本地/CI 分工见项目 AGENTS.md「CI 门禁与本地验证分工」）：

| CI job | 覆盖内容 | 为什么不在本地跑 |
|---|---|---|
| lint | gofmt / go vet / workflow 结构 / 版本检查 / Windows GDI 契约 / 三端 UI 一致性（`check-uiparity`，含 Rust CLI 发行面）/ `make build`（Rust CLI+daemon+dictc） | 快，但统一在 CI 跑保证一致 |
| test | `go test ./...`（剩余 Go = dictgen + checker）+ `cargo test`（crates 与 Slint 设置中心）+ core_test（真实 Rust daemon） | 以 CI 实测为准 |
| race | `go test -race ./...`（剩余 Go 单测） | 最重的一项，本机耗时以 `time` 现测为准 |
| linux-e2e | 真实 ibus-daemon 下的组词/上屏/多实例隔离/中英切换/翻页；Linux 安装包自检（tar.gz/deb 必含设置窗模块与 `chaosetctl`） | 需要 dbus + ibus，占资源 |
| macos-build | Rust universal 构建（chaosetd/chaosetctl/chaoset-import）+ macOS 壳 + ZIP 安装包 + 等价性 + 双端视觉一致性 + Rust 设置存储单测 | swiftc/cargo 构建 2-3 分钟 |
| windows-build | `package_msvc.sh`（MSVC 编译 DLL/UI 宿主/`chaosetctl.exe` + NSIS 安装包 + ZIP 自检）；Go 无参与 | 需要 Windows runner + MSVC/NSIS，本机不装；每次提交都验证（不只在打 tag 时） |
| settings-windows | `windows-latest` 上真实运行 Rust `chaoset-config` 的 Windows 注册表存储单测（DWORD/REG_SZ 往返、类型损坏回退，测试后恢复键值）：`cargo test -p chaoset-config windows_store` | 需要真实 Windows runner，交叉编译验证不了注册表行为 |

本地真需要跑完整验证时，`make test`、`shims/linux/test-ci.sh`、
`shims/macos/tests/equivalence.sh` 都能直接执行（与 CI 同一套脚本）。
词库重新生成仍走 Go：`go run ./cmd/chaoset-dictgen ...`（`make build-tools` 只产出 `bin/chaoset-dictgen`）；
CLI 侧统一用 `chaosetctl version`（单行：版本/平台/rev/构建时间，工作区脏时带 dirty；daemon 侧 `chaosetd -version` 同口径）/ `chaosetctl client` / `chaosetctl userdict`。

### 陷阱：concurrency 的 cancel-in-progress 会取消正在跑的旧流水

`ci.yml` 里配了 `concurrency: group: ci-${{ github.ref }}, cancel-in-progress: true`。
连续 push 时**上一个运行会被标记 cancelled**——看到 Linux E2E 报
`##[error]The operation was canceled.` 时，先确认是不是被新 push 顶掉的，
不要当成代码失败去排查：

```bash
gh run list --limit 3                                   # 是否同一分支连续两次
gh run view <旧id> --json conclusion --jq .conclusion    # cancelled = 被取消，非失败
```

### 限制：macOS runner 排队

GitHub 会提示 "Due to capacity constraints, jobs targeting macOS arm64 runners
may experience longer queue times"。macos-build 排队是常态，不要因此去改 workflow；
但按 `github-ci-flow` 的通用规则：job 前置依赖已满足却处于 queued/waiting 超过 1 分钟
仍无 runner 获取（runner_name 为空、无 steps）时，直接重跑该 job
（`gh run view <run-id> --json jobs` 取 databaseId，再
`gh run rerun <run-id> --job <databaseId>`），重跑后继续跟踪当前 head 的 checks。

### linux-e2e 用 test-ci.sh（不用 test.sh）

`test.sh` 假设已经用 `setup-container.sh` 起好 docker 容器、经 `docker exec` 操作；
GitHub runner 本身就是一次性 VM，再套 docker 要多花时间拉镜像、装 ibus。
`test-ci.sh` 直接在 runner 上起 dbus + ibus-daemon 跑同样的断言。

常规 linux-e2e 交 CI 跑（runner 上直接起 dbus + ibus，无需套容器）。
本地要预演 `setup-container.sh` 时先看它的挂载方式——`docker run -v "$ROOT":/src`
是**本机绝对路径**的 bind mount，容器必须能按同一路径看到源码，所以：

- **本机 OrbStack**：Docker 默认按 `docker-workflow` 的远端执行口径，本机 OrbStack
  只在远端不可用时兜底，需手动打开、用完退出；它直连本机文件系统，脚本可直接跑。
- **默认远端 Docker（WSL over SSH）**：`-v` 里的 macOS 路径在远端不存在，容器会挂到
  空目录、构建必然失败——先 `offloadctl sync <仓库目录>` 同步到远端工作区，在远端用
  `offloadctl` 对应的工作区路径执行同一脚本（与 `docker-workflow`
  「compose 带 bind mount 时必须在远端执行」同口径）。

预演完清理容器（`docker rm -f chaoset-ibus`），不作为常规验证路径。

## 六、输入源置灰 / 无法选择

**现象**：菜单栏输入法列表里 Chaoset 变灰，点不过去；系统设置仍能看到条目，
tis list 也显示 enabled。先不要重装输入法，也不要反复重启 daemon——这大概率是
macOS 的**安全键盘输入（Secure Event Input）**，第三方输入法会被系统暂时禁用。

    PID=$(ioreg -l -w 0 | grep -o 'kCGSSessionSecureInputPID=[0-9]*' | head -1 | cut -d= -f2)
    echo "secure-input PID=$PID"
    if [ -n "$PID" ]; then
      ps -p "$PID" -o pid,comm,args
      lsof -p "$PID" 2>/dev/null | grep -m1 '\.app/'   # 定位是哪个 app
    fi

- 有 PID：该进程正持有安全输入（常见于 Chrome 的密码框/密码管理器、终端
  Secure Keyboard Entry、远程桌面、解锁弹窗）。在该进程释放安全输入前，
  Chaoset 等第三方 IME 在菜单里会一直灰；这不是 daemon、TIS 或词库故障。
- 释放：切回普通输入框、关闭密码页/弹窗；仍不释放就正常退出该进程（先 ⌘Q，
  不要直接 kill -9），必要时注销重登。释放后上面的命令应无输出。
- 无 PID 但菜单仍灰：killall TextInputMenuAgent 让菜单重建；再核对
  cd shims/macos && ./build/tis list | grep -c chaoset 为 2，
  defaults read com.apple.HIToolbox AppleEnabledInputSources | grep -c ChaosetIME ≥ 1。
  两处都正常仍灰，优先怀疑安全输入释放不彻底或另一个进程重新占用了它。
- tis list 的 [*] 只表示条目 enabled；安全输入开启时菜单仍会禁用第三方输入法，
  所以不能用它否定安全输入这个根因。
- 安全输入已释放但菜单仍灰时，强制选中一次再刷新菜单代理：

      cd shims/macos
      ./build/tis select ime.chaoset.inputmethod.ChaosetIME.Pinyin
      killall TextInputMenuAgent

  `TISSelectInputSource` 成功且 TIS 属性 `selected=true`，说明系统层已允许选中，
  菜单灰色通常只是 `TextInputMenuAgent` 的陈旧缓存；必要时用 AX 检查状态菜单项
  `enabled` 是否为 true。

### 第三方输入源启用记录被清空

如果 TIS 表里仍有父容器 + Pinyin 两条、但输入菜单整条消失或 Chaoset 菜单项
enabled=false，检查第三方输入源启用记录：

    defaults read com.apple.inputsources AppleEnabledThirdPartyInputSources

- 返回空数组（或没有 Chaoset）时，菜单不会真正选中本输入法。父容器被
  disable、安装/刷新竞态或系统设置重写都可能清空该列表。
- 仅靠 TIS 命令不够：install.sh / reregister.sh 会幂等刷新输入源表与首选项并
  把菜单项画出来，但不负责把条目重新加入这个系统列表。完成修复必须在
  **系统设置 → 键盘 → 输入法 → 编辑 → +** 里重新添加 Chaoset，或注销重登让
  登录扫描重建。
- 此时 tis select 可能返回 0 或 -50，但 selected 仍为 false；不能用它证明
  已恢复。以系统设置添加后，菜单里能实际切换为准。
