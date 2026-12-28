---
name: pinyin-quality-tuning
description: chaoset_ime 拼音匹配与输入预测的质量调优流程（Rust 引擎 crates/chaoset-engine）：如何量化「命中率/首选率」再改排序、常见打分陷阱（用户调频分被当词频、续接预测反噬完整输入）、参数扫描纪律。触发：改进候选排序、拼音匹配、输入预测/联想、末音节残缺输入出不来词、候选排序回归、需要前后对比证明改动有效。
---

# 拼音匹配与输入预测调优（本项目专用）

适用于 `crates/chaoset-engine`（引擎的**唯一实现**）里与
「输入串 → 候选列表」相关的任何改动（切分、匹配层级、排序打分、续接预测、
联想、用户学习加权）。核心原则：**先用数据量化，再改代码；改完必须前后对比**。

## 一、先建量化基线（不要凭感觉改排序）

### 1. 写一个只读扫描器（用完删除，不提交）

在 worktree 里临时新建 `crates/chaoset-engine/examples/scan.rs`（`examples/` 目前
不存在，直接建目录即可），它通过 path 依赖直接 `use chaoset_engine::...`：

```sh
cargo run --release --manifest-path crates/Cargo.toml \
  -p chaoset-engine --example scan -- data/dict_common.tsv
```

骨架（按需补统计与输出）：

```rust
use std::sync::Arc;
use chaoset_engine::{Dictionary, PAGE_SIZE, Session};

fn main() {
    let path = std::env::args().nth(1).expect("用法: scan <dict.tsv>");
    let mut dict = Dictionary::new();
    dict.load_tsv(&path).expect("加载内置词库失败");
    let dict = Arc::new(dict);
    assert_eq!(PAGE_SIZE, 6);

    // TODO: 读 path，筛 2–4 音节、词频 ≥30、词长(rune)==音节数，
    //       按 (词, 拼音) 排序后每 25 条取 1（确定性采样）。
    let sample: Vec<(String, Vec<String>)> = todo!();

    let (mut hit, mut total, mut top1_hit) = (0usize, 0usize, 0usize);
    for (word, sylls) in &sample {
        for form in [
            sylls.join("'"),                    // full
            trim_tail(sylls, 1),                // tail1：最高频形态
            trim_tail(sylls, 2),                // tail2
            initials(sylls),                     // initials
            mixed(sylls),                        // mixed
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let Ok(mut comp) = sess.input(&form, false) else { continue };
            let mut all = comp.candidates.clone();
            while comp.page + 1 < comp.page_count {
                comp = sess.next_page();
                all.extend(comp.candidates.clone());
            }
            let key = sylls.join("'");
            let idx = all.iter().position(|c| c.text == *word && c.syllables == key);
            total += 1;
            if idx.is_some() { hit += 1; }
            if idx == Some(0) { top1_hit += 1; }
        }
    }
    println!("命中率 {:.1}%  首选率 {:.1}%  （{} 次输入）",
        100.0 * hit as f64 / total as f64,
        100.0 * top1_hit as f64 / total as f64, total);
}
```

（`trim_tail`/`initials`/`mixed` 是示意用的辅助函数，按下面场景表实现即可。）

口径（必须固定，否则前后不可比）：

- 词条池：`data/dict_common.tsv` 中 2–4 音节、词频 ≥30、且「词长(rune) == 音节数」
  的规则词条；
- **确定性采样**：按 (词, 拼音) 排序后每 25 条取 1。
  绝不能用 `HashMap` 遍历顺序采样——每次跑的词集不同，数字没有意义；
- 取全部候选用 `Session::next_page()` 翻到 `page_count`（每页 `PAGE_SIZE`=6）；
- 命中判定必须**同时匹配词与音节序列**（`c.text == word && c.syllables == sylls.join("'")`），
  否则同形词的不同切分会被误判为命中；
- release 构建下采样规模单次约 10 秒量级；性能数据要多次采样；
- README「实测数据」里的数字是某一固定口径下的历史基线，不是当前实测值；Rust 侧改动必须
  用本扫描器重新取数，不要把旧数字当现状；

场景定义（缺一不可，覆盖输入法的真实形态）：

| 场景 | 构造 | 为什么必须测 |
|---|---|---|
| `full` | 完整全拼 | 基准，必须不退化 |
| `tail1` | 去掉最后 1 个字母 | **最高频形态**：每个音节都必然经过「打了一半」 |
| `tail2` | 去掉最后 2 个字母 | 更早的中间态 |
| `initials` | 各音节首字母 | 简拼 |
| `mixed` | 首音节全拼 + 其余简拼 | 混拼 |

