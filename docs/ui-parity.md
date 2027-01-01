# 候选窗与交互三端一致性

本文件记录 macOS / Windows / Linux 三端的当前视觉与交互契约。权威实现：

- macOS 候选窗视觉：`shims/macos/src/CandidatePanelView.swift` 在 `NSPanel` 内容视图内
  用 AppKit 原生自绘（`CandidateTheme.swift` 提供色值与几何，`CandidatePanelWindow.swift`
  负责窗口层级/focus 配置）；
- Windows 候选窗视觉：`shims/windows/src/candidate_window.cpp` 在原生 Win32 弹窗内编排，
  `candidate_d2d.cpp` 用 Direct2D + DirectWrite 离屏绘制 32bpp 预乘 ARGB 位图并以
  `UpdateLayeredWindow` 呈现（`WS_EX_LAYERED` 每像素 alpha 圆角/抗锯齿）；D2D/DWrite
  动态加载，初始化或绘制失败时回退 `candidate_window.cpp` 内的既有 GDI 自绘路径；
  `candidate_layout.hpp` 提供折行布局数学；
- 候选窗不能依赖 Slint 自带 `winit` 后端创建第二个顶层窗口：独立窗口无法加入平台已有的
  候选宿主，丢失 owner/无激活/层级/DPI、鼠标命中、UIA/VoiceOver 与失焦即收生命周期。
  Slint 继续用于独立设置中心与设置页内的候选窗交互预览；
- 基准期望值（布局常量 + 浅/深各 13 色）：内联在 shims/macos/tests/visual-parity.sh；
- macOS 窗口承载：`shims/macos/src/CandidatePanel.swift`（NSPanel 层级/焦点守卫）、
  `CandidatePanelView.swift`（布局/绘制/鼠标命中/右键删除/VoiceOver）与
  `CandidateTheme.swift`（色值/几何基准）；
- Windows 窗口承载：shims/windows/src/candidate_window.cpp（Win32 弹窗/锚点/右键菜单/UIA/
  GDI 回退）、shims/windows/src/candidate_window_d2d.cpp（帧组装/刷新/回退接入）、
  shims/windows/src/candidate_d2d.cpp（Direct2D + DirectWrite 分层绘制）与
  shims/windows/src/candidate_layout.hpp（纯布局数学）；
- Linux：ibus 原生 LookupTable/Preedit，不自绘候选窗；
- 机器校验：tools/checkuiparity、shims/macos/tests/visual-parity.sh、
  shims/macos/tests/equivalence.sh。

## 单位

Windows 全部布局常量使用 pt 口径：

    int pt(int v, UINT dpi) { return MulDiv(v, dpi, 72); }

字号、内边距、键帽、圆角、最大宽、描边线宽均按 pt 换算，禁止退回 px@96。
macOS 使用 AppKit 的 pt；Linux 面板由 ibus 上游负责，不参与此表。

Windows 常用 pt 值在各 DPI 下的设备像素（四舍五入）：

| 参数 | 96dpi | 120dpi | 144dpi | 192dpi |
| :--- | ---: | ---: | ---: | ---: |
| padding 8 | 11 | 13 | 16 | 21 |
| firstPadLeft 10 | 13 | 17 | 20 | 27 |
| itemPadX 0 | 0 | 0 | 0 | 0 |
| gap 14 | 19 | 23 | 28 | 37 |
| chipPadX/Y 4/2 | 5/3 | 7/3 | 8/4 | 11/5 |
| pillMargin 2 | 3 | 3 | 4 | 5 |
| pagerCapW 68 | 91 | 113 | 136 | 181 |
| pagerCapH 24 | 32 | 40 | 48 | 64 |
| pagerSideGap 10 | 13 | 17 | 20 | 27 |
| gearBoxW 28 | 37 | 47 | 56 | 75 |
| panelRadius 10（直径 20） | 27 | 33 | 40 | 53 |
| textH 21 | 28 | 35 | 42 | 56 |
| chipH 17 | 23 | 28 | 34 | 45 |
| maxWidth 720 | 960 | 1200 | 1440 | 1920 |
| minWidth 104 | 139 | 173 | 208 | 277 |
| caretGap 6 | 8 | 10 | 12 | 16 |

窗宽另有显示器工作区钳制，面板不会溢出屏幕。

## 排版参数（macOS Layout 与 Windows pt）

| 项 | macOS | Windows |
| :--- | :--- | :--- |
| 正文字号 | 15pt（常规） | pt(15) |
| 序号字号 | 11pt（中等字重） | pt(11) FW_MEDIUM |
| 面板内边距 | 8pt | pt(8) |
| 首项左内边距 | 10pt（内容左缘，蓝胶囊外扩 2pt 后恰在 8pt） | pt(10) |
| 候选内边距 | 0pt（键帽左缘即内容左缘） | pt(0) |
| 候选间距 | 14pt（纯内容间距：蓝胶囊与相邻内容恒距 12pt） | pt(14) |
| 行高 | textH=21pt + lineSpacing=4pt | pt(21) + pt(4) |
| 光标下间距 | 6pt | pt(6) |
| 键帽 | 序号胶囊，高 17pt，圆角 4pt；不透明白键帽 + 蓝序号（选中） | 高 pt(17)，圆角 pt(4)，FW_MEDIUM |
| 分页器 | 横向分页胶囊 68×24pt（圆角 8pt，`‹ 3/12 ›`），仅多页绘制 | pt(68)×pt(24)，圆角 pt(8) |
| 面板圆角 | 10pt | pt(10) 圆角（RoundRect 传直径 20pt） |
| 右侧预留 | 多页 134pt / 单页 56pt（分割线 + 分页胶囊 + 齿轮） | pt(134) / pt(56) |
| 齿轮区 | 28pt（钉在最右侧，分页胶囊左侧 10pt 处） | pt(28) |
| 内容最大宽 | 720 - 10 - 134 = 576pt（按多页控制区预留折行） | pt(576) |
| 窗宽上限 | 720pt | 10 + 内容宽 + 右侧预留，≤720pt |
| 最小窗宽 | 104pt | pt(8) + pt(56) + pt(40) |
| 最大行数 | 3 行折行 | 3 行折行（同一纯布局函数） |
| 首项超长 | 截断加「…」 | 截断加「…」 |
| 描边线宽 | 1pt | max(1, pt(1)) |

布局函数在 candidate_layout.hpp 中只做纯数学计算，macOS 单测与 Windows 渲染共用
同一套换行/宽度规则；修改常量必须同步 macOS 测试、Windows 静态契约与本表。

## 折叠区几何（横向分页胶囊 + 最右双滑杆设置图标）

候选行与右侧控制区在 macOS（`CandidatePanelView`）、Windows（D2D 主路径 + GDI 回退）与
设置中心预览（`ui/candidate_preview.slint` + `ui/candidate_preview_parts.slint`）共用同一几何契约：

- **行内容坐标**：`box` 只包含「键帽左缘 → 候选尾部（含学习星号）」的真实内容宽，
  不再把左右内边距混入 `boxW`；所有行的内容起点 `contentOriginX = padding + pillMargin = 10pt`
  （第二行折行起也左对齐于 10pt）。相邻候选内容间距恒为 `gap = 14pt`；
  高亮胶囊在候选框四周外扩 `pillMargin = 2pt`（高 25pt、圆角 8pt），因此**蓝胶囊左右边缘与
  相邻候选内容的距离恒为 `14 - 2 = 12pt`**，切换页内预选时蓝胶囊与文字坐标都不漂移。
  键帽左缘严格画在 `frame.rect` 左缘（不再按「是否选中」切换 `firstPadLeft`/`itemPadX`）。
- **右侧槽位**（从面板最右往左排）：
  - 齿轮区：距右缘 `padding = 8pt` 放置宽 `gearBoxW = 28pt` 的槽位，图标中心
    `gearCenterX = width - 8 - 14`，始终钉在最右侧，翻页/单页切换时位置不动；
  - 多页分页胶囊（`pageCount > 1` 且非 loading）：宽 `68pt`、高 `24pt`、圆角 `8pt`，
    位于 `pagerLeft = gearSlotLeft - 10 - 68`，`y = (height - 24) / 2` 垂直居中；
    胶囊内左侧 `13pt` 处画 `‹`（arm 3pt），右侧 `13pt` 处画 `›`，中央绘制等宽半粗 `10.5pt`
    页码 `N/M`（文本居中）；底色浅 `#F1F5FA` / 深 `#223353`，描边同 divider；
    胶囊左侧 `10pt` 处画细分割线（高 `textH * 55% = 11.55pt`，垂直居中）。
  - 单页或 loading（`pageCount <= 1`）：**不画分页胶囊、不显示 1/1 或箭头**，只在
    `dividerX = gearSlotLeft - 10` 画细分割线，齿轮仍画在最右固定位置。

交互契约：

- 鼠标命中：横向胶囊左半（`[pagerLeft, pagerLeft+34)`）= 翻上一页、右半（`[pagerLeft+34, pagerLeft+68)`）
  = 翻下一页；macOS `hitAreas` 用 `-2`（上/前页）/ `-1`（下/后页），Windows 用 `chevronUpRect_` /
  `chevronDownRect_` 与 `chevronPressed_ = -1/+1`（左向为 -1 上页、右向为 +1 下页）区分；
  只有可用方向（`hasPrev` / `hasNext`）注册命中区，不可用方向置灰（浅色/深色箭头 alpha 0.25）
  且点击无动作；仍严格遵守「按下只记录、抬起仍在同一目标才触发」的 mouseup 契约。
- 键盘方向键语义不变：**上/下 = 翻页、左/右 = 页内预选移动**，页边界保持不动仍消费、
  翻页后预选归零、空格确认预选项。
- 左键动作（候选上屏 / 翻页 / 打开设置）统一在**鼠标抬起**触发：按下后拖走再松开不触发。
- 设置图标 = 双滑杆矢量（两条圆头横轨 + 两个空心旋钮，12×10.6pt）：半宽 6pt、轨距 3pt、
  旋钮半径 2.2pt、旋钮位移 1.5pt、线宽 1.6pt，颜色 pageColor（或主题次级色）；Linux ibus 无设置图标。

## 色值

- 浅色/深色两套静态 sRGB 色，按系统 appearance 选择；不在绘制时临时混色；
- 字段集合（13 项，两端字段名逐一对应）：panelBg、panelBorder、text、highlightBg、
  highlightText、chipBg、chipBorder、chipDigit、highlightChipBg、pageColor、userMark、
  divider、chevron；
- Windows 静态契约要求字段名集合与 macOS 一致，具体色值以 visual-parity.sh 内联期望值为准。

主色（macOS CandidateTheme 为视觉参考实现）：

| 字段 | 浅色 | 深色 |
| :--- | :--- | :--- |
| panelBg | #FFFFFF（mac alpha FA） | #1A2740（mac alpha F5） |
| panelBorder | #000000（alpha 1A） | #FFFFFF（alpha 24） |
| text | #1D1D1F | #F2F6FC |
| highlightBg | #0066EB | #0066EB |
| highlightText | #FFFFFF | #FFFFFF |
| highlightChipBg | #FFFFFF（不透明） | #FFFFFF（不透明） |
| chipBg | #F2F5FA（精致冷白键帽底） | #223353 |
| chipBorder | #000000（alpha 2E） | #FFFFFF（alpha 38） |
| chipDigit | #3A4A63 | #B6C7E2 |
| pageColor | #636366（alpha F0） | #9AB0CE（alpha F0） |
| userMark | #248A3D | #30D158 |
| divider | #000000（alpha 12） | #FFFFFF（alpha 1E） |
| chevron | #7C7C82（alpha F0） | #8EA2C0（alpha D0） |

