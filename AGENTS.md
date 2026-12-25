# chaoset_ime

跨平台中文输入法：Rust 引擎与守护进程（`crates/chaoset-engine` + `crates/chaosetd`） + IPC（`crates/chaoset-ipc`；Unix socket / Windows 命名管道） + 平台原生薄壳（macOS IMK / Windows TSF / Linux C++/libibus）。**发行面 100% Rust**：引擎、daemon、设置（`crates/chaoset-config`）、IPC、词库导入/用户词典（`crates/chaoset-tools`）与命令行（`crates/chaosetctl` 单二进制 multicall）全部是 Rust。Go 只保留构建期词库生成 `cmd/chaoset-dictgen` 与静态检查 `tools/checkuiparity|checkworkflows|checkgdi`（及对应单测）。

通用约束以全局 `~/AGENTS.md` 为准，本文件只做项目特有补充。

## 架构契约入口

三端架构、进程/IPC 边界、零阻塞、异步引擎、托盘/候选窗、设置中心与跨端不变量统一维护在按需 skill `chaoset-architecture`。改三端壳、daemon、IPC、线程/生命周期或 UI 行为前先加载；本文件不再复写。

## macOS 输入源图标

图标固定为 22×16 keycap，五个 TIS 键共用同一文件；改尺寸、形态、配色或键映射前必须先问用户，并加载 skill `macos-imk-shell`「macOS 输入源图标（禁止回退）」。

## CI 门禁与本地验证分工

- 本地（提交前，秒级）：

  ```bash
  gofmt -l $(git ls-files '*.go')   # 应无输出（剩余 Go = dictgen + checker）
  go build ./...                    # 约 1s
  make vet                          # 约 3s；静态分析（go vet + workflow 结构与加固 + 版本号单一真源 +
                                    # Windows GDI 契约 + Direct2D 动态加载契约 + 三端 UI 一致性 check-uiparity），改 UI/壳代码前必跑
  ```

- CI 覆盖（`.github/workflows/ci.yml`；job 列表与数量以该文件为准，关键 job 由 `make lint-workflows` 断言存在）：`lint`（gofmt / `make vet` / `make build`）、
  `test`（`make test`：剩余 Go 工具单测 + `cargo test`）、`race`（`make race`，剩余 Go 单测的 race 检测）、
  `linux-e2e`（真实 ibus 端到端 + 设置入口启动器冒烟 + Linux 安装包自检）、`macos-build`（macOS 壳构建 +
  universal 自检 + ZIP + 等价性/视觉一致性/按键路由 + Rust 设置存储单测）、`windows-build`（MSVC/NSIS 安装包，
  经 `shims/windows/package_msvc.sh`）、`settings-windows`（`cargo test -p chaoset-config` 的 Windows 注册表
  存储单测）。**Go 相关步骤只在 lint/test/race 三个 job 出现，其余 job 不装 Go**。
  各 job 覆盖范围、本地复跑方式与 CI 陷阱见 skill `ime-daemon-lifecycle`「五、CI 相关」。
- **workflow 加固契约（`make lint-workflows` 机器断言，不得回退）**：全部 `uses:` 固定到完整 commit SHA 并在行尾注释版本（如 `actions/checkout@<sha> # v7`，不用 `@vN` 浮动 tag），新版本由 Dependabot 按周提 PR（`.github/dependabot.yml`）；两个 workflow 顶层 `permissions: contents: read`，只有 `release.yml` 的 release job 在 job 级覆盖 `contents: write`；每个 job 都声明 `timeout-minutes`。`release.yml` 的 test job 在 `CHAOS_VERSION_TAG` 非空（push tag 触发）时执行发版门禁：CHANGELOG.md 必须有 `## vX.Y.Z（日期）` 标题、不得残留 `## 未发布`、tag 提交必须是 `origin/main` 的祖先（checkout 用 `fetch-depth: 0`）；三端 `upload-artifact` 必须 `if-no-files-found: error`，Release 必须 `fail_on_unmatched_files: true`，产物缺件不发。
- CI 覆盖不到、必须本地/真机验证的：三端真实桌面输入与外观——macOS 系统设置/菜单栏/HUD 的输入源图标实际渲染、
  Windows 在资源管理器/开始菜单等宿主里的托盘与中英切换、Linux 桌面 ibus 集成，以及安装/升级/卸载
  与设置中心人工交互；CI 只做静态契约、构建与无头/单元验证。
- 发布门禁不变：`v*` tag 只由用户推送并触发 `release.yml`（见下节「发布必须由用户触发」）。

### 按需手动执行（重活仍以 CI 结果为准）

日常不在本地跑这些目标，调试/复现时才用；CI 已覆盖同等验证：