### 1.1 当前排序键与用户优先规则（改排序前先对齐）

候选管线（实现都在 `crates/chaoset-engine/src/session.rs`）：输入切分（全拼 /
简拼 / 混拼 / 多路径歧义）→ 连写 DP（`Dictionary::query_joined_pinyin`）→ 常规
查询（精确 / 前缀 / 末段续接 / 逐级回退）→ 组合候选
（`RANK_COMPOSITION`，`add_composition_candidates`）→ 单字兜底
（`RANK_SINGLE_BACKFILL`）→ 错拼修正与提升（`add_typo_corrections` /
`promote_typo_corrections`）→ 排序 → 纠错固定第 3 位 → 词典词组封顶 2 页
（`cap_dict_phrases`）→ 分页（`PAGE_SIZE`=6）。

匹配层级常量（数值越小越靠前，`session.rs` 顶部）：
`RANK_EXACT`=0、`RANK_INITIAL_EXACT`=1、`RANK_CONTINUATION`=2、
`RANK_INITIAL_PREFIX`=3、`RANK_PREFIX`=4、`RANK_BACKOFF`=5、
`RANK_CONTINUATION_LEAD`=6、`RANK_TYPO_FIX`=7、
`RANK_COMPOSITION`=`RANK_BACKOFF`+64、`RANK_SINGLE_BACKFILL`=`RANK_COMPOSITION`+16。

改排序、匹配或续接预测时同时遵守：

- 排序改动必须给出**前后对比数据**（命中率/首选率），不得以「看起来更合理」为由提交；
- 回归测试必须**双向**：既证明新能力生效，也证明不反噬既有行为
  （只写正向测试时，「把所有预测候选置顶」这种粗暴实现也能通过）；
- 经验参数（如 `continuationPenalty`）必须经完整基线数据扫描定型，
  取值理由写进代码注释与 README，不允许后来者凭手感调整。
- **整句学习安全约束**：整句式学习记录必须带分段（学习记录的 `segs` 字段），
  只在**完整输入**时作为整句候选、只在用户确认过的**分段边界**剥前缀；部分输入不得
  出现整词候选（打「今」绝不得给出「天星期一」）。细节与双向回归见本文「陷阱 6」。
- **候选/排序硬约束**：候选只来自真实词条；单字兜底
  只在 `rankSingleBackfill`（排序层最末；分页再由 `interleave_single_chars` 与前面各层交织——**首页纯词组**、
  第 2 页起每页各半，单段输入/无兜底时保持原序，总数与页数不变）；错拼输入不追加单字兜底（纠错固定
  第 3 位）；单段输入只出单字；超段仲裁仅全拼。中英混输的独立大写单字母在候选与输入逐音节
  逐字对齐时仅做展示层大小写映射（`Agu` → `A股`），不得借此新增候选、改分或改排序；全大写
  拼音仍按中文候选处理。**排序第一顺位是「匹配了几个音节」**：由
  `candidate_tier` 给出 0 用户完整消费 → 1 内置完整消费 → 2 续接补全 → 3 组合完整消费（词库真实
  词段拼接吃完输入，**只在本次输入没有任何真实词条整词命中时启用**，否则「你号/你毫」这类拼接噪声
  会顶到单字之前）→ 4 未完整消费 → 5 回退层/单字兜底；「完整消费」按音节算（候选音节数 ≥ 首选
  切分里完整音节的个数）；层内依次是**来源（用户 > 内置）**、rank、得分/词长/字典序。纠错候选不参与
  分层（由 `place_typo_fixed_position` 固定从第 3 位起），错拼/手误输入不启用组合层。
  **用户词组优先且不限数**（完整消费输入的用户词组查询无上限、在同一消费层级内置顶）；
  **学过的续接词**视同完整消费置顶——用户曾在这个输入下确认过「少打一个字母」的词，下次同一输入
  它排第 1，学过的偏长词不提升；**词典词组封顶
  2 页**（`MAX_DICT_PHRASES`=12，用户词组与单字不计，由 `cap_dict_phrases` 执行；只数
  不剔位——逐级回退的真实词组排在用户学过的单字之后是既有语义，Linux E2E 导入词用例守着）。上屏学习三条路径（`session/learn.rs`）缺一不可：调频+共现
  （`learn_selection`）、相邻共现词组进化（`learn_phrase`，阈值 2 次）、渐进选段整句固化
  （`seq_segs` + `learn_progressive_sequence`，组词从空重启即作废）——
  用户拼过的词组从不进词库；渐进上屏必须按音节消费输入前缀（`select_prefix` →
  `consume_input_prefix`，显式分隔符/省写/错拼整串），否则剩余串与整句学习都会被污染。