浅色板 = **蓝白纸面家族**（与设置窗 cardBg 同白）：panelBg 白 #FFFFFF（alpha FA）、
chipBg 清透冷白 #F2F5FA（与纯白面板拉开键帽层次，描边黑 alpha 2E）、高亮蓝 #0066EB；
选中项 = 品牌蓝胶囊 + 不透明白键帽 + 品牌蓝序号（白键帽蓝字对比度 5.1:1，白候选文字对比度 5.1:1）。
深色板 = **深海军蓝家族**（与设置窗深色视觉令牌同族）：panelBg=cardBg #1A2740、
chipBg=controlBg #223353（描边白 alpha 38）、chipDigit #B6C7E2；Toast 深色同用 #1A2740
面板底 + 白 alpha 描边（描边与候选窗同款）。高亮蓝 #0066EB 两版统一；学习标记绿为语义色
（浅色 #248A3D 白底 4.4:1 / 深色 #30D158），选中项内改用 highlightText 白以避免绿压蓝底。
chevron（#7C7C82/#8EA2C0）真正用于**可用翻页箭头**；不可用方向用同一色的 25% alpha 置灰（三端一致）。

macOS 使用带 alpha 的 NSColor 与底色实时混合；Windows **D2D 主路径**利用分层窗逐像素 alpha
直接绘制带 alpha 的原色（`panelBg` FA/F5、`panelBorder` 1A/24、`chipBorder` 2E/38、`divider` 12/1E，
分页胶囊描边浅黑 `0F` / 深白 `1A` —— macOS、D2D、Slint 预览均用 `0F`/`1A` alpha 原值，GDI 预混为 `#E3E7EB`/`#394865`），
文字/键帽底/滑杆与页码使用 `theme.hpp` 有效色；**GDI 回退路径**
无逐像素 alpha，按 `round(bg*(1-a)+fg*a)` 预混合成不透明常量。常用派生有效值（用于 GDI 回退与页码/箭头）：

| 派生色 | 浅色 | 深色 |
| :--- | :--- | :--- |
| panelBorder | #E5E5E5 | #3A455B |
| chipBg | #F2F5FA | #223353 |
| chipBorder | #D1D1D1 | #4C566A |
| page（页码） | #6C6C6F | #93A9C7 |
| chevron（翻页箭头） | #848489 | #798BA8 |
| divider | #EDEDED | #354056 |
| pagerCapBorder（分页胶囊描边） | #E3E7EB | #394865 |
| hoverBg（鼠标悬停软底） | #EBF3FD | #2C384E |

鼠标 hover（仅 macOS `NSTrackingArea` / Windows 窗口内 `WM_MOUSEMOVE` + `TrackMouseEvent`，无全局钩子）：
未选中候选、可用翻页方向半胶囊、设置滑杆悬停时绘制 8% 品牌蓝/白软底（浅 #EBF3FD / 深 #2C384E），
并在可交互区域显示手型光标；不改变 mouseup 触发与命中区契约。

Windows 面板由 Direct2D 画圆角面板与 1pt 描边，并在离屏位图内以多层同心圆角矩形 SourceOver
叠加绘制高斯逼近柔和阴影（窗口四周外扩 `shadowMargins` 留白，面板外透明区 `WM_NCHITTEST` 返回
`HTTRANSPARENT` 让鼠标穿透；不注册 `CS_DROPSHADOW`，避免直角硬阴影）；GDI 回退不外扩阴影留白、
不外扩 `dividerX` 坐标，面板为不透明底 + DWM/region 圆角。macOS 为半透明白玻璃/海军蓝底 + 1pt 描边 + 系统阴影。

D2D 的 `CandidateD2DFrame` 携带 `settingsRect`（与鼠标命中的 `settingsRect_` 同值）、
`panelWidth`/`panelHeight`（视觉面板尺寸）与 `originX`/`originY`（阴影留白偏移）。绘制时整体
`Translation(originX, originY)` 平移到面板坐标系，齿轮圆心取 `settingsRect` 中心并在分页胶囊之后绘制，
保证「画出来的位置 == 鼠标点得到的位置」。学习标记 `*` 四端统一：**11pt medium 上标**
（macOS/Windows/Slint 预览同一几何：文字右缘起、行框顶 +1pt 的 13pt 高盒内垂直居中；
布局占位 `markW` = 11pt `*` 宽度 + 2pt），选中项白色、未选中学习绿。
页码使用等宽数字（macOS `monospacedDigitSystemFont` 10.5pt、D2D `Segoe UI` semibold 10.5pt + `tnum`、
GDI `Segoe UI` 600 10.5pt（`MulDiv(21, dpi, 144)`）、Slint 预览 10.5pt）。

## Toast 配色（macOS ModeToastView / Windows mode_toast，两端同值）

| 字段 | light | dark |
| :--- | :--- | :--- |
| bg | #FFFFFF（mac alpha F2≈0.95，Windows 不透明） | #1A2740（mac alpha EB≈0.92，Windows 不透明） |
| 描边 | 黑 alpha 1A（有效 #E5E5E5，同候选窗浅色描边；Windows 直接用 #E5E5E5 画笔） | 白 alpha 24（有效 #3A455B，同候选窗深色描边） |
| text | #1D1D1F | #F2F6FC |

- 底色/描边族与候选窗面板完全同族（浅=白玻璃面板、深=深海军蓝面板）；2026-12 视觉重做：
  高 36pt、圆角 12pt、正文 13pt semibold（Windows GDI 画直径 pt(12)*2；Win11 由 DWM
  抗锯齿圆角呈现，见「已知功能差异·面板质感」）。
- 模式类提示（中文模式 / 英文模式）采用「22×22 状态徽章 + 文案」
  布局：徽章圆角 7pt，字形 11pt semibold；中文模式 = 品牌蓝 `#0066EB` 徽章 +
  白字，英文模式 = 中性徽章（蓝白控件家族：controlBg 底 + controlBorder 1pt 描边 +
  主文字色，浅 #F0F5FB/#C9D9EB、深 #223353/#3A5074，不再用偏灰的描边色当底）；
  其余错误/状态提示无徽章，文案居中、左右各 14pt。macOS/Windows 同一映射与尺寸公式
  （宽 = 8 + 22 + 8 + 文本宽 + 14；纯文本 = 文本宽 + 28）。
- 不用 calibratedWhite / white 灰阶（其 sRGB 有效值与本表不符，见两端源码注释）；
  改动本表必须两端同步。
- Linux：ibus 面板没有独立 Toast 层（模式反馈由 ibus/桌面指示器承担），本表不适用。
- **机器断言**：mac 值经 `ModeToastView.palette` 由
  `shims/macos/tests/visual-parity.sh` F 段逐色断言（panel_metrics 导出
  toastLight/toastDark）；Windows 预混合常量由 `make check-uiparity`「Toast 配色」
  组以 mode_toast.cpp 的整行三元片段锁住（单色值与候选窗 theme.hpp 共享，
  无法唯一定位到 Toast）；同一组还锁住高度 36pt / 圆角 12pt、模式徽章映射与品牌蓝
  #0066EB 徽章色（macOS/Windows 两端源码）。任一端改配色/结构不更新本表都会 FAIL。

## 托盘键帽配色（Windows UiTray；macOS 不适用）

任务栏「中/英」自绘键帽（键帽立体造型：底层边框阴影 + 主体 + 顶边高光 + 粗体字）：

| 模式 | 底 | 边框阴影 | 顶边高光 | 文字 |
| :--- | :--- | :--- | :--- | :--- |
| 中文 | `#0066EB` | `#0052BE` | `#5A9EFF` | `#FFFFFF` |
| 英文 | `#FFFFFF` | `#E5E5E5` | `#FFFFFF` | `#1D1D1F` |

- 中文底色与候选窗高亮蓝同值 `#0066EB`；英文模式并入白玻璃浅色族
  （底/描边/文字与候选窗、Toast 浅色面板同值 `#FFFFFF`/`#E5E5E5`/`#1D1D1F`）。此前英文模式是暖陶配色残留
  （`#F6F3EE` 底 / `#C8C3B9` 边 / `#1E1B18` 字）。
- 顶边高光是键帽立体造型语义（与 macOS 输入源图标同理念的 keycap），随键帽
  底色自然选取，不进令牌表。
- 托盘不随系统深浅色切换变色（中/英两态即配色语义）。
- macOS 不适用：中英指示由系统菜单栏图标（系统绘制 mode 图标）承担，无自绘托盘。
- 机器断言：`make check-uiparity`「托盘配色」组以 ui_host.cpp 的整行三元片段
  锁住底/边框/文字三值（高光为造型色不锁）。改配色不更新本表都会 FAIL。

## 学习标记与按词删除

- 学习标记：macOS/Windows 原生候选窗在候选文本后绘制上标星 `*`，布局宽度
  `markW` = 11pt medium `*` 字符宽 + 2pt（四端统一）；macOS、Windows D2D/GDI 与 Slint 预览均用
  11pt medium 绘制在文字右上侧（行框顶 +1pt 的 13pt 高盒内垂直居中）；未选中项为学习绿
  （浅 #248A3D / 深 #30D158），选中项内改用 highlightText（白）保证蓝底对比；
  ibus 面板没有独立装饰层，不追加 *（学习加权仍生效）。
- 学习数据按词删除：macOS/Windows 候选行右键 →「删除该词」，经 IPC userDelete
  删除本机学习记录，不上屏、不结束组词；Linux ibus 面板没有右键菜单回调，
  替代入口为 `chaosetctl userdict delete`（安装包内软链 `chaoset-userdict` 等价）。
- 右键删除只删学习记录，不删内置词库词条；删除 Words/Phrases（含整句式
  Segs 记录），上下文 bigram 刻意保留。重复删除幂等，无记录时提示
  「未找到该词的学习记录」；**删除成功静默**（只刷新候选窗，不弹成功提示，用户反馈成功
  toast 多余），失败仍提示「删除失败：daemon 不可达」。
- **Windows 右键菜单不得激活候选窗自身（issue#1）**：候选窗是 `WS_EX_NOACTIVATE`，
  但 `SetForegroundWindow` 仍会**程序化激活**它（微软文档明确），激活会夺走宿主文档的
  键盘/TSF 焦点并终止合成（表现为打字变英文直通、Shift 失效、未上屏拼音留在文档）。
  菜单 owner 取 TIP 返回的**本进程宿主窗口**：本进程前台窗口优先；前台窗口不属于本进程
  时退到 TSF 焦点上下文宿主窗口/合成缓存窗口（pid 必须本进程）；取不到 owner 时
  **不弹菜单**（安全优先于可用性）。**不得对候选窗 `SetForegroundWindow`，也不得以
  候选窗为菜单 owner**。菜单返回后先重校验候选窗/TIP 状态与序号再执行删除（菜单期间
  TSF 回调可能已退场）。
- **Windows 删除后刷新的一致性**：若 TSF 已在菜单/焦点迁移期间外部终止当前合成
  （TSF 会把合成内文本留在文档，见 `ITfCompositionSink::OnCompositionTerminated`），
  壳不得再 flush/commit（会把已确认段重复写进文档）或重建合成；只清本地/引擎会话并
  收起候选窗。刷新后若预编辑未写入文档（`composition_` 为空或 SetText 失败），按
  `bailOutNoComposition` 语义收口，不留「候选窗显示但文档无预编辑」。
- **合成被外部终止时的保护**：壳只在「文档里的合成文本 == 最后一次写入的
  `confirmedPreedit_ + comp_.preedit`」时把合成文本改写成 `confirmedPreedit_`（保留
  用户已确认段、清掉未上屏拼音）；取不到/内容不一致/写失败一律只记 `tsf.log`，绝不强改。

## 已知功能差异