```bash
make build       # Rust CLI + daemon + dictc：bin/chaosetctl、bin/chaosetd、bin/chaoset-dictc
                 # （Unix 另出 chaoset/chaoset-cli/chaoset-import/chaoset-userdict/chaoset-settingsctl 软链；Windows 为副本）
make build-tools # 构建期 Go 工具：bin/chaoset-dictgen（词库生成，不随包分发）
make test        # go test ./...（剩余 Go 工具）+ cargo test（crates 与设置中心）
make fmt         # 代码格式化（只格式化 git 跟踪的 .go，不扫 .workwork/）
make version     # 当前版本（tag CI 用 tag 号，其余用 年月日-commit hash）
make check-version  # 断言源码里没有写死的版本号、没有回退到 git describe --tags
```

- 交互测试台：先 `make run-daemon` 起 daemon（另开终端），再 `make run-cli` 经 IPC 连接（Rust `chaosetctl client`，缺省连平台默认 socket；引擎只经 daemon，壳与 CLI 都没有本地内嵌引擎）。

### 发布必须由用户触发（禁止代理自行发版）

推 `v*` tag 会直接触发 `.github/workflows/release.yml` 并产出对外发布包。
代理**不得**自行 `git tag` / `git push origin v*` / `gh release create`——
未经验证的修复一旦打 tag 就变成用户可见的正式版本，问题代码会被当成发布版扩散。

- 修完只做：worktree 内提交 → 推送分支开 PR → CI 全绿后 `gh pr merge --rebase --delete-branch` → 本地 `git pull --ff-only`（只跑 CI，不发版）。
- 版本号、tag、Release 由用户决定并发起；需要发版时按用户指示操作。
- CHANGELOG 的 `## 未发布` 段落可以持续累积多条，等用户发版时再改成 `## vX.Y.Z（日期）`。

## 候选质量入口

候选排序、分层、分页交织与回归口径统一维护在 skill `pinyin-quality-tuning`。改动 `crates/chaoset-engine` 的切分、匹配、排序或联想前先加载；必须先量化基线并做双向回归，本文件不再维护副本。

## 约束

- 词库校验分两层，不要混：
  - **构建期严格**——内置词库与 `data/dict_extra.tsv`/`data/dict_hot.tsv` 由 `cmd/chaoset-dictgen` 生成时
    强校验，`crates/chaoset-engine/tests/dict_contract.rs` 在 CI 严格解析（规模/音节数/词频/手工词表已合并），
    一行脏数据即失败。**不要为了让用户词库「能启动」而放宽这一层**。
  - **运行期健壮**——用户自备的第三方词库（`-dict`）走 Rust 引擎的宽松加载：
    坏行跳过并汇总警告、拼音归一化；但文件打不开、或所有词库加载后词条数为 0，
    仍报错退出（配置错误/整体不可用必须立刻暴露）。
  - 非法音节解析仍必须拦截：严格路径报错，宽松路径跳过并计入警告——绝不静默污染。
- 内置词库：`data/dict_common.tsv` 是 `cmd/chaoset-dictgen` 的**生成产物，禁止手工编辑**；
  需要增删词条或改词频，先改生成工具（或 `data/dict_extra.tsv`/`data/dict_hot.tsv` 手工补充表）
  再重新生成（同一输入必须逐字节一致）。来源与许可见文件头注释与 `data/NOTICE.md`：
  **代码 MIT，词库数据 CC BY-SA 4.0（方案 A）**；单字字频为自建表（`data/char_freq.csv` /
  `data/char_freq_hanlp.csv`），以单字单独使用频率为主、按成词频率降权，Unihan 仅作
  无数据兜底；不再依赖 Jun Da，生成方法与许可见 `data/char_freq.md`。
- **发布用二进制词库**：仓库只保留 TSV 源；打包阶段由 `dictc`（`cargo run --release --bin dictc --manifest-path crates/Cargo.toml`）
  编译为 CSDB 二进制随包分发，daemon `-dict` 仍传 TSV、优先加载同目录 `.bin` 缓存（缺失/过期/损坏自动从 TSV 重建）。
  格式、实测数据与等价性测试见 `docs/dict.md`「发布产物：二进制词库」。
- 中间文件：所有测试日志、原型草稿一律放 `.workwork/`，禁止提交根目录临时生成的 `*.sock` 或词库临时产物。

## 按需加载的 skill

| skill | 何时加载 |
|---|---|
| `chaoset-architecture` | 改三端壳、daemon、IPC、线程/生命周期、托盘、候选窗、设置中心或跨端一致性检查 |
| `pinyin-quality-tuning` | 调拼音质量、候选排序、词库与评分参数 |
| `ime-daemon-lifecycle` | 输入法 daemon 的启停、注册、自启与生命周期排障 |
| `macos-imk-shell` | 改/排查 macOS 候选窗 UI 生命周期（失焦残留、切 Space、IMK 回调盲区） |