**单字兜底**：任何多段非错拼输入都在列表末尾追加首段全量单字
（≤`SINGLE_SYLLABLE_EXACT_LIMIT`=300），层级 `RANK_SINGLE_BACKFILL`，列表最末
纯单字收尾；错拼输入（`shape.typo_suspicious` / `mid_suspicious` / `tail_suspicious`）
不追加——纠错候选才是主路径。

**单段输入只出单字**：单音节全拼（`diao`/`zhong`/`jie`）与单字母声母（`d`/`y`）
的拼音匹配层**只允许单字**，不出现任何词语：前缀扩展词（`diao` 的「调用」、
`jie` 的「结果/节约」）和连写全匹配词（`jie` 的「饥饿」、`xian` 的「西安」、
`tuan` 的「图案」）都不出。要打词用显式分段（`ji'e`/`xi'an`/`tu'an`）或完整
多音节输入；联想是上屏后的独立路径。`zh`/`ch`/`sh` 是多字母简拼，仍出词候选。
回归：`session.rs::test_single_segment_only_single_chars`（及同模块内单段相关测试）。

**两个 exact 上限不要混**：单音节全拼/单段声母（y/j/zh…）/单字兜底用
`SINGLE_SYLLABLE_EXACT_LIMIT`=300（同音字全量，yi 141 等）；**多段**简拼/混拼的
词候选用 `INITIALS_EXACT_LIMIT`=120（放大到 300 会让 zg/dz 候选膨胀到 ~80 页，
稀释单字页位）。

### 2. 拿基线：优先独立 worktree，确因构建成本才用 git stash

优先在独立 worktree/另一检出跑 main 基线，不动当前工作区；确因构建成本必须留在当前目录时，用下面的 stash 流程，`pop` 后核对 `git status`：

```sh
git stash push -- crates/chaoset-engine/src/   # 暂时退回 main 的引擎实现
cargo run --release --manifest-path crates/Cargo.toml \
  -p chaoset-engine --example scan -- data/dict_common.tsv
git stash pop
git status --short                            # 确认改动回来了
```

扫描器放在 `examples/`，**不要**把它放进被 stash 的 `src/`；跑完记得删除
`examples/scan.rs`（`git status` 确认），不要提交扫描器。

## 二、打分陷阱

### 陷阱 1：拼合造词的边界

候选**首屏只能来自已存在的词**：词典词条 / 用户词库 / 学习记录。不得用多词 DP
把词典片段自由拼成复合候选（`nihaoma` →「你号码」、`womende` →「我们的」、
`zhonghuarenmingongheguo` →「中华人民共和国」）占据首屏。长输入的正确形态是
「最长已有词前缀 → 更短前缀 → 首音节单字」，由用户逐段/逐字 `SelectPrefix`
拼出整句；联想同样只查词典/用户词库。

**注意区分「组合」与「匹配」**：

- 词库里真实存在的词条仍要用 DP/连写匹配兜底（`query_joined_pinyin`，避免音节
  切分枚举上限漏掉长词），单字候选始终保留；
- 「已有词组合」候选（长输入=长+输入、图中=图+中，每一段都是词库已有词）只在
  `RANK_COMPOSITION` 层（所有真实词条与回退碎片之后）给出，不能改变原有首选；
- 错拼修正路径是唯一例外：只有该输入没有任何整词级纠错命中时，组合候选才提升
  到精确层（最多 8 个）。错误路径的 DP 在 `src/typo.rs::composed_phrase_entries`，
  正常输入的组合在 `session.rs::add_composition_candidates`；