| 能力 | macOS | Windows | Linux | 说明 |
| :--- | :--- | :--- | :--- | :--- |
| 设置入口 | 候选栏齿轮（mouseUp 抬起才打开）→ 拉起 Slint 统一设置中心 | 候选栏齿轮 / 托盘图标 → 单例 UI 宿主 → 拉起 Slint 统一设置中心 | ibus-setup「首选项」/ 系统菜单 → chaoset-setup 启动器 → 拉起 Slint 统一设置中心 | **设置 UI 只有 Slint 一处实现**（`shims/settings`，产物 `chaoset-settings`）；三端壳只保留启动器，不实现原生设置窗，也没有回退旧窗口；齿轮按下只记录、抬起且仍在齿轮区才触发 |
| 标准输入法菜单 | 系统输入法菜单（`IMKInputController.menu()`）：中英切换 / 打开设置… / 关于 Chaoset 输入法 | 托盘右键菜单「打开设置… / 关于 Chaoset」（左键单击切换中英） | ibus-setup 入口 | macOS `menu()` 只构建菜单（零阻塞，不访问 client、不拉起进程），点击才执行动作；打开设置与关于分别直达设置中心 input / about 页；中英切换与 Shift 空按同语义（当前作用域状态、收起联想、在飞组词丢弃、已确认段落盘、模式提示） |
| 中英状态指示器 | 无常驻指示器（系统菜单栏图标由系统绘制、不区分中英），故**切换到本输入法时**（`activateServer`，含首次激活；刚在文本框间点转的毫秒级间隔不弹）在光标附近短暂提示当前「中文模式/英文模式」；Shift 空按切换时同地提示 | `chaoset-ui.exe` 的唯一托盘「中/英」图标，显示**当前输入上下文的实际状态**；中英状态由输入法自己维护（TSF 只提供线程隔间与焦点/激活原语，不代管中英模式），TIP 经命名管道上报，不在光标/鼠标旁弹提示。**两档同步方向**：`system`（全局共享）下托盘是权威——TIP 获得焦点时从托盘同步，托盘左键切换全局中英；`process`（每进程独立）下托盘是镜像——TIP 激活/切进程时把本进程状态上报到托盘，托盘左键只显示、不切换 | 桌面指示器只显示引擎名、不显示中英模式，故引擎被选为当前输入法（ibus `enable`）且已有文本焦点时，用辅助文本短暂提示当前「中文模式/英文模式」（本轮启用周期内只提示一次，切换应用不重复弹；Shift 空按切换时同地提示） | 每用户会话只许一个状态指示器；托盘可见性由 TSF 信号事件驱动：只要系统当前选中的输入法是本输入法就显示（与输入焦点解耦），切到其它输入法才隐藏（见下文「非激活与托盘可见性」） |
| Windows UI 宿主 | — | `chaoset-ui.exe`（**不写登录 Run 项；TIP 首次激活带 --mode 懒启动；托盘可见性事件驱动（无周期定时器/心跳）：TSF 激活状态变化时 TIP 上报带中英值与 pid 的 `active 1`（显示并把该进程设为 owner）或 `active 0`（用户切到其它输入法；300ms 防抖后隐藏，失焦/前台离开/Deactivate 只退场不隐藏，owner 进程退出只清 owner 不隐藏），UI 宿主用 `OpenProcess`+`RegisterWaitForSingleObject` 监听 owner 退出并清理，隐藏保留 300ms 防抖；mode 只更新图标；启动 --mode 不显示**；`Local\ChaosetUi-<SID>` 单例）；托盘 + 设置窗唯一宿主，UI 实现仍在 `ChaosetIME.dll` | — | TSF 会把 TIP 加载进每个宿主进程，进程内自绘托盘会出现多个图标；升级/便携包必须清掉旧版 `ChaosetUi` Run 项 |
| 关闭联想即时性 | 设置中心写入后，候选窗**下一次显示**时读取并收起联想 | 同左；候选窗自身保留 `Chaoset.AssociateChanged` 处理，齿轮快捷切换等进程内路径仍然即时 | 同左 | 设置中心是独立进程，不再有跨进程通知链（旧原生设置窗时代遗留）；文档口径为「下一次显示生效」 |
| 学习数据管理 | 统一设置中心：统计/清空（二次确认）/导出，经同目录 `chaosetctl userdict` | 同左 | 同左 | 数据都在 daemon；设置中心不直接读写用户词典文件 |
| 中英状态作用域 | UserDefaults ChaosetModeScope | HKCU Software\Chaoset\ModeScope | 配置文件 mode_scope | 三端统一两档：`system`（全局共享，默认）/ `process`（每进程独立）；旧三档值读取时归一化（window→process，未知→system），新写入只写 system/process。macOS 壳按该键读写「全局模式」`ChaosetEnglishMode` 或「每应用模式」`ChaosetProcessEnglishMode[frontmost bundleId]`，Shift 空按即写入对应档，设置中心改档后下一次按键生效 |
| 输入行为设置生效（模糊音/双拼） | 写 UserDefaults，daemon 启动时读取 | 写注册表，TIP/daemon 读取 | 写 config.json；设置中心先 SIGHUP 常驻引擎重载（含下次拉起 daemon 的参数）再重启 daemon | 引擎常驻且只在启动时读配置：只杀 daemon 会让旧参数把新 daemon 拉起来（2026-11-30 Linux 修复）；macOS/Windows 由 daemon 启动时读平台设置 |
| 词库导入 | 统一设置中心：选择文件 → `chaosetctl import -o … -backup` → 自动重启 daemon | 同左 | 同左 | 合并/备份/原子替换唯一实现是 Rust `crates/chaoset-tools`（CLI 入口 `chaosetctl import`，macOS app 内副本 `chaoset-import` 是同一 Rust 二进制）；mac 安装器 Setup.app 仍保留导入面板 |
| 鼠标点选候选 | 候选窗点击（按下记录、抬起上屏） | 同左（onLButtonDown 记录 / onLButtonUp 上屏） | CandidateClicked（ibus 面板决定点击语义） | 与数字键同语义；左键动作统一 mouseup（2026-11-06 用户要求） |
| 候选窗空白区点击 | 收起候选窗，不静默吞掉点击；命中候选/齿轮/翻页时不收起 | 同左（onLButtonUp 空白区 hide；翻页命中分支 return） | ibus 面板自绘，不可控 | 2026-10-29 鼠标零干扰契约；2026-11-06 改 mouseup 时漏回，现恢复；空白区 hide 必须在所有命中分支之后，翻页后保持候选窗；loading 占位（单条 `...`）期间点空白区同样收起，不静默吞掉 |
| 滚轮翻页 | 未实现 | 不可行：候选窗不获得焦点，需全局鼠标钩子 | 不适用 | 三端不做，避免干扰游戏鼠标 |
| 无障碍 | VoiceOver 候选文字/窗口级 | UIA 窗口级 provider | 由 ibus/桌面读屏决定 | Windows 候选子项未实现 |
| Windows per-monitor DPI | 系统自动 | 锚点可转物理坐标时以 Per-Monitor V2 线程上下文 + `dpiForPoint` 物理 DPI 布局/绘制；宿主坐标无法转换而保持非 PMv2 上下文时，`layoutAndPosition` 用 `systemDpi()`（与 `SetWindowPos` 虚拟坐标一致，防止 DWM 二次拉伸字体发虚），处理 `WM_DPICHANGED` 重排重绘 | 由桌面环境决定 | 混合 DPI 多屏需真机验收 |
| 双拼 mspy ; | 支持 | 支持 | 支持 | 引擎下发 shuangpin，壳路由到 input |
| 学习标记 * | 显示（组词与联想候选都显示） | 显示 | 不适用 | ibus 无独立装饰层 |
| 面板质感 | 半透明 sRGB 底 + 1pt 描边 + 系统阴影 | **Direct2D + DirectWrite 离屏抗锯齿主路径**：32bpp 预乘 ARGB + `UpdateLayeredWindow` 每像素 alpha，alpha 原色面板/1pt 内描边/圆角文字均矢量抗锯齿，位图内多层圆角叠加柔和阴影（无 `CS_DROPSHADOW` 直角阴影，阴影留白区鼠标穿透）；D2D/DWrite 不可用或绘制失败回退 GDI 自绘并收回阴影留白重排 | 候选窗与 Toast 同处理（Toast 仍为 GDI）；Windows 无毛玻璃；CI `windows-build` 跑候选窗运行期几何/像素回归，桌面观感仍需真机走查 |
| 窗口层级 | .floating(3)，不遮蔽菜单栏 | WS_EX_TOPMOST + owner=宿主窗口；显示/改尺寸用 `SWP_NOOWNERZORDER`，不得重排 owner 的 z 序或带动其布局/输入框尺寸 | owned 候选窗在宿主之上，可跨开始菜单/搜索的沉浸式 z 序 |
| 全屏免打扰 | 无 AppKit 对应机制 | D3D 全屏/演示模式抑制候选窗；FullscreenSuppress 注册表可关 | 只抑制显示，不改变按键/组词；无边框全屏不触发 |
| 游戏/UILess 宿主输入 | 无对应机制（宿主不经文本输入系统则任何 IMK 输入法收不到按键） | UILess 线程照常激活 + 候选默认自绘（Direct2D，失败回退 GDI；通用无名单）；锚点优先取宿主经 IMM32 兼容层写进 HIMC 的输入框位置，并用同值把系统组字窗挪到输入区；拿不到才退回 GDI 光标/鼠标；官方协商为显式开关 UiElementRender（缺省 0）；UILessActivate 注册表可关 | ibus 由面板/宿主呈现候选，无 UILess 概念 |
| 齿轮 hover | 8% 淡色软底 + 手型光标（仅悬停反馈，不随输入变色） | 同左（D2D / GDI 同一 hover 软底） | 不适用（ibus 面板无齿轮） | 与未选中候选、可用翻页半区、滑杆 hover 共用 `hoverBg` 令牌（浅 #EBF3FD / 深 #2C384E）；不改 mouseup 触发与命中区契约 |
| 齿轮触发时机 | mouseDown 只记录命中，mouseUp 仍在齿轮区才打开设置窗 | 同左（gearPressed_） | 不适用（ibus 面板无齿轮） | 同一条 mouseup 契约也适用于候选词点选/翻页：按下只记录、抬起才执行，按下后拖走不触发（2026-11-06 用户要求） |
| 翻页器显示 | 多页绘制横向胶囊 `‹ N/M ›`（在左），双滑杆设置图标固定最右；不可用方向置灰、仅可用方向可点；单页只留齿轮不画分页器 | 同左（同几何：68×24pt 胶囊 + 28pt 齿轮槽 + 10pt 间距） | ibus 面板自绘，壳拿不到箭头绘制/命中回调（按键语义一致） | 预览与真机几何同源（checkuiparity 断言）；Windows 像素效果需真机验收 |
| 设置中心 | Slint 统一设置中心：640×560、148pt 导航、三页卡片、页脚版本号；深浅主题跟随系统或用户选择；唯一 UI 实现 | 同左（同一份 Slint UI） | 同左（同一份 Slint UI） | 三端不再各自绘制；入口见「设置入口」行 |

## 非激活与托盘可见性（2026-11-07 用户要求）