- **整词级纠错命中时整批丢弃同批组合候选**（`drop_typo_compositions_when_word_found`）：
  `word_found=true` 说明已给出用户真正想打的整词，同一串的「已有词两段拼合」只是噪声
  （`nihaox` → 你+号/你+毫；`womend` → 我+门/握+们）。判据要看 `typo.phrase_added`
  （组合 DP 候选的 key 集合），**不能按「typo_fix 标记」一刀切**——整词级纠错候选
  （`一周目`、`长输入`）也带 typo_fix，误删会把正确修复结果一起丢掉；
  `phrase` 噪声必须与「完整前缀 + 末音节首字母」的高频形态联系起来评估（这是每个
  多音节输入的必经帧，不是罕见手误）：固定口径 = 常用词（2-3 音节、词频≥40）× 26
  个尾字母，统计首页里「typo_fix 且不是词典真实词条」的候选；合格线是 0.0%（若有非零，
  说明整批丢弃没生效或 `word_found` 判定被绕过）；
- **反序双字母分两档**（`syllable.rs` 的 `SOFT_MISTAKE_PAIRS` 等规则表）：
  - 强制归位（gn/hz/hc/hs/ev → ng/zh/ch/sh/ve）：**只在无法完整切分时**才触发
    （`gongneng` 的 gn 跨 gong+neng 边界、纯简拼 `gn` 都合法，不能误判），
    触发时只提升归位修正、通用编辑保持低层，否则会被常规混拼（`hzong` 的
    「汇总」）或用户学习词挤掉；
  - 软纠错（oa/au/eu → ao/ua/ue）：只在纠错路径里最高优先级，不强制触发、不无条件
    提升（可能与合法混拼同形）。
  两侧都合法的相邻互换（ai/ia、ui/iu、ou/uo、ei/ie、an/na、en/ne、in/ni、un/nu）
  不要强行纠错。回归：`session.rs::test_common_mistake_bigrams_in_words` 等。
- **高置信度纠错候选固定第 3 位起**：排序后把 `typo_fix` 且已提升到精确层的
  纠错整体插到第 3 位；低置信度纠错仍在末尾；无纠错时按正常排序。改动候选排序
  必须保留该位置契约（`promote_typo_corrections` 与相关测试）。
- **任何多段输入都可逐字挑选（单字兜底）**：回退本身仍只取首段 top10（避免
  候选池/翻页膨胀）；但任何多段输入（全拼/混拼/简拼，含 `shipei`、`kkdz`、
  `zg`）都在列表末尾追加首段全量单字（`RANK_SINGLE_BACKFILL`，排序层最末；分页再由
  `interleave_single_chars` 与前面各层交织——首页 6 位全给词组、第 2 页起每页各半，单段/
  无兜底时保持原序，总数与页数不变），保证 `SelectPrefix` 能选到 top10 之外的字
  （shipei → 适 + 配）。上限 `SINGLE_SYLLABLE_EXACT_LIMIT`=300；单段输入本身
  已是全量单字，不重复追加。错拼输入不追加（会破坏「纠错固定第 3 位」）。
  回归：`test_backoff_promotion_and_single_backfill`、
  `test_typo_input_has_no_single_char_backfill`、`test_pages_interleave_backoff_single_chars`。
  **首页一位都不让**（用户心理学 + 3000 词量化 + 用户需求「常用词前两页可得、没有时迅速
  到单字」）：首页第 4–6 位是「少打一个字母」的续接词高频位，首页 3+3 让续接词首页命中
  96.0%→84.5%、4+2 → 90.4%、5+1 → 93.8%，6+0 零损失；首页全给词组时前 9 个常用词落在前
  两页，第 2 页起每页都有单字，选单字最多翻 1 页。
  **逐字拼出词典已有的词也要调频**：词典词逐字拼出必须与整词选中同一口径 `bump_word`
  （不带分段，2 字词典词打 shi 出前缀候选是正常行为）。漏掉这一步时整词选中会置顶、
  逐字拼出的同一个词却按词典词频排在不常用同音词之后（shipei → 适 + 配 后再输入
  shipei，「失陪」30 排在「适配」8 前面）。回归口径：逐字拼出词典词后再次输入同一串，
  该词必须排在不常用同音词之前。
  **完整匹配契约**：`select_prefix` 对候选音节字母序列与输入（无显式分隔符）完全一致的
  候选强制整串消耗，是对回溯对齐的契约级兜底；纠错候选整串清空。回归
  `test_full_match_always_consumes_all_input`（精确/偏长/续接/纠错/双拼）。
- 任何改动都必须保持「真实词条优先」：组合候选不得进入首屏（`PAGE_SIZE` 内）。

若将来重新评估任何拼合逻辑，注意这个坑：`UserDict::score` 返回「次数 × 500 ×
时间衰减」，量级数千，静态词频只有 1–99——直接把它当词频再乘音节数，用户学过
的单字会放大成几千分霸榜，把完整词挤成碎字拼接（`wmd` 出「我没的」）。用户权重
必须走单独的上下文加成分支，不能当静态词频用。

### 陷阱 2：续接预测反噬完整输入

末音节在输入串上**无法区分**「已打完」与「还差几个字母」：
`yisha` 既可能是 `yi'sha`（一霎，完整）也可能是 `yi'shang` 的前缀。
如果无条件把续接候选置于最高优先级，「一霎」会被高频的「以上」压掉。
所以**续接不得提到精确层同层比分**，层内定序与代价必须用第一章的扫描器在改动前后
实测（`full` 必须不降、`tail1` 看取舍），不沿用任何历史数字。

现行做法（用户明确要求「完全消耗所有输入拼音的结果优先」）：干净切分下续接落
`RANK_CONTINUATION`=2，**严格排在精确层之后**，层内再按「词频 − `CONTINUATION_PENALTY` ×
补全字符数」竞争；只对「输入压根无法切成干净音节」（`quanmia` → `quan'mi'a`）的情况
让续接强制领跑（`RANK_CONTINUATION_LEAD`）。固定口径扫描（1131 词 × 5 形态）：full 首选
80.3→80.5、首页命中不变；tail1 首选 46.5→43.0、首页 88.2→87.0——这是已知且被接受的
代价（`zhonggu` 先给 中古，中国 紧随首页第 2～4 位仍可达）。`CONTINUATION_PENALTY`=30
仍是层内定序的定型值，续接不要再提回 `RANK_EXACT` 同层比分（那是旧行为：高频续接
「世界」会插到 `shiji` 的精确词「事迹」前面）。

### 陷阱 3：把「末段是完整音节」当成不需要预测

`zhonggu` 的末段 `gu` 本身是合法音节，直觉会认为「精确匹配已经够了」。
反例：按此直觉实现，只能出「中古」，「中国」永远不可达。
判据应是「该音节还能否延长（是否存在以它为前缀的更长音节）」，
不是「它本身合不合法」。见 `syllable.rs::syllable_continuations` 与
`dict.rs::query_continuation`。

### 陷阱 4：形态判据必然误伤「手误 vs 合法混拼」

错拼修正（`zhogn` → 中）最容易写错的地方，是试图用**串形态**区分「手误」与
「合法简拼/混拼」。这条路走不通，因为两者在字形上高度同形：

| 输入 | 是手误吗 | 能切成什么 |
|---|---|---|
| `nihap` | 是（想打 nihao） | `ni + ha + p`（有完整音节） |
| `chifanl` | 否（吃饭 + l） | `chifan + l`（有完整音节） |
| `zhogn` | 是（想打 zhong） | `z + h? + o + g? + n?`（全是碎片） |

正确做法是**双层设计**：
1. 预筛只用形态做**保守排除**（能切成「完整音节 + 声母」的一律信任，见
   `syllable.rs::has_clean_full_split` / `has_clean_syllable_split`），目的是省
   开销，不是做最终判断；
2. 是否让纠错候选领跑，由**词典事实**决定：纠错命中的词频必须 ≥ 常规单词级
   候选最高词频的若干倍（本项目取 2，见 `session.rs` 的 `TYPO_PROMOTE_RATIO`）。

**纠错候选不得无条件置顶**：放开后合法混拼首选率会明显下滑，`zhongg` → 中国 这类
既有用例直接失败（`session.rs` 的相关测试守着）。改动这个门槛必须在 `mixed` 场景
用第一章的扫描器给出前后对比数据。

另一个必须避开的坑：比较「常规候选有多强」时**只能用单词级精确匹配**
（`RANK_EXACT` / `RANK_INITIAL_EXACT`），不能用 Score 或任何含「拼接/组合产物」的
候选。DP 拼接候选的 Score 含多字词奖励，碎片拼接「中欧个」能到很高分，而真实
高频单字「中」很低——拿它做门槛，纠错会被永远挡住。

### 陷阱 5：纠错生成的性能陷阱（毫秒级延迟）

单次编辑会产生上百个修正串。两个开销必须分开控制：