- **非激活零动作**：TSF 回调只在 `inputActive_`（本线程激活档案是 Chaoset +
  TSF 焦点在本上下文）为真时处理按键；否则立即 `*pfEaten = FALSE` 放行，不查询、
  不清理、不挂/撤钩子、不读鼠标、不写盘、不起进程。切换输入法由 TSF 档案信号驱动
  （失活通知 / 激活档案 sink / Deactivate 档案复核），按键路径零查询、不做每键复核
  （2026-11-13 用户决策：用对的通知）。**例外（issue#3 托盘可见性）**：
  `OnSetFocus(TRUE)`/`OnSetThreadFocus`/`OnActivated(TRUE)`/前台回到本进程等 TSF
  焦点事件入口，在 `!inputActive_` 但本输入法被选中且本进程在前台时，允许按作用域
  同步一次中英模式并仅入队托盘显示上报（必要时启动每进程一次的 worker）；不得借此
  改按键闸门或做清理/钩子/键鼠读取。**例外（issue #162 按需激活）**：部分宿主只投递
  按键、不投递焦点 sink，`OnTestKeyDown`/`OnKeyDown` 入口先读 `isActiveTip()` 最近
  缓存 `profileActive_`，缓存为真且本进程在前台时补一次 `updateInputActive(true)`；
  缓存为假立即放行，不查询档案、不清理；KeyUp 不触发激活。
  **锚点沿用（issue #162）**：同一次合成内本轮 `GetTextExt` 探不到锚点时沿用上一轮
  有效锚点，不再落到 GDI 光标/鼠标兜底（XAML/CoreText 宿主无 GDI caret、对刚 SetText
  的范围会间歇失败，否则候选窗在文本矩形与鼠标位置间来回跳）；只有从未取到过锚点
  才走兜底链。
- **修饰键永不消费、零捕获**：Windows 所有 KeyUp 恒返回 FALSE（含 Shift/Ctrl/Alt/Win）；
  macOS 非 Shift 修饰键（Cmd/Option/Ctrl/CapsLock/Fn）的 `flagsChanged`/`keyDown` 必须
  **入口即早退**原样放行——修饰键状态事件不得消费、不得进入组词/联想主流程、不得访问
  `charactersIgnoringModifiers`（AppKit 只允许 keyDown/keyUp 访问，flagsChanged 上会抛
  `NSInternalInconsistencyException`，事件处理中断会让远程桌面客户端收不到 Ctrl keyUp）、
  也不得触发 `passThrough` 的同步 daemon IPC/清组词；Ctrl 组合键（除组词中 Ctrl+U）
  一律透传宿主。RDP/远程桌面下 macOS 全局快捷键（如 Ctrl+↑ Mission Control）会在客户端
  之前吞掉 keyup，远端 Windows 显示修饰键卡住属系统/客户端按键通道问题，IME 不得注入
  按键去"修复"（应改 Mission Control 快捷键或改用 Cmd+Tab）。
- **托盘可见性（TSF 事件驱动，无周期定时器/心跳）**：托盘可见性＝系统当前选中的
  输入法是不是本输入法，与是否有输入焦点解耦。显示由 `Activate`、
  `ITfActiveLanguageProfileNotifySink` 激活通知、`ITfThreadFocusSink`/`OnSetFocus(TRUE)`
  焦点获得驱动（条件是本线程激活档案是本输入法且前台属于本进程，防 TSF 后台预激活误报），
  TIP 上报 `active 1 <0|1> <pid>`（显示托盘并把该进程设为 owner）；`OnSetFocus(FALSE)`、
  `OnKillThreadFocus`、前台离开本进程只退场（关按键/候选窗闸门、销毁浮窗、撤钩子），
  **不隐藏托盘**。切到其它输入法才上报 `active 0 <pid>`，UI 宿主 300ms 防抖后 `NIM_DELETE`
  （期间 `active 1` 取消）。**只要系统当前选中的输入法是本输入法就显示**，没有输入焦点的
  桌面/任务栏/无文本框窗口保持显示；**切到其它输入法才隐藏**。
  **隐藏事件源（2026-11-13 托盘常显收口，共三条）**：① `ITfActiveLanguageProfileNotifySink`
  失活通知（TIP 之间切换）；② `ITfInputProcessorProfileActivationSink`（键盘布局切换**只有
  它通知**——①不覆盖 `TF_PROFILETYPE_KEYBOARDLAYOUT`，此前「切到美式键盘」托盘永久残留；
  两个 sink 统一收口到 `switchToInactiveProfile`）；③ `Deactivate` 档案复核：宿主在切换输入法
  时也会调用 Deactivate，此时激活档案已换人、失活通知不会再发，按「`tm_ != nullptr &&
  !isActiveTip()` → 上报 active 0」补一次（档案仍是本输入法即宿主关闭/TSF 卸载，只退场，
  issue#3 关掉应用不代表切走）。边界：逐应用输入法
  （Windows 可选特性）下其它应用自己的选择不是切走信号（②都以「本进程是前台 + 档案复核
  已不是本输入法」为准）；宿主既不投递任何失活/档案事件也不把按键下沉给 TIP 时，TSF 侧没有
  可用的切走事件（事件驱动、无心跳）。UI 宿主不轮询，owner 进程退出用
  `OpenProcess`+`RegisterWaitForSingleObject` 只清 owner/句柄（不隐藏）；UI 宿主重启后靠
  下一次 TSF 激活/焦点事件重发恢复。`mode <0|1> <pid>` 只更新图标，启动 `--mode` 不显示。
- **中英状态归属与输入法切换链路**：中英模式由输入法自己维护（TSF 只提供线程隔间
  与焦点/激活原语，不代管中英模式）；用户切换输入法（切走/切回）由系统/TSF 触发，
  TIP 在 `Activate`/`Deactivate`、`ITfActiveLanguageProfileNotifySink` 与
  `ITfInputProcessorProfileActivationSink` 中响应，据此更新按键/候选窗激活态；
  托盘只在切走（失活/档案事件，见上）时隐藏。
- **自身浮窗不算前台信号（issue#1）**：Windows 前台钩子回调忽略本进程自身的候选窗/
  提示条窗口（按 `windowClassName` 生成的类名匹配）：它们成为前台是本 TIP 程序化激活
  自身浮窗的副作用，不是宿主焦点信号，不得据此修改 `focused_`/`inputActive_` 或重播
  激活上报。
- **焦点恢复（issue#1）**：`OnSetFocus(TRUE)`/`ITfThreadFocusSink::OnSetThreadFocus`/
  `ITfActiveLanguageProfileNotifySink::OnActivated(TRUE)` 是 TSF 明确告知「本服务接收
  键盘焦点」的事件；事件到达时 `ITfThreadMgr::IsThreadFocus` 可能尚未更新为真，壳以
  事件为准恢复按键/候选窗激活闸门（否则切回应用后可能一直英文直通、只能多点几次/
  点托盘才恢复）。该判定只影响 `inputActive_` 闸门，不改变托盘可见性语义（失焦仍不上报
  active 0）。
- **作用域同步方向**：`system`（全局共享）→ 托盘是权威（TIP 获得焦点时从托盘同步，
  托盘左键切换全局中英），状态在所有程序间共享；`process`（每进程独立）→ 托盘镜像
  当前进程状态（每个程序各自记住中英状态，同一程序的多个 TIP 实例共享；TIP 激活/
  切进程时把本进程状态上报到托盘，托盘左键只显示、不切换）。

## 候选窗没有特权：焦点离开即收（2026-11-23 用户要求）

候选窗只是一个普通弹出窗口，不得在他处截走鼠标。用户切到别处（Cmd+Tab / Dock /
点击别的应用、切换 Space、面板失去 key）时它必须消失，候选与输入一并清掉；三端
语义一致：**已确认段先落盘、剩余拼音丢弃、联想退出、面板与提示收起**。

- **macOS（`ChaosetController` 焦点守卫）**：IMK 只在客户端文本焦点变化时回调
  `commitComposition` / `deactivateServer`——应用切换、Space 切换与联想态（没有
  marked text）都不会触发它们，旧实现候选窗因此留在新应用上面（`canJoinAllSpaces`
  浮在所有 Space）。现在进程级监听 `NSWorkspace.didActivateApplicationNotification`
  与 `activeSpaceDidChangeNotification`（`installFocusGuardIfNeeded`，只装一次），
  交给 `activeController`（`refresh` 入口登记）调 `abandonSessionOnFocusLoss`：走
  `endSession(client:)` 与 `commitComposition` 同语义，再 `refresh(lastClient)` 清掉
  客户端 marked 区（走 `clearMarkedText` 的忽略空插入兜底）；客户端取最近一次按键
  事件带来的 `lastClient`，不向 IMK 重新要（焦点通知不是 IMK 回调）。面板若曾成为
  key 窗口，`NSWindow.didResignKeyNotification` 经 `CandidatePanelController.onResignKey`
   同样结束会话。自己进程激活（面板 `nonactivatingPanel`，理论不会）忽略。守卫同时看
   在飞操作与失联态（`pendingOps` 非空或 `engineLost`）：失联期间退格把乐观输入删空时，
   `scheduleRebuild` 因没有重建目标直接结束失联态（停看门狗定时器、清 `current`），
   不留上一组候选、不让定时器空转。
- **Windows**：`OnSetFocus(FALSE)` 对已激活实例 `resetSession` 并 `endComposition`
  （收候选窗；已确认段先落盘），前台离开本进程由前台钩子收口（见「零阻塞契约」）。
  候选窗右键菜单模态期间（候选窗是菜单 owner，不能销毁）失焦/前台离开/切走输入法的
  退场只记 `menuRetirePending_`，菜单关闭时 `setContextMenuTracking(false)` 按**当前
  真实状态**补做：输入法已切走→彻底退场；TSF 焦点已丢→`OnSetFocus(FALSE)` 完整收尾；
  前台已离开本进程→前台离开收口；期间又切回来则什么都不做。
- **Linux（ibus）**：`focus_out` → `focusOut()`：已确认段 `commit`、`sessionReset`、
  `exitAssociate`、`hidePreedit`、`hideLookupTable`。
- 回归：macOS `tests/key_routing` 直接驱动 `ChaosetController.handleFocusLossSignal`
  （组词态 / 渐进已确认段落盘 / 联想退出 / 幂等 / 自己进程忽略，共 10 条）；
  `checkuiparity`「候选窗无特权（失焦即收）」组锁住三端实现与本文档（含变异测试）。

## 无文本输入焦点时的中英切换（issue #132）

TSF 只在**有文本输入焦点**时把按键投递给输入法：桌面、资源管理器空白处、任务栏等
没有输入框的场景，`Shift` 根本到不了 TIP。项目零副作用契约又禁止 `SetWindowsHookEx`
之类的全局键鼠钩子。因此补充入口是**系统热键**（不是钩子）：

- **实现**：单例 UI 宿主 `chaoset-ui.exe`（DLL 内的 `mode_hotkey.cpp` 叶子模块）调用
  `RegisterHotKey(Ctrl+Shift+Space)`，系统在按键时直接投递 `WM_HOTKEY`——不钩任何
  进程、不占按键流、与零阻塞契约相容；窗口过程收到后**转投 `kUiToggleModeMsg`**，
  复用托盘左键的同一条语义（只在 `mode_scope=system` 时翻转全局中英，`process` 档
  不改全局状态）。销毁窗口前 `UnregisterHotKey` 归还这个全局独占资源。
- **注册失败只降级**：组合键被其它程序占用时只写 `tsf.log` 并保持托盘左键可用，
  绝不影响输入；`MOD_NOREPEAT` 保证按住不放不会来回快速切换。
- **有输入焦点时的行为**：系统吞掉主键（Space）但把 Ctrl/Shift 的按下释放继续投递给
  TIP。TIP 的 Shift 空按状态机因此必须先用 `GetAsyncKeyState` 查 Ctrl/Alt/Win 物理状态，
  已按住就把这次 Shift 记成「非空按」（`sinceShift_ = true`）——否则松 Shift 时会再切一次，
  与 UI 宿主的翻转相互抵消并误 flush 当前组词。守卫到位后净效果是**切一次**：UI 宿主
  翻转（`system` 档），TIP 不再重复翻转。