- **生成便宜**（纯音节 DP 校验，微秒量级）；
- **每条一次的词典 Trie 查询很贵**（上百条修正串累计查询会把单键耗时抬一个数量级
  以上，`zhonguo` 这类典型输入即受影响）——两个量级都用 `examples/scan` 计时实测
  （release 构建、多次采样），不写死数字。

因此：① 修正串只取**首条切分**，不枚举全部歧义路径；② 实际查询条数用独立
常量封顶（`session.rs` 的 `TYPO_MAX_QUERIES`=32），不要让它等于生成上限。另外
生成时的候选过滤要用**纯音节 DP**（`syllable.rs::has_clean_syllable_split`），不能
用完整预筛——后者内部还会做一次切分，而上限外的前几千条候选都会被白跑一遍。

### 陷阱 6：学习到的整句变成「整词贪婪匹配」

**学过的整句不得变成整词贪婪匹配**：学过「今天星期一」后，打「今」不能直接给候选
「天星期一」；否则用户这次只想打「今天」时会被整词候选/联想尾巴挤掉，
之前的输入习惯反而变成负资产。

反例（整句候选不加分段限制时）：
- 整句候选一键上屏 → `bump_word` 把任意长整句写进 Words（无长度上限），
  打 `jin` 时整句排在「今天」之前，上屏「今」的联想首条直接是「天星期一」
  （score 500，第 2 条才是「天」70）；
- 尾巴还能被 `associateSelect` 再学习：之后 `tian` 下「天星期一」反超「天气」，
  形成污染循环；
- 音节数多的组合在只约束 Phrases 表时可能完全学不到。

正确做法（`session/learn.rs` 的上屏学习与联想剥前缀逻辑 + `userdict.rs` 的 `segs` 字段）：
1. 学习记录带**分段**：整句 `今天星期一` → `segs=[今天,星期一]`
   （`userdict.rs` 的 `bump_word` / `bump_phrase` 均接受 `segs`）；
2. 整句候选**只在完整输入**时参与（部分输入的前缀层过滤整句式记录，
   `session/learn.rs::is_sentence_entry`）；
3. 联想剥前缀只允许在**分段边界**（`strip_at_segment_boundary`）：今天→星期一 ✓、
   今→天星期一 ✗；普通词典词/词组进化的行为不变；
4. 「一键整句上屏」按逐段确认的等价路径学习分段词，与逐段选择落同一套数据；
5. 旧数据没有 `segs` 时用主词典切分推断边界（`infer_segs`），推断不出按普通词
   处理；推断必须用「分段数最少」DP，**不能用最长词贪心**（词典里「天星」这类
   长词会把「天星期一」切成 [天星,期,一]，联想上屏「天」后丢失「星期一」）。
   推断与候选搜索共用 `MAX_SEARCH_STEPS` 步数预算，耗尽时保守按普通词处理，
   不能在异常大的旧记录上退化成无界 O(n²) 查询。

回归测试必须双向（`session.rs::test_user_sentence_not_prefix_candidate`、
`test_associate_sentence_only_at_segment_boundary`）：正向证明完整输入时学到的
整句确实被加权、分段边界续接仍在，反向证明部分输入/联想不出现整词尾巴且
「今天」首选不受影响。只测正向的话，「有整句记录就无条件置顶」这种粗暴实现也能
通过。

三个容易漏的边界：

- **渐进段累积要随组词中止清理**：`seq_segs`（`session/learn.rs`）若只在 `select` 清，
  退格到空后重新组词会把已经上屏的段拼成伪整句（「今天」→退格到空→打 wo 选「我」
  →写出「今天我 segs=[今天 我]」）。现行清理点：`input` 从空组词开始时、`reset`、
  `select`、`associate_select`（回归：`learn::progressive_segments_reset_when_composition_restarts`）；
- **旧数据分段推断不能用最长词贪心**（见上）；
- **渐进上屏必须按音节消费输入**：`select_prefix` 不能按首选切分 token 的字母数切
  `input_raw`——显式分隔符（`ni'hao'shi'jie`）会从 `hao` 中间截断、省写
  （`niou`→`niu`）会多留字母、错拼修正候选会残留碎片；错误剩余串既污染候选，
  也让 `seq_segs` 的整句学习失效。现行实现 `session.rs::consume_input_prefix`
  （Go 同口径：逐音节块匹配省写/别名/模糊/声母/半截拼音，块间跳过分隔符；
  整串匹配不上或 `typo_fix` 候选按整串上屏清空）。回归：
  `learn::progressive_selection_with_separators_learns_sentence`、
  `learn::select_prefix_consumes_aliases_and_typo_fixes`。

### 陷阱 7：重构/拆文件把学习路径整体丢掉

`select` / `select_prefix` / `associate_select` 只对单段 `bump_word` 的话，用户逐段
拼出的「你好世界」从不进词库，表现为「自己输入过的词组没有自动记忆」。这类丢失
**不会让任何现有测试变红**（冻结快照只回放输入/选词，不验证学习结果），只能靠
「学过 → 再输入置顶」的端到端用例抓住。

现行契约：上屏学习三条路径缺一不可（`session/learn.rs`）——调频+共现
（`learn_selection`）、相邻共现词组进化（`learn_phrase`，阈值 2 次）、渐进选段整句
固化（`seq_segs` + `learn_progressive_sequence`，组词从空重启即作废）。

核对方法（重构、按职责拆文件、跨语言重写后各跑一次）：

```sh
# 学习入口只允许一处：三个符号都必须落在 session/learn.rs，
# 调用方只有 select / select_prefix / associate_select；找不到就是丢了，不是「优化掉了」
grep -rn 'seq_segs\|learn_phrase\|learn_selection' crates/chaoset-engine/src/
cargo test --manifest-path crates/Cargo.toml -p chaoset-engine learn
```

判据：端到端回归至少覆盖「渐进拼词 → 再输入置顶」「相邻共现满阈值 → 词组」「部分
输入不出整句尾巴」三条（`learn.rs` tests）。

### 陷阱 8：渐进选词的拼音消耗按块贪心取最长

`consume_input_prefix`（`session.rs`）负责「选了候选后剩多少输入」：按候选音节逐个在
输入块头匹配。**不能贪心取最长匹配**：模糊音开启时 `xin` 的模糊形态是 `xing`，输入
`xingai` 选「新改」[xin,gai] 会按 `xing`+`ai` 对齐，第二个音节对不上就停止，把 `ai` 留给
下一轮（issue #162）；续接 `xinge`→「信鸽」剩 `e`、`xingan`→「新干」剩 `an` 同病。

正确做法是**回溯对齐**：枚举每个音节在块头的全部对齐（精确/模糊/省写/前缀），按「匹配
音节数 > 剩余能独立成词（空 > 全完整音节 > 含碎片） > 精确匹配数 > 消耗字母数」取最优；
显式分隔符的块（`xing'ai`）不拆给两个音节，且**优先整块消费**（块头同时有精确前缀 `xin`=3 与
模糊整块 `xing`=4 时取后者，否则 `g` 会留在块内残余）。被否掉的两条路：
- 「候选字母序列 == 输入去分隔符就整串清空」：续接/省写/前缀形态仍残留；
- 「块头精确优先于模糊」：把模糊音单字 `xing`→「心」打断成剩 `g`。

回归必须双向（`test_select_prefix_fuzzy_alignment_consumes_all` /
`test_select_prefix_fuzzy_alignment_keeps_remainder_semantics` /
`test_consume_input_prefix_alignment_table`）：正向证明三种残留形态整串消耗，反向证明
`xing`→「心」整串、`xinge`→「心」剩 `ge`、省写 `niounai`→「牛」剩 `nai`、`zhonggu`→「中国」
整串、`xing'ai` 不跨块都不变。非模糊音行为由冻结快照守住（改之前先跑一遍确认 0 差异）。
排查同类「选词后残留字母」用 `replay`：场景 `config.fuzzy=true` + `input` + `selectPrefix`，
对比 `steps[-1].comp.input` 是否为空。

### 陷阱 9：预编辑切分固定最长贪心，与首选候选不一致

`tokenize_pinyin` 的首选切分是最长贪心（`dfs_full` 从长到短），预编辑分隔与按词退格
粒度若固定用它，`jineng` 首选「技能」时显示 `jin'eng`、`henan` 显示 `hen'an`（河南）、
`keneng` 显示 `ken'eng`（可能）——词库审计 12,000 词有 78 条（0.7%）不一致，且全是高频词。
`compose` 在首选候选音节字母序列与输入完全一致、且输入无显式分隔符时用首选候选
的切分生成预编辑（`display_tokens`，同时写回 `self.tokens` 供 `backspace_word`）；续接/
模糊/纠错候选字母序列与输入不一致、显式分隔符是用户划好的边界，都不跟随。