- **已知代价（设计取舍）**：`RegisterHotKey` 是**全局独占**——有输入焦点时这个组合也
  会被输入法抢走，占用它的应用（部分 IDE 的「参数提示」等）收不到。选 `Ctrl+Shift+Space`
  是因为它在「没有输入框」这个真正需要它的场景里几乎不冲突。`mode_scope=process` 时
  热键仍注册但按下无动作（作用域可在运行时切换，UI 宿主不轮询设置，因此不按作用域
  条件注册/注销）；此时组合键仍被全局独占。
- **三端范围**：仅 Windows。macOS 的输入法菜单与 Linux 的 ibus 面板本身就能在没有
  输入框时切换/查看状态，未加额外热键。
- **回归**：`checkuiparity`「无焦点中英切换热键」组锁住注册/注销/`MOD_NOREPEAT`/转投
  复用/禁止全局钩子，并断言 `ui_host.cpp` 的行数预算（热键实现必须在独立叶子 TU）。

## 设置窗契约（Slint 唯一实现 · 蓝白）

设置 UI 只有一份实现：跨平台 Slint 设置中心（`shims/settings`，产物
`chaoset-settings`）。macOS / Windows / Linux 壳**不实现原生设置窗**，只保留启动器
把设置中心拉起来：

- macOS：`SettingsLauncher.swift` → app 内 `Contents/Resources/ChaosetSettings.app/Contents/MacOS/chaoset-settings`
  （独立 app bundle：有 Info.plist 与品牌图标，Finder/Dock 不会显示通用可执行文件图标）；
- Windows：单例 UI 宿主 `chaoset-ui.exe` → `settings_launcher` → 同目录
  `chaoset-settings.exe`（TIP 只经命名管道请求，不在 TSF 进程内建进程）；
- Linux：`chaoset-setup`（纯 POSIX 启动器，不链接 GTK）→ PATH/`/usr/bin` 下的
  `chaoset-settings`。

设置中心的冷路径读写统一走同目录 `chaosetctl`（multicall：config/userdict/import），
与 daemon 共用的设置单一真源（Rust `crates/chaoset-config`）保持一致；找不到设置中心或启动
失败时只明确报错，**不回退**旧原生窗口。随包位置：macOS app `Contents/Resources/`、
Windows 安装目录、Linux `/usr/bin/`；缺少设置中心的打包会直接失败。

- 尺寸与骨架：客户区 640×560；左侧导航列宽 148（品牌头「app.svg + Chaoset / 设置中心」+
  三项「输入 / 词库 / 关于」，选中项 accentSoft 软胶囊 + 左侧 3×18 accent 指示条 + accentText
  半粗字）；右侧内容区 = 顶部 PageHeader（20px 粗体标题 + 同行次级副标题）+ 纵向卡片流，
  三页在 560 高度内以内容自然高度呈现、不出现裁切或宽窗拉伸错乱（多余高度由底部 spacer 吸收，卡片 `height: self.preferred-height`）；右上角一层极淡的品牌蓝径向柔光作氛围。页脚固定高，
  **所有页**左下分两行显示「Chaoset 版本」（10px 标签）与版本值 `x.y.z`（9.5px、自动折行，长日期-hash 版本串不拆开标签也不溢出 148px 侧栏）。
  Slint 自绘，无平台窗口差异。
- 主题：跟随系统/浅色/深色三档，浅深两套令牌见下表；设置中心自身即时切换。
- 视觉令牌（**单一事实源**；Slint `ui/tokens.slint` 逐值引用，浅色/深色两套 sRGB）：

  | 令牌 | light | dark | 用途 |
  | --- | --- | --- | --- |
  | windowBg | #F4F7FB | #101A2C | 窗口底色（蓝白） |
  | navBg | #EAF1F9 | #0C1626 | 左侧导航列 |
  | cardBg | #FFFFFF | #1A2740 | 卡片底 |
  | cardBorder | #D9E4F0 | #2D3E5C | 卡片/控件描边 |
  | divider | #E4EDF6 | #243552 | 行分隔线 |
  | textPrimary | #14213D | #F2F6FC | 主文字（深海军蓝/白） |
  | textSecondary | #4A5A70 | #AFBFD6 | 次文字（说明/卡片标题/页脚） |
  | textTertiary | #637286 | #94A7C4 | 弱提示（白/浅底与深底均 ≥4.5:1） |
  | accent | #0066EB | #248BFF | 开关开启轨道/选中描边/导航指示条（深色提亮，≥3:1） |
  | accentStrong | #0066EB | #0066EB | 主按钮底（两版统一品牌蓝，白字 5.12:1） |
  | accentPressed | #0052BE | #0052BE | 主按钮按下（两版统一，白字 7.12:1） |
  | accentHover | #0A6CF0 | #0D73EE | 主按钮 hover（白字 ≥4.5:1） |
  | accentSoft | #E5F1FF | #16345C | 选中/悬停软底 |
  | accentText | #005EE0 | #7FB4FF | 软底上的强调文字（浅色在 accentSoft 上 4.99:1） |
  | controlBg | #F0F5FB | #223353 | 次按钮/未选胶囊/开关轨道关 |
  | controlHover | #E3EDF8 | #2C4165 | hover 底 |
  | controlBorder | #C9D9EB | #3A5074 | 控件描边 |
  | controlText | #14213D | #F2F6FC | 控件文字 |
  | knob | #FFFFFF | #F2F6FC | 开关滑钮 |
  | danger | #D32F2F | #FF7B72 | 危险操作文字 |
  | onAccent | #FFFFFF | #FFFFFF | accentStrong 上的文字 |
  | shadow | #1B4A80 | #000000 | 卡片阴影（浅 12% / 深 38% 透明度） |

  由 tools/checkuiparity 的「设置窗视觉令牌」组逐值断言（Slint 是唯一被断言的实现），
  共 22 个令牌（21 色 + accentHover）。
- 几何：卡片圆角 16、内边距 16、卡片内间距 8；开关行高 30；开关轨道 38×22（滑钮 16）；
  choice 胶囊高 30、圆角 10；按钮高 32、圆角 10；说明 11；页脚 9.5；窗口客户区 640×560pt（默认与最小）；
  右侧页面内容放在内置 `Flickable` 中（无默认滚动条轨道；640×560 默认态三页完整不滚动不裁切，状态横幅出现或内容超高时可滚轮滚动），内容列最大宽 660pt（宽窗居中限宽，不把胶囊拉长条）。
  文字与底色对比：正文 ≥4.5:1、大字号 ≥3:1、非文字控件边界 ≥3:1；浅色卡片为品牌冷白 #FFFFFF、
  主文字为深海军蓝 #14213D，不使用纯黑（#000000）作文字色。
- 控件形态（Slint `components.slint`）：`Card` / `ChaosSwitch` / `ChoicePill` /
  `ChaosButton` / `SwitchRow` / `NavItem` / `PageHeader` / `ShortcutRow`：
  卡片标题带 24×24 accentSoft 圆角图标砖（13px 图标 accentText 着色）+ 13px 半粗主文字；
  开关标签左/开关右；二选一与双拼四选一用软胶囊（选中 accentSoft + 1.5px accent 描边 +
  accentText 半粗字）；主按钮 accentStrong 实底 + onAccent 文字 + 轻投影，次按钮 controlBg
  + controlBorder（清空文字 danger）；导航选中 accentSoft 胶囊 + accentText。
- 图标规范：页面图标只用 **SVG**（`shims/settings/ui/icons/*.svg`，`Image` 的 `colorize` 跟随主题令牌着色），
  **禁止用 emoji/Unicode 符号当图标**（导航、卡片标题、候选预览箭头/齿轮、关于页品牌图同一口径）；
  `tools/checkuiparity`「图标规范」组机器断言 Slint 页面不含 emoji、引用的 SVG 均存在。
- 关于页：首张卡片为品牌 Hero（44px 品牌 `app.svg` +「Chaoset 拼音输入法」+「跨平台中文输入法」+
  右侧「检查更新」「项目主页」按钮，经系统浏览器打开 Release/仓库）；「常用快捷键」卡片用键帽式
  按键标签（高 22、圆角 6、宽度按内容自适应 ≥52px）列出 Shift / Ctrl·Win+空格 / 上下翻页 /
  左右预选 / **空格（确认当前预选候选）** / **回车（原样拼音上屏）** / **1–6（每页 6 项）** / Esc；
  底部元信息行含许可证「代码 MIT · 词库 CC BY-SA 4.0」、仓库地址
  `https://github.com/ShanWuYinShe/chaoset_ime` 与「设置项会随版本持续补充」；**版本号只在页脚**，
  关于卡片不放。页脚版本号分两行显示（「Chaoset 版本」+ 版本值），非 tag 的长版本串完整可读不拆开标签。
- 页面与文案：
  - 输入页「输入行为」：词组联想开关、模糊音开关；双拼方案标签与四选一胶囊「全拼 / 自然码 / 微软 / 小鹤」同一行（词组联想下次候选刷新生效；模糊音与双拼修改后自动重启 daemon 生效）；
  - 输入页「中英状态」：二选一「全局共享 / 每进程独立」；
  - 输入页「外观主题」：三选一「跟随系统 / 浅色 / 深色」+ 候选窗微预览；预览展示 4 项示意候选（真实每页 6 项），键帽/上标学习星/品牌蓝 #0066EB 预选胶囊/不透明白键帽 + 蓝序号/双滑杆设置图标/横向分页胶囊（‹ N/M ›，不可用方向置灰）与真机同几何同色，深浅配色对齐 `CandidateTheme`，不画预编辑；
  - 词库页「学习数据」：统计信息显示在 controlBg 圆角信息条内 + 清空（二次确认）/导出按钮；
  - 词库页「词库」：导入按钮 + 说明「支持 dict.yaml / CC-CEDICT txt / TSV；导入后自动重启输入法。」；
  - 关于页「关于」：品牌 Hero（跨平台中文输入法、检查更新/项目主页按钮）、键帽式常用快捷键帮助、许可证、仓库链接；
  - 所有页面顶部有 PageHeader（输入 / 词库 / 关于 + 同行副标题），保持统一阅读起点。
- 交互契约：单实例（`src/single_instance.rs`：Unix 本地 socket / Windows 命名互斥体 +
  `FindWindowW` 前置已有窗口），重复启动只转发页号或前置窗口；导入成功/模糊音/双拼
  修改后自动重启 daemon；清空学习数据先二次确认。
- 读写失败提示：设置读取失败（`chaosetctl config get` 不可用/输出不可解析）、写入失败、
  以及词库导入/导出/清空结果，**全部页共享右侧内容区底部的 `StatusBanner` 全局状态横幅**
  （`status_is_error=true` 红色系 / `false` 蓝白信息系；词库操作失败进横幅，不再覆盖
  「学习数据」统计框的数字）；写失败同时把控件回退到真实配置，**不得用默认值冒充真实设置、
  也不得 `let _ =` 假装成功**。输入页的联想/模糊音/双拼/中英/主题失败同样在该横幅可见。
- 主题跟随：「跟随系统」由 Slint 内建 `Palette.color-scheme` 响应式绑定实时跟随 OS 深浅切换
  （`Theme.follow_system`），不再只在启动/点击时读一次系统设置；显式浅/深仍即时切换。
- 键盘与无障碍：自定义控件（开关/单选胶囊/按钮/导航）带 `FocusScope`（Tab 移动焦点，
  Space/Enter 触发）、可见焦点环及 `accessible-role`/`accessible-label`/`accessible-checked`
  读屏语义；`accessible-action-default` 执行与点击相同动作。
- 已知差异：关闭联想后，已显示的候选窗在下一次显示时才收起（「下一次显示」生效；
  设置中心与输入法壳是独立进程，不再有跨进程广播链）。
- 禁止色：0A84FF / F5EFE6 / FFFCF7 / C9703F / A85427 / E8DCCC / F6E6D9 / D16B29 / 994014
  不得出现在设置中心源码（旧系统蓝与暖陶色与蓝白设计冲突；蓝白令牌 #007AFF/#0066EB
  是允许且期望的强调色）。


## 零阻塞契约（三端；Windows 细节，2026-11-06）

用户要求：「输入法在任何情况下都不应阻塞任何进程或 app」，且**三端统一**：按键路径
异步、慢/失败期间不关闭候选窗（只有取消/失焦/上屏结束/模式切换等既有语义路径才关）。
TSF 把 TIP 加载进每个宿主进程，**所有 TSF 回调都在宿主 UI 线程上同步执行**，因此回调
体内禁止任何跨进程等待/建进程/同步写盘。该契约由 `tools/checkuiparity` 的「TSF 回调
零跨进程等待」组逐函数机器断言（含变异测试），禁止回退。

macOS/Linux 的异步管线实现与不变量见下方「macOS 异步引擎管线」「Linux 异步引擎管线」
两节；三端共同不变量相同（按键路径不等待、异步无硬等待超时、等待响应展示平静 `"..."` 占位、
失败不弹乐观项、纪元作废、显式选词兜底、候选窗只在既有语义路径关闭）。

- **禁止项（TSF 回调体内）**：`Sleep(`、`WaitNamedPipeW`、
  `WaitForSingleObject`、`CreateProcessW`、`CreateFileW`、`WriteFile(`、
  `MessageBoxW`、`GetOpenFileNameW`、`RegSetValueExW`、慢连接
  `ensureDaemonConnected(`。覆盖函数：Activate / ActivateEx / OnSetFocus /
  OnSetThreadFocus / OnKillThreadFocus / OnActivated / OnTestKeyDown / OnKeyDown /
  OnTestKeyUp / OnKeyUp / render / handleKey / showSettingsWindow /
  onForegroundChanged / selectCandidateByIndex / deleteCandidateByIndex /
  flipPage / CandidateWindow::show，以及异步管线的 applyEngineResults /
  applyEngineResult（结果应用同样在宿主 UI 线程执行，只做内存与 TSF 编辑）。
- **副作用统一入口**：每进程一个 `ShellWorker` 后台线程（`ShellTask` 任务队列）
  + message-only 窗口（`HWND_MESSAGE`，`kTipForegroundMsg`/`kTipModeAuthorityMsg`/
  `kTipShowToastMsg` 回投结果）；建进程、管道重试、
  派发 UI、daemon 代拉起全部在 worker 执行。每 TIP 另有一个 `EnginePump` 引擎线程
  （独占连接、FIFO、结果经 `kTipEngineResultMsg` 回投），详见下面「异步引擎管线」条。
- **异步日志**：`diagPrintf` 对 `tsf.log` 只做 `enqueueLogLine`（有界 ring，
  worker 批量写盘；worker 未启动直接丢弃，**绝不回退同步写**；worker 停止前
  `flushLogs` 落盘积压日志，随之丢弃的非日志任务只在预算内记一次
  `worker stopping: dropped pending task`）；按键路径不写盘
  （`candidate shown` 整条删除），前台风暴日志限流 5s。
- **管道 I/O**：`FILE_FLAG_OVERLAPPED`；异步引擎线程读取不设硬超时（`INFINITE` +
  `abortEvent_` 经 `WaitForMultipleObjects` 等待响应或停机取消 `CancelIoEx`），
  worker/设置窗保留 200ms 截止（`setDeadlineMs`）。超时判定以重叠 I/O 的真实状态
  为准：等待到期先 `GetOverlappedResult(bWait=FALSE)` 探测，取消后再查返回值与
  字节数——恰在到期瞬间完成的 I/O 按正常完成处理，不是超时。5s 熔断（`circuitOpen`）只用于
  worker 的慢连接路径 `ensureDaemonConnected`；**TSF 按键路径不做任何 I/O、也不熔断**
  ——按键只入队，连接与重试全部在引擎线程。
- **读超时不断连（三端）**：I/O 超时的处置按方向区分——读超时只说明 daemon 这次算得
  慢，**连接没坏**，断连会让 daemon 会话随连接消失、用户已输入拼音全丢（失步恢复 +
  `base` 重建只是补救）。现在读超时保留连接，把该响应记为「迟到待丢」，下次请求前
  按帧长整帧读掉丢弃（不看 id，对应请求已放弃）；如果预清理时迟到帧还没到（drain 自己
  也超时），本次请求发出后由响应循环按 `staleResponses_`/`staleResponses` 计数识别并丢弃
  排在前面的旧帧，再继续等本次响应——计数为 0 的 id 错位才是真错位，仍断连：
  Windows `PipeTransport::lastReadTimedOut`
  + `pipeIo` 读分支直接返回、共用 `Session::call`/`drainStaleResponse`（`shims/common/ipc`）、
  macOS `DaemonTransport` 用 `recv` 的 `EAGAIN/EWOULDBLOCK` 区分超时与 EOF、Linux
  `UnixTransport::lastReadTimedOut` 同口径（三端 `off == 0` 判据）。写超时、对端
  关闭、帧体读到一半才超时仍必须断连（帧无法再对齐）；连续读超时超 2 次也断连重整。
  无界异步读取的 `poll` 必须处理唤醒 fd 的任意事件；数据 fd 返回 `POLLNVAL` 或
  `POLLIN/POLLHUP/POLLERR` 之外的未知事件时立即失败并断连，不得 `continue` 让
  已失效 fd 立即重复返回形成 100% CPU 空转。
  Windows 的异步引擎线程是例外：请求失败（含干净读超时）一律**主动断连**，由壳侧用
  整串重建（`kRebuild`）恢复——壳侧乐观组词才是权威，重建是确定性的；传输层
  「干净读超时才保留连接」的判据仍由 `PipeTransport`/`Session` 保持（macOS/Linux 壳
  与 `core_test` 继续使用）。
- **退格/翻页失败时不得丢键、不得误删、不得在失败路径上强上屏**：退格类请求失败要保留
  组词与按键（放行给宿主会误删文档；把 `current` 置空 + `flushConfirmed` 会在失败时把
  已确认段写了出去），下一次 `input` 带 base 重放修正 daemon 状态——macOS `KeyRouter` 的
  `guard let comp = engine.backspace…else`、Linux `handleBackspace` 的 `!comp.ok` 分支；
  翻页失败原样放行（`passThrough`），方向键翻页在组词态失败则保持不动。Windows 的异步
  管线里退格/翻页先在本地乐观执行，失败结果**不**弹出乐观项（见下条），按键与组词都
  不会丢。由 `checkuiparity`「异步引擎管线」组断言（macOS/Linux 同步壳的守卫仍在该组内）。
- **读超时后不得原样重放增量 `input`**：daemon 可能已经处理过那次请求（只是响应迟到），
  原样重发会把同一段字符追加两次（预编辑 `aa`、上屏错字）。三端都用 `base` 做幂等重放
  ——daemon 先把引擎输入串整体置为 `base` 再追加 `text`，与逐键输入同构：macOS
  `EngineClient.input(_:base:rebuild:)`（`call` 层读超时直接返回、由 `input` 带 base 重放）、
  Linux `EnginePump` 的 `kRebuild`（`Session::input(..., base)`）、Windows 异步引擎线程的
  `kRebuild`（`base=""` + 壳侧完整输入串重放）。**正常按键不带 base**——只有读超时/断连重放与 macOS `recompose` 的显式
  `rebuild` 才带，否则 daemon 每键 `restore_input` 会清空双拼暂存的半键（`dp_pending`），
  两键无法成对解码。非幂等方法（`input`/`backspace`/`selectPrefix`）读超时后只能重建或用壳侧本机候选收口，不能盲目重试（`selectPrefix` 超时后再发 `select` 会误上屏第二段候选）；
  幂等读方法（`nextPage` 等）才允许重试。
- **只有「一个字节都没消费」的超时才能保留连接**：读超时若本次 `readAll` 已经读进过
  字节（帧头部分到达、或跨 chunk 的前一段已完成），这些字节已从管道/socket 取出，随
  失败丢弃会让**帧边界永久错位**——保留连接只会让后续每次读取都解析到垃圾。三端用
  「本次 `readAll` 是否消费过字节」把这个分支分开（Windows `nothingConsumed = off == 0
  && cancelled == 0`，macOS/Linux `off == 0`），部分读取与 EOF 都必须断连；
  `drainStaleResponse` 遇到非干净超时同样必须 `closeConn`（不能只清计数）。
  Windows `pipeIo` 的「超时」以重叠 I/O 的真实状态为准：等待到期先 `bWait=FALSE`
  探测、取消后检查 `GetOverlappedResult` 的返回值，返回 TRUE 即边沿完成——按正常
  完成落到 `off += done`，不记超时、不断连；只有返回 FALSE 才进入上面的超时判据。
  由 `core_test::testReadTimeoutKeepsConnection` 与 `checkuiparity`「异步引擎管线」组的
  变异测试断言。
- **fail-open（daemon 不在）**：连接状态是引擎线程维护的原子快照。不可用且当前没有
  本地组词时，内容键原样放行（fail-open）并按节流投一个探测请求（`kProbe`），daemon
  恢复后下一键即可正常组词；按键不丢、不阻塞。首 1–2 个内容键可能按英文直入
  （已确认可接受）。
- **异步引擎管线（`EnginePump` + `tip_async.cpp`，issue #149）**：TSF 回调的
  **按键路径不等待** daemon——每个 TIP 一个引擎线程，独占自己的 daemon 连接（组词会话按连接
  隔离，同进程多个 TIP 不能共用）。按键只做三件事：把操作压入 `pendingOps_`、用
  `optimisticComp()`（最后一个已应用组词态 + 未应用输入/退格回放）立即渲染**乐观预编辑**、
  再把操作投递给引擎线程。结果按 seq 回投到 TIP 线程的 message-only 窗口
  （`kTipEngineResultMsg` → `onWorkerEngineResult`）后**顺序应用**（窗口过程的全部分发
  经 `dispatchToThreadTips`：先拷贝 thread_local 注册表、逐个复核仍在注册表中再调用——
  sink 回调可能重入 `registerTipOnThread`/`unregisterTipFromThread`（宿主在回调内
  Deactivate/Release），直接遍历注册表会悬垂迭代器/跳过实例（宿主崩溃），重入注销后的
  实例已析构、不得再调用）：成功结果先丢弃
  seq ≤ 本结果的乐观项，再更新组词/候选/上屏；**失败结果不弹出乐观项**（本地显示保留到
  整串重建覆盖）；纪元（`engineEpoch_`）不匹配的结果直接丢弃（失焦、取消、合成被宿主
  终止都走 `resetEnginePipeline`：纪元递增 + 清空乐观项 + 丢弃引擎线程积压 + 引擎复位）。
  失败的 `kRebuild` 自己出队（看门狗每 200ms 投一个，不出队会随故障时长无界增长），
  本地已无组词（失联期间退格删空）时结束失联态、看门狗随之停止。
  持续整串重建，不再 2s 硬超时强制按原始串落盘（看门狗程序保证 daemon 存活）。
  显式选词/联想/标点在失败时用壳侧已显示文本兜底上屏，绝不静默丢键。
  候选窗采用 **stale-while-revalidate**：已有已应用候选可展示时，请求在飞期间继续显示
  最后一次真实候选（不清空、不压高度、不闪占位；分页胶囊/键帽/学习星标照常显示），
  结果回来按 seq 刷新（少于 6 项绝不用占位符填满）；**仅当本组词尚无候选可展示、
  且首条在飞请求超过 100ms 宽限期**时才显示单条平静的 `"..."` 占位（次要文本色、无亮蓝高亮、
  无数字键帽、无学习星标、不响应点击；沿用先前真实宽高防边界跳动）。100ms 宽限由**一次性
  延迟回调**触发一次重绘（macOS `Timer.scheduledTimer` 单次 / Windows `SetTimer` 单次触发即
  `KillTimer` / Linux `g_timeout_add_full` 返回 `G_SOURCE_REMOVE`），不使用周期心跳、不在
  TSF/IMK/ibus 主线程等待；队列清空或出现已应用候选时立即取消。方向键/翻页键在
  在飞期间仍消费等待（放行会让宿主移动光标并收尾组词）。由 `tools/checkuiparity` 的
  「异步引擎管线」组机器断言（含变异测试：把 `!hasAppliedCandidates` 去掉或删掉一次性
  延迟触发都必须 FAIL）。