**模糊音下「精确匹配优先于模糊匹配」是陷阱**：实现并量化过（`fuzzy_hit` 标记 + 同层内
精确先于模糊）——精确输入首选率 620→627，但模糊形态输入首页命中 325→307、首选
310→138：「公司/政治/实际/事实/知识/显示」对分不清 zh/z、sh/s 的核心用户掉出首页。
模糊音下同层按词频竞争是中性默认，不要再试这条路；若将来要做，必须先用「模糊形态输入
首页命中率」做门禁（审计口径：随机一个音节换成 `fuzzy_syllable_variants` 变体）。

### 陷阱 10：碎片导航的同频截断非确定性

`Dictionary::query_exact` / `query_prefix` 对声母碎片（`z` 展开 zi/zhi/zhe…）的输入序来自
HashMap 迭代；若只用不稳定 `sort_by(freq)` 再 `take(limit)`，截断边界恰好落在同频段时
（`zzz` 首段 z 的兜底单字截在 freq=50：者/只/则…）哪些同频词被保留是随机的——同一输入
在不同进程给出不同候选。这个问题藏在列表末尾（快照只记首页）从未暴露，分页交织把
兜底首项提到首页后立刻被 `replay_output_is_byte_identical_for_tsv_and_binary` 抓住。
修法：排序键补齐 `freq desc → word asc → syllables asc`（与 `query_exact_and_prefix` 一致）。
回归：`dict::tests::test_query_exact_same_freq_order_is_deterministic`。排查同类问题的口径：
同一场景用 debug `replay` 连跑 6 次 `md5` 必须一致，再比 TSV 与 `.bin`。

## 三、参数扫描纪律

任何引入的经验参数（惩罚系数、阈值）都必须：

1. 在**完整基线数据**上扫描至少 4–5 个取值，把每个取值的关键指标记下来；
2. 选值要有明确理由：本项目 `CONTINUATION_PENALTY = 30` 是唯一同时保住
   「full.top1 不降」与「tail1.top1 最大」的点（20 侵蚀完整输入，40 收益缩水）；
3. 把扫描结论写进代码注释与 README，不留在对话里——否则下次有人「顺手调一下」
   就会破坏平衡且无人知道边界在哪。

## 四、改动后的验证清单

```sh
# 格式与静态检查（engine 是 Rust；Go 只剩 dictgen 与 checker）
cargo fmt --all --manifest-path crates/Cargo.toml --check
go build ./...
make vet

# 单元测试 + 数据契约 + 冻结基线（场景数以 wc -l < crates/chaoset-engine/tests/data/parity_expected.jsonl 现取；行为回归会自动红）
cargo test --manifest-path crates/Cargo.toml

# Rust 发布构建与本机实测（Go-free：CLI + daemon + dictc）
make build

# 词库重新生成仍走 Go 构建期工具（`make build-tools` 产出 bin/chaoset-dictgen）
go run ./cmd/chaoset-dictgen ...

# CLI 统一用 chaosetctl（单二进制 multicall）：chaosetctl version / client / config ...
```

全部冻结场景（`crates/chaoset-engine/tests/parity_scenarios.rs` +
`tests/data/parity_expected.jsonl`）覆盖候选文本/打分/预编辑/分页/上屏；**任何
匹配/排序行为的有意改动都会让它失败**，必须重新生成快照并在 PR 里说明依据：

```sh
cargo run --release --bin replay --manifest-path crates/Cargo.toml -- \
  --dict data/dict_common.tsv \
  --scenarios crates/chaoset-engine/tests/data/parity_scenarios.jsonl \
  > crates/chaoset-engine/tests/data/parity_expected.jsonl
```

性能数据必须多次采样对比（项目没有内建 benchmark，用临时 `examples/scan` 计时或
多次 release 构建实测），单次结果抖动大，容易把噪声判成回归。

## 五、回归测试要守住的两个方向

新增排序/匹配能力时，测试必须**双向**覆盖，缺一不可：

- **正向**：新能力真的生效（`zhonggu` → 中国、`quanmia` → 全面）；
- **反向**：不反噬既有行为（`yisha` → 一霎、`nihao` → 你好、`jingchang` → 经常）。
  只写正向测试的话，「把所有预测候选置顶」这种粗暴实现也能通过。

参考 `session.rs` 的续接测试（预测生效 / 不反噬完整输入 / 常用词守门三段式），
以及 `tests/parity_scenarios.rs` 的冻结基线。