- **两阶段判定一致性（标点防双份）**：`OnTestKeyDown` 探针与 `OnKeyDown`/`handleKey`
  对同一物理键的吃键决策必须同判据。标点（及双拼 `;`）在无合成时，探针与 `handleKey`
  共用 `canInsertForPunct(pic)`：上下文直写不了文本时两阶段都放行原始键（宿主补 ASCII
  一份），绝不探针放行、`handleKey` 却吃键入队异步上屏——Chrome/微信类宿主无视 Test 的
  `FALSE` 仍调 `OnKeyDown` 并按两阶段结果决定是否补发原始键，漂移即原始 ASCII 与中文
  标点双份进文档（「，,」）。双拼 `;` 与组词中撇号另有字母键同款兜底：入队 → 渲染 →
  仍无合成则撤乐观项放行原键，绝不吃键后无字。
- **配置缓存**：ModeScope / Associate / 深色主题 / 全屏抑制 / UILess 激活开关
  均带 TTL 缓存，候选窗每键不再做注册表/Shell 查询。
- **前台钩子**：每线程最多一个系统级钩子，回调体内只 `PostMessage`（不 hide、
  不写盘）；真正的清理在 TIP 线程做，前台离开本进程自动撤销；按键/下一次
  Activate 时按需自愈重挂。
- **生命周期安全**：worker 线程与 message-only 窗口计入 `DllCanUnloadNow`
  （`shellWorkerAlive()`、`g_liveTipMsgWindows`），未退干净时返回 `S_FALSE`；worker 的
  最终判定以线程句柄 signaled 为准（`shellWorkerThreadExited()`）——`loop()` 末尾清
  `alive_` 后线程仍在 DLL 代码内返回，只读 `alive_` 会让 `FreeLibrary` 后线程返回地址
  落在已卸载内存。`ShellWorker` 保留线程句柄：`start()` 遇到退出中的旧线程先有界
  等待（≤50ms，绝不在 UI 线程长等）再建新线程，绝不与退出中的线程并存；停止已
  请求但线程未退时撤销停止让它继续服务。`DllMain(DETACH)` 只置停止标志不 join。
  每 TIP 的 `EnginePump` 线程随 TIP 对象存活：析构时 `stop()` 有界 join，未能退出时
  故意不销毁对象（线程仍引用它），绝不让线程跑进已卸载的 DLL；`EnginePump::start` 的
  CreateThread 与 `alive_`/`thread_` 在同一临界区完成，`stop()` 没有线程句柄时只有
  `alive_` 为假才 `joinOk()`（join 超时后句柄已关但线程仍在跑的情形继续拒绝销毁、
  不碰引擎线程独占的传输层）。

## 按键与交互

### 修饰键映射

| 语义 | macOS Command | Windows Win | Linux Super |
| :--- | :--- | :--- | :--- |
| 主修饰 | Command | Win | Super |
| 控制 | Control | Ctrl | Ctrl |
| 备选 | Option | Alt | Alt |

组词中 Backspace/Delete 的映射必须一致：普通退格逐字符、Option/Alt+
Backspace/Delete 按音节回退、Shift/Ctrl/Super+Backspace/Delete 全部删除；
修饰键其余组合先收尾已确认段再透传。修饰键映射表是机器检查契约的一部分。

### 按键矩阵

| 操作 | 语义 |
| :--- | :--- |
| 字母/撇号 | 组词；双拼按两两成对解码。**大写字母同样入组词**：保留原样供回车原样上屏（CommitRaw），拼音匹配走小写口径——用户不必为了输大写英文切到英文模式；中英混输且候选与输入逐音节逐字对齐时，独立成音节的大写单字母在候选里保留字面形式（`Agu` → `A股`），全大写拼音（`NIHAO`）仍出中文候选；三端壳都不得把大写字母放行给宿主（Windows 上 `CapsLock` 只参与字母大小写 `shiftDown != capsOn`，不得混入 `shiftDown()` 影响数字/翻页/标点/`Ctrl+U` 与失步大小写） |
| 数字 1-9（含小键盘） | 选本页候选（**每页最多 6 项**，只接受当前页可见数量内的序号；按序号直选，不移动页内预选）；越界序号（含 7/8/9）收起联想并放行原键（绝不跨页盲选下一页候选） |
| 空格 | 组词态确认**页内预选项**（默认首选）并渐进上屏；有已确认段时拼接确认段+原始拼音上屏；联想态确认预选联想词 |
| 方向键 上/下/左/右 | 组词/联想有候选时：**上/下 = 翻页**（上一页/下一页；翻页后预选归零，边界页保持不动且仍消费）；**左/右 = 页内预选移动**（前一项/后一项；页边界保持不动且仍消费）；空格确认预选项；无组词/无候选时放行宿主（绝不消费）；**结果在飞（loading `...` 占位）时方向键一律消费等待**，绝不放行给宿主移动光标（三端一致，2026-11-30）；预选在新输入/翻页/选词后归零 |
| 回车 | 确认段按文本 + 剩余按原始拼音一次上屏 |
| - = [ ] PageUp/PageDown | 候选/联想翻页；无候选时 [ ] 输出【】；候选窗上/下箭头点击等效翻页（首页只有下箭头、末页只有上箭头、中间页两枚、单页置灰不可点） |
| Shift 空按 | 切中英；已确认段先落盘；释放事件放行给宿主。记账必须是**幂等**的（Windows 用 `shiftHeld_` 位掩码，Linux 用 `shiftDown` 计数但 focusIn/focusOut 复位），任一端丢 KeyUp 都不得永久失效。**纯事件驱动，不得引入常驻定时器轮询**；宿主的焦点抖动（浏览器在地址栏/页面元素间搬焦点同样触发 `OnSetFocus(FALSE)`）只能**挂起**按住状态、不得直接复位，否则表现为「能打字但 Shift 切不了中英」；丢 KeyUp 时在**下一次按键**上自愈收口。Ctrl/Alt/Win 已按住时的 Shift **不算空按**（组合键里的修饰键；UI 宿主 `Ctrl+Shift+Space` 热键依赖这一点，否则会双翻转并 flush 组词）。macOS 没有 `GetAsyncKeyState` 这类物理键查询路径：事件修饰位含 Cmd/Ctrl/Option 时不装填；Shift+点击/滚轮/拖拽到不了 IMK，只能按**按住时长 >0.6s** 视为组合、不切换（best-effort） |
| Shift+空格 | 不再切换标点宽度；组词/联想态与普通空格相同，确认当前预选项或首项；空闲态放行宿主 |
| 双拼 ; | mspy 下作为 ing 韵母键；其他模式/Shift+; 输出标点 |
| 标点键 | 中文模式由引擎输出全角中文标点，英文模式由壳直接放行给宿主；组词中先上屏首选，**无候选的残缺组词按「原始输入 + 标点」上屏**（与回车同语义，绝不丢已敲字符）；同一模式下同一按键输出确定，与该键之前的输入历史无关（退格/选词/空格/回车/鼠标都不影响；不做「连按全角⇄半角」循环）；双/单引号按开闭交替配对，配对状态**跨组词保留**（`"` + 「你好」 + `"` → `“你好”`）；组词中的撇号是音节分隔符 |
| 退格/Delete | 逐字符；删空剩余拼音立即落盘已确认段 |
| Esc | 取消整条组词（含未落盘确认段） |
| 收尾语义分层 | **继续打字**（切中英/透传/退格删空/Esc/顶屏/候选越界）走 `resetComposition`，只丢组词、**保留** prev/history；**会话结束**（失焦/停用/focusOut/activateServer）走 `reset`，连学习上下文一起清——清掉 prev 会让下一轮候选丢失 bigram 加成（三端壳与 daemon 都必须遵守） |

## 机器检查

- shims/macos/tests/visual-parity.sh：macOS 布局 5 项 + 参考常量（含 divider）+
  浅/深各 13 色；故意改字号/色值会 FAIL。E 段（源码级）：横向分页胶囊（可用性/左右命中区/单页不画分页器）
  可用性/命中区分开/预选高亮跟随。
- shims/macos/tests/equivalence.sh：图标 keycap 契约、universal 架构、TIS 图标键。
- tools/checkuiparity：三端设置窗文案/单例、「设置核心（Rust 单一真源）」
  （`crates/chaoset-config` 是 schema/默认值/持久化唯一实现，daemon 与 CLI 共用，
  三端存储键不变）、「Rust CLI 发行面」（构建/打包链只从 `crates/chaosetctl` 产出 CLI；
  Linux 包 `chaosetctl` + 四个软链、macOS app `chaosetctl` + `chaoset-import` 两份副本、
  Windows 包 `chaosetctl.exe`；安装/升级用 `chaosetctl import -seed -backup`；已删的 Go
  运行期实现不得回归），设置窗契约（640×560pt、页脚版本号
  所有页、三端卡片标识、关于页正文）、**设置窗视觉令牌（22 个令牌逐值三端比对 +
  几何令牌 + 禁止色）**、学习数据 GUI、词库导入安全、齿轮 mouseUp
  （按下不得打开设置）、托盘生命周期（不写登录 Run 项、--mode 懒启动、首条模式
  上报后才显示图标）、**TSF 回调零跨进程等待（15 个回调函数体禁用语 + AsyncLog +
  熔断 + 钩子只 PostMessage + DllCanUnloadNow 计数）**、联想即时性、退格/修饰键
  语义、候选窗几何/配色字段、候选点选/右键删除、候选窗翻页箭头（双箭头可用性/
  命中区/单页处理）、候选窗方向键预选（消费与放行、空格确认预选项、三端路由）、
  单例 UI 宿主与模式指示器
  （不许回退为 TIP 自绘托盘/toast）、打包安装、CI 覆盖、shell 转义与文档对照。
- Windows 候选窗常量由上述静态工具校验；像素级渲染仍需真机观察，不能把
  编译级验证写成“双端已验证”。

## 性能参考

macOS/Windows 候选数据都来自 daemon 的纯数据 IPC；单键处理性能以真实输入体验与
`cargo test --release` 为准，不在文档里写死数字。壳侧回归跑 macOS visual-parity.sh、
Windows core_test 与 release 冒烟。

## 渐进上屏的跨程序兼容模型

三端壳对「逐段渐进拼句」（`jintianxingqiyi` 选「今天」→ 剩余继续组词）采用
**同一模型：已确认段并入预编辑/合成，整条组词结束才一次落盘**：

- macOS：已确认段并入 marked text——壳对文档只做两类操作：「`setMarkedText`
  更新」（与逐键输入同原语）与「组词结束 `insertText` 终态落盘」（与整句
  上屏同原语），不再在 marked 区激活期间插入正文；
- Windows：已确认段并入**当前合成**（同一条合成内 `SetText`），不再
  「`EndComposition` → 立刻 `StartComposition`」；落盘 = 同一合成
  `SetText` + `EndComposition` 一次完成；
- Linux：已确认段并入 `UpdatePreeditText`，不再在预编辑激活期间发
  `CommitText`；落盘 = 整串一次 `CommitText`。

为什么：逐段选择若「先写正文、再刷新预编辑」，会对宿主产生**两步文档变更**，
部分程序处理不好——刚选的字被丢掉、候选清空、剩余拼音卡在文档里（Notes/
Electron/终端对 marked 区激活期间的 insertText 有缺陷；Windows 部分宿主对
合成结束/重建的选区记账有缺陷；Linux XIM 桥接/自绘输入同理）。逐键输入只有
一步预编辑更新，因此把渐进上屏也收进同一条合成，兼容面与逐键输入一致，
并与 macOS 系统拼音/微软拼音「合成内已转换段」的行为对齐。

随之统一的行为（三端一致，矩阵见本文各节）：已确认段在预编辑里
以**已转换形态**（汉字而非拼音）随剩余拼音一起显示；Esc / 全部删除取消整条
组词（含未落盘的已确认段）；回车 = 已确认段按确认文本 + 剩余按原始拼音
上屏；退格只回退剩余拼音，剩余删空时已确认段立即落盘收尾；失焦 / 透传键 /
切换输入法时已确认段先落盘（用户确认过的字不丢）。引擎侧不变：
`SelectPrefix` 依旧只消耗候选音节对应的前缀、剩余回灌、即时学习（纯算法，
与平台无关）。

### 预编辑分层样式（已确认段 vs 剩余拼音）

三端预编辑都把「已确认段」与「剩余拼音」放在同一条合成里；macOS / Windows 用同一套
品牌蓝 `#0066EB` 双层样式把它们区分开（Linux ibus 预编辑文本由桌面面板绘制，壳只送
纯文本，样式跟随桌面主题）：

| 段 | 视觉 | macOS（`NSAttributedString` + `setMarkedText`） | Windows（TSF `TF_DISPLAYATTRIBUTE`） |
| :--- | :--- | :--- | :--- |
| 剩余拼音（未确认） | 品牌蓝 `#0066EB` 文字 + 点状下划线 | `.foregroundColor = #0066EB`；`.underlineStyle = single \| patternDot`、`.underlineColor = #0066EB` | `crText = TF_CT_COLORREF #0066EB`、`lsStyle = TF_LS_DOT`、`crLine = #0066EB`、`bAttr = TF_ATTR_INPUT` |
| 已确认段（已转换） | 宿主默认正文色 + 品牌蓝实线下划线 | 不覆盖文字色（跟随宿主）；`.underlineStyle = single`、`.underlineColor = #0066EB` | `crText = TF_CT_NONE`（宿主默认正文色）、`lsStyle = TF_LS_SOLID`、`crLine = #0066EB`、`bAttr = TF_ATTR_TARGET_CONVERTED` |

- macOS：`ChaosetController.refresh` 把
  `ChaosetController.preeditAttributedString(confirmed:pinyin:)` 传给 `setMarkedText`
  （`selectionRange` 仍钉在整串末尾）。宿主若不支持富文本标记属性，会按自身默认标记
  下划线显示整段，提交/取消语义不变（仍只走 `setMarkedText` / `insertText`）。
- Windows：TIP 实现 `ITfDisplayAttributeProvider`（`tip_display.cpp`；类别
  `GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER` 注册见 `tip_registration.cpp`），首次预编辑用
  `ITfCategoryMgr::RegisterGUID` 把两个稳定 GUID（未确认 / 已确认）换成进程级
  `TfGuidAtom`，在 `applyPreedit` 里对合成范围设 `GUID_PROP_ATTRIBUTE`（`VT_I4` atom）：
  整段先设已确认样式，再用 `Clone` + `ShiftStart(confirmedUnits)` 把剩余拼音后缀改成
  未确认样式。提交 / 取消 / 外部终止（`applyCommit`、`applyEndComposition`、
  `OnCompositionTerminated`）前清除显示属性，避免样式残留到落盘正文；atom 注册失败
  时退回宿主默认样式，不影响提交。
- 回归：`shims/macos/tests/key_routing` 断言富文本属性按段分层（`expectedChecks` 同步）；
  `tools/checkuiparity` 的「预编辑分层样式」组静态锁住两端接口 / 颜色 / 属性 / 清理调用。

## macOS 异步引擎管线（2026-11-25，issue #149）

用户要求：**所有平台**的输入法壳都走异步引擎管线——按键路径不等待 daemon，daemon
慢/挂起/失败都不关闭候选窗；只有既有语义路径（失焦、Esc/取消、上屏结束、模式切换）
才关闭。Windows 壳见「零阻塞契约」下的「异步引擎管线」条；这里是 macOS IMK 壳。

- **线程模型**：`EnginePipeline`（`shims/macos/src/EnginePipeline.swift`）为每个
  `ChaosetController` 建一条串行队列和自己的 `EngineClient` 连接（daemon 组词会话按
  连接隔离，多个控制器不能共用）。IMK 的 `handle`/`commitComposition`/`activateServer`
  等回调都在宿主 App 主线程同步执行，**按键路径绝不直接调用引擎**：只把操作压入
  `pendingOps`、用乐观组词态立即 `setMarkedText`，再把操作投给引擎线程。
- **全拼积压合并**：同一连接已确认处于全拼时，队列头连续且同纪元的 `input`
  合并成一次 IPC（文本按序拼接、结果取末 `seq` 一次覆盖所有乐观项），避免快打或
  daemon 变慢时逐键排队造成候选滞后与中间帧闪烁。双拼（`;` 可能提前结束本轮组词）、
  尚未由响应确认模式、跨连接纪元或与其它操作相邻时不合并。
- **乐观预编辑**：`optimisticComp()` = 最后一次已应用 `Comp` + 未应用的输入/退格回放；
  翻页/选词/标点在结果回来前不改变预编辑；按音节退格（⌥⌫）与 Windows/Linux 一样**本地
  回放**（`backspaceLocally`：末段整段删除、用户自己敲的分隔符保留在输入串、预编辑不留
  悬空分隔符；双拼同样按末段近似）。结果按 seq 回投主队列后顺序应用（成功先丢弃已覆盖的
  乐观项）。
- **空组词标点同步上屏（例外）**：无组词/无已确认段/无双拼暂存时，标点在 `handle`
  当下用壳侧镜像输出（`localPunctText`，与引擎 `punct.rs` 同口径、引号配对按按键顺序
  同步推进）`insertText` 上屏，再入队 daemon `punct` 做会话同步/学习，结果以
  `insertedLocally` 抑制二次上屏与失败时的 ASCII 兜底。根因：纯异步时该键在 `handle`
  当下不产生任何客户端回调，微信等自研文本系统的宿主在 `interpretKeyEvents` 当下
  没看到标记区变化/插入，会把原始键送进文档，稍后异步的中文标点再到即成「，,」双份。
  组词中/双拼暂存标点仍走异步（`refresh` 的 `setMarkedText` 同步回调存在）。
- **失败与等待语义**：`EnginePipeline` 以 `unboundedRead: true` 连接 `DaemonTransport`
  （`poll` 等待数据或 `abort()` 唤醒，不再受 250ms 读超时制约）。失败结果**不弹出**
  乐观项（本地预编辑与组词保留）；失焦/取消/会话结束递增纪元（`engineEpoch`）作废
  在飞结果；daemon 不可用按节流用 `rebuild`（`base` 空 + 完整输入串）整串重建，
  不做 2s 强制落盘；失败的 `rebuild` 自己出队（看门狗每 200ms 投一个，不出队会随
  故障时长无界增长）；本地已无组词时 `scheduleRebuild` 结束失联态（停定时器、清
  `current`）；显式选词/联想/标点失败用壳侧已显示文本兜底上屏。失败处理不调用
  面板隐藏。
- **候选窗与 `"..."` 加载占位（stale-while-revalidate）**：已有已应用候选（`current` 非空）时，
  请求在飞期间继续展示最后一次真实候选（`showNativePanel`，不清空、不压高度、不闪占位），
  响应到达后只显示实际候选（不补占位）；**仅当尚无候选可展示且首条在飞请求超过 100ms 宽限期**
  才调用 `showNativeLoadingPanel` 展示单条平静 `"..."` 占位（沿用 `lastRealWidth`/`lastRealHeight`、
  次要字色、无蓝胶囊与键帽）；`refresh` 仅在 `pendingOps` 为空且无候选时才收起，失焦、Esc/取消、
  上屏结束、模式切换等既有路径照旧关闭（不关闭候选窗的慢请求契约不变）。
- **测试**：`shims/macos/tests/key_routing` 用 `settleEngineForTests()` 把「入队 →
  引擎线程 → 主队列应用」跑完再断言；新增乐观预编辑、快打后有序选词、失败不关候选窗
  三条断言；`EnginePipeline.failureInjectionForTests` 只用于测试注入失败。
- **检查**：`tools/checkuiparity` 的「macOS 异步引擎管线」组（含变异测试）静态锁住
  以上不变量；`make vet` 必须绿。

## Linux 异步引擎管线（issue #149，三端统一）

Linux ibus 壳（`shims/linux/engine/`）与 Windows/macOS 同构：**按键路径不等待
daemon**。daemon 慢或挂起只影响候选刷新，不会按住 ibus 主循环，也不会因此关闭候选窗。

- **每 engine 实例一个 `EnginePump` 线程**（`engine_pump.*`）：独占自己的 daemon
  连接（组词会话按连接隔离，同进程多个 engine 不能共用）、FIFO 执行、`setDeadlineMs(0)`
  无限期异步等待响应（`poll` + `abort()` 停机唤醒）、连不上时冷却期外异步拉起。
  主循环只入队，工作线程绝不触碰 ibus API。启动前的 `warmConnect` 与引擎线程的
  单次连接探测都用临时 `O_NONBLOCK` 的 Unix `connect`：不能立即完成就关闭并交给
  后续冷却重试，backlog 已满时绝不阻塞 ibus 主循环。
- **乐观预编辑与 `"..."` 加载占位**：按键只做三件事——操作压入 `pendingOps_`、用
  `optimisticComp()` 立即渲染、投递引擎线程。**已有真实候选（`last_.candidates` 非空）时，
  在飞期间继续展示旧候选（stale-while-revalidate），不刷成 `...`**；仅当尚无候选可展示
  且在飞超过 100ms 宽限期时，由一次性 `g_timeout` 回调到点重绘并调用 `showLoadingLookup()` 展示单条无高亮/无键帽的 `"..."` 占位（非周期心跳）；
  结果到达后按 seq 刷新真实候选（少于 6 项不填充）；**只有既有语义路径**（focus_out、Esc/取消、
  上屏结束、模式切换）才隐藏/清空候选窗与预编辑。
- **结果回投**：引擎线程用 `g_idle_add_full` 唤醒主循环，`drainResults` 按 seq 应用；
  纪元（`epoch_`）不匹配的过期结果直接丢弃（focus_out / 取消 / reset 时递增纪元并
  清空管线）。
- **失败语义（与 Windows `tip_async` 一致）**：失败结果不弹出乐观项；显式选词/
  联想/标点失败用壳侧已显示文本兜底上屏；daemon 不可用保留本地组词，按节流用
  `kRebuild`（`base=""` 先清空引擎输入，再重放壳侧完整输入串）整串重建（不做 2s
  强制落盘，看门狗保证 daemon 存活）；失败的 `kRebuild` 自己出队（不出队会随故障时长
  无界增长）；本地已无组词时结束失联态并停看门狗；没有本地组词时内容键 fail-open 并节流探测。
- **构建与验证**：`shims/linux/engine/build.sh` 编译 `engine_pump.cpp`；本契约由
  `checkuiparity` 的「Linux 异步引擎管线」组静态断言（含变异测试），运行时验证交给
  CI 的 `linux-e2e` 与真机走查。
