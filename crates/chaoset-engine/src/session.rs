//! 输入法会话状态机：按键组词、候选词排序、分页、渐进选择与联想。

use std::sync::Arc;

use crate::dict::Dictionary;
use crate::punct::PunctState;
use crate::s2t::to_traditional;
use crate::shuangpin::{ShuangpinDecoder, ShuangpinScheme};
use crate::syllable::{tokenize_pinyin, Token, TypoCorrection};
use crate::userdict::UserDict;
use crate::{SearchBudget, MAX_SEARCH_STEPS};

// 上屏学习（调频/共现/历史/词组进化、渐进整句固化、分段推断）按职责独立成文件。
mod learn;
mod pipeline;

pub const PAGE_SIZE: usize = 6;

// ── 匹配层级常量（对齐 Go compose_rank.go，数值相对关系不能变）────────
// 层级是第一排序维度：跨层的先后由 rank 决定，词频打分只在同层内起作用。
pub(crate) const RANK_EXACT: i32 = 0; // 全拼单词完全匹配（jingchang → 经常）
pub(crate) const RANK_INITIAL_EXACT: i32 = 1; // 简拼/混拼单词完全匹配（zg → 中国）
// 末段残缺续接（zhonggu → 中国，daxu → 大学）：存在干净解析时落在该层，
// 严格排在完整消费输入的精确匹配之后；无法干净切分时改用
// RANK_CONTINUATION_LEAD 领跑（见 compose 里的 continuation_rank）。
pub(crate) const RANK_CONTINUATION: i32 = 2;
pub(crate) const RANK_INITIAL_PREFIX: i32 = 3; // 简拼偏长词（zg → 中国人民）
pub(crate) const RANK_PREFIX: i32 = 4; // 全拼偏长词续接（jing → 经济）
pub(crate) const RANK_BACKOFF: i32 = 5; // 逐级回退前缀（nihaox → 你好）
pub(crate) const RANK_CONTINUATION_LEAD: i32 = 6; // 无法干净切分时的续接领跑（quanmia → 全面）
pub(crate) const RANK_TYPO_FIX: i32 = 7; // 错拼修正候选初始层级（最低，仅保证列表末尾可见）

/// 按切分边界重建预编辑，并**原样保留用户输入**（对齐 Go preeditWithCase）。
///
/// 预编辑是「按回车会原样上屏的内容」的预览：用户敲 NIHAO 时看到 NI'HAO，
/// 敲 LUE 时看到 LUE（不能归一成 LvE），敲 `ni'hao` 时看到 `ni'hao`。
/// 做法是把输入去掉显式分隔符后与音节切分逐个字符对齐：长度一致只插入
/// 音节分隔符，字符一律取用户原始字符；长度不一致（别名归一 `niou→niu`、
/// 双拼解码等）连分隔符也不猜，原样返回输入，绝不改写用户敲下的字母。
fn preedit_with_case(input: &str, tokens: &[Token]) -> String {
    let src: Vec<char> = input.chars().filter(|c| *c != '\'').collect();
    let canon_len: usize = tokens.iter().map(|t| t.text.chars().count()).sum();
    if src.len() != canon_len {
        return input.to_string();
    }
    let mut out = String::new();
    let mut idx = 0;
    for (i, tok) in tokens.iter().enumerate() {
        if i > 0 {
            out.push('\'');
        }
        for _ in tok.text.chars() {
            out.push(src[idx]);
            idx += 1;
        }
    }
    out
}

/// 中英混输时保留独立大写单字母的字面形式。
///
/// 例如 `Agu` 的小写视图仍按 `a'gu` 正常召回“啊股/阿股”，但在候选文本
/// 与音节逐字对齐时，把对应 `a` 的汉字恢复为用户按下的大写 `A`，得到
/// “A股”。只处理独立成音节的单字母（普通话里只有 a/e/o），且要求整串
/// 同时含大小写；`NIHAO` 仍按普通大写拼音处理，不会把整个中文候选变回
/// 拉丁字母。音节数变化、续接/错拼等无法稳定逐字对齐的候选保持原样。
fn restore_mixed_case_literals(input: &str, syllables: &str, text: &str) -> String {
    let raw: String = input.chars().filter(|c| *c != '\'').collect();
    let has_lower = raw.bytes().any(|b| b.is_ascii_lowercase());
    let has_upper = raw.bytes().any(|b| b.is_ascii_uppercase());
    if !has_lower || !has_upper {
        return text.to_string();
    }
    let sylls: Vec<&str> = syllables.split('\'').filter(|s| !s.is_empty()).collect();
    let mut chars: Vec<char> = text.chars().collect();
    if sylls.len() != chars.len() || sylls.concat() != raw.to_ascii_lowercase() {
        return text.to_string();
    }

    let mut offset = 0usize;
    for (idx, syll) in sylls.iter().enumerate() {
        let end = offset + syll.len();
        let part = &raw[offset..end];
        if syll.len() == 1
            && crate::syllable::is_syllable(syll)
            && part.as_bytes()[0].is_ascii_uppercase()
        {
            chars[idx] = part.as_bytes()[0] as char;
        }
        offset = end;
    }
    chars.into_iter().collect()
}

/// 把输入串按显式分隔符 `'` 切成「分隔符项」与「字母串」交替的片段：(true, "'") 是
/// 分隔符本身，(false, run) 是两个分隔符之间的字母串（空串不产出）。双拼重建退格栈用。
fn split_separator_runs(input: &str) -> Vec<(bool, &str)> {
    let mut out = Vec::new();
    let mut start = 0usize;
    for (idx, c) in input.char_indices() {
        if c == '\'' {
            if idx > start {
                out.push((false, &input[start..idx]));
            }
            out.push((true, "'"));
            start = idx + c.len_utf8();
        }
    }
    if start < input.len() {
        out.push((false, &input[start..]));
    }
    out
}

/// 输入形态判定结果（Go composeShape 的 Rust 版，纯函数产出）。
/// 决定续接层级、常规路径是否走昂贵的 prefix 收集、超段仲裁口径与错拼
/// 走不走纠错路径。
#[derive(Debug, Clone, Default)]
pub(crate) struct ComposeShape {
    pub(crate) min_pattern_len: usize,
    pub(crate) all_exact_shape: bool,
    pub(crate) typo_suspicious: bool,
    pub(crate) mid_suspicious: bool,
    pub(crate) tail_suspicious: bool,
    pub(crate) mistake_input: bool,
    pub(crate) input_segs: i32,
    pub(crate) max_input_segs: i32,
    pub(crate) input_has_initials: bool,
}

/// 候选召回通道（显式来源标签，独立于数值 rank——rank 数值在不同召回通道会复用）。
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub(crate) enum RecallTag {
    #[default]
    Exact, // 原串整词精确（纯全拼 token，无模糊替换）
    Initials,         // 原串含声母碎片的简拼/混拼整词命中
    Continuation,     // 末音节残缺续接
    ContinuationLead, // 无法干净切分时的续接领跑（quanmia → 全面）
    Prefix,           // 前缀扩展词（如中国人之于中国）
    Backoff,          // 截断部分输入 token 后的回退命中（含回退命中的单字）
    Typo,             // 纯纠错路径命中
    Composition,      // 已有词拼接候选
    SingleBackfill,   // 首段单字兜底
}

/// 计算输入形态（Go analyzeShape 的逐项镜像）。
fn analyze_shape(input: &str, patterns: &[Vec<Token>]) -> ComposeShape {
    let mut sh = ComposeShape {
        all_exact_shape: true,
        ..Default::default()
    };
    if let Some(first) = patterns.first() {
        sh.min_pattern_len = first.len();
    }
    for pat in patterns {
        if pat.len() < sh.min_pattern_len {
            sh.min_pattern_len = pat.len();
        }
    }
    // 输入的「最干净解析」：所有音节都是完整全拼、且没有任何一段被拆成
    // 声母简拼。只有存在这样一条干净解析时，续接才退居次要位置。
    for pat in patterns {
        if pat.len() != sh.min_pattern_len {
            continue;
        }
        if !sh.all_exact_shape {
            break;
        }
        for tok in pat {
            if !tok.is_exact {
                sh.all_exact_shape = false;
                break;
            }
        }
    }
    sh.typo_suspicious = crate::syllable::misspelled_from_patterns(input, patterns);
    sh.mid_suspicious = !sh.typo_suspicious && crate::syllable::has_mid_isolated_initial(patterns);
    sh.tail_suspicious = !sh.typo_suspicious
        && !sh.mid_suspicious
        && crate::syllable::has_tail_isolated_initial(patterns);
    // 含「反序双字母」的输入：拼音里不合法，属最高置信度手误。整串能切成
    // 完整音节或纯声母简拼时，反序组合可能跨音节/声母边界（gongneng 的
    // gn = gong+neng；gn 简拼 = gong+neng），不能当手误。
    sh.mistake_input = !crate::syllable::has_clean_full_split(patterns)
        && !crate::syllable::all_initial_patterns(patterns)
        && crate::syllable::has_common_mistake_cluster(input);
    if let Some(first) = patterns.first() {
        sh.input_segs = first.len() as i32;
        sh.input_has_initials = first.iter().any(|t| !t.is_exact);
        for pat in patterns {
            if pat.len() as i32 > sh.max_input_segs {
                sh.max_input_segs = pat.len() as i32;
            }
        }
    }
    sh
}

/// 错拼路径的共享状态（Go typoState）。
#[derive(Default)]
struct TypoState {
    /// 已加入候选池的纠错词条（词 + 音节串）。
    added: std::collections::HashSet<String>,
    /// 来自纠错后「按已有词切分」DP 的候选。
    phrase_added: std::collections::HashSet<String>,
    /// 该纠错来自物理邻键替换（保留原词频）。
    is_near: std::collections::HashMap<String, bool>,
    /// 来自反序双字母归位修正（mistake_input 时无条件提升）。
    mistake_keys: std::collections::HashSet<String>,
    /// 修正串长度（tail_suspicious 时的完整性门槛）。
    lens: std::collections::HashMap<String, usize>,
    /// 是否命中过「整词级」结果：有整词级结果时组合候选不得抢到精确层。
    word_found: bool,
    /// 整词级结果消费的音节数（取最大值）。只消费了输入一部分的整词（`tamennlaile`
    /// 的「他们」只吃 2/4 音节）不该挡掉吃满全部音节的组合候选（「他们来了」）。
    word_found_segs: usize,
    /// 反序归位修正后的首个音节（只有词组候选时补首音节单字）。
    mistake_syllable: String,
    /// 归位修正在 fixes 里的条目数。
    cluster_fix_count: usize,
    /// 已做的纠错分词 DP 次数。
    phrase_queries: usize,
}

/// 候选池 key：词 + \u0000 + 音节串（Go userKey/add 的 key 口径）。
fn pool_key(word: &str, syllables: &str) -> String {
    format!("{}\u{0}{}", word, syllables)
}

/// 候选池（Go composeState.items + seen 的 Rust 版）：保插入序 + 按
/// 「词\u0000音节串」去重合并。插入序是稳定排序的次键（同层同分候选的
/// 先后），必须保留——HashMap 遍历序会破坏确定性。
#[derive(Default)]
struct Pool {
    map: std::collections::HashMap<String, (Candidate, i32, i32)>,
    order: Vec<String>,
    /// 候选 key → 最佳召回通道标签（优先级：Exact > Initials > Continuation > Prefix > Backoff > Composition > SingleBackfill）。
    tags: std::collections::HashMap<String, RecallTag>,
    traditional: bool,
}

impl Pool {
    fn new(traditional: bool) -> Self {
        Self {
            traditional,
            ..Default::default()
        }
    }

    fn is_empty(&self) -> bool {
        self.map.is_empty()
    }

    fn display_text(&self, word: &str) -> String {
        if self.traditional {
            to_traditional(word)
        } else {
            word.to_string()
        }
    }

    /// 统一用**最终展示文本 + 音节**作为池 key：繁简转换后同形的词条（含用户词库在
    /// 繁体模式下学到的繁体词与主词典转繁后的简体词）合并去重；也保证
    /// `pool.snapshot()` 里用 `cand.text` 回查 `pool.map` / `TypoState` 恒一致。
    fn key_for(&self, word: &str, syllables: &str) -> (String, String) {
        let display = self.display_text(word);
        let key = pool_key(&display, syllables);
        (display, key)
    }

    /// 插入或合并候选（Go composeState.add 的合并规则）：更高分覆盖 Score/
    /// FromUser；FromUser 只升不降；rank 只降不升；typo_fix 只升不降。返回池 key。
    fn add(
        &mut self,
        word: &str,
        syllables: String,
        score: i32,
        from_user: bool,
        rank: i32,
        typo_fix: bool,
    ) -> String {
        let tag = Self::infer_tag(rank, typo_fix);
        self.add_tagged(
            word, syllables, score, from_user, rank, typo_fix, false, tag,
        )
    }

    fn infer_tag(rank: i32, typo_fix: bool) -> RecallTag {
        if typo_fix {
            return RecallTag::Typo;
        }
        match rank {
            RANK_EXACT => RecallTag::Exact,
            RANK_INITIAL_EXACT => RecallTag::Initials,
            RANK_CONTINUATION => RecallTag::Continuation,
            RANK_CONTINUATION_LEAD => RecallTag::ContinuationLead,
            RANK_PREFIX | RANK_INITIAL_PREFIX => RecallTag::Prefix,
            RANK_COMPOSITION => RecallTag::Composition,
            r if r >= RANK_SINGLE_BACKFILL => RecallTag::SingleBackfill,
            r if r >= RANK_BACKOFF => RecallTag::Backoff,
            _ => RecallTag::Exact,
        }
    }

    #[allow(clippy::too_many_arguments)]
    fn add_tagged(
        &mut self,
        word: &str,
        syllables: String,
        score: i32,
        from_user: bool,
        rank: i32,
        typo_fix: bool,
        fuzzy_only: bool,
        tag: RecallTag,
    ) -> String {
        let (display_text, key) = self.key_for(word, &syllables);
        if let Some(slot) = self.map.get_mut(&key) {
            if score > slot.1 {
                slot.1 = score;
                slot.0.from_user = from_user;
            } else if from_user {
                slot.0.from_user = true;
            }
            if rank < slot.2 {
                slot.2 = rank;
            }
            if typo_fix {
                slot.0.typo_fix = true;
            }
            if !fuzzy_only {
                slot.0.fuzzy_only = false;
            }
            // 更新更可信的召回通道标签：Typo < 非Typo
            let prev_tag = self.tags.get(&key).copied().unwrap_or(tag);
            // 通道优先级（只让更完整覆盖输入的通道覆盖弱通道）：原串整词 > 纠错 > 回退碎片。
            // 回退（少切了一段输入）绝不把纯纠错候选洗成原串词；但 Typo 的 rank 可能已被
            // promote_typo_corrections 提升到 RANK_EXACT，靠这里的 tag 而非 rank 判断。
            let prio = |t: RecallTag| match t {
                RecallTag::Exact => 0,
                RecallTag::Initials => 1,
                RecallTag::Continuation | RecallTag::ContinuationLead => 2,
                RecallTag::Prefix => 3,
                RecallTag::Typo => 4,
                RecallTag::Backoff => 5,
                RecallTag::Composition => 6,
                RecallTag::SingleBackfill => 7,
            };
            // 模糊音变体召回不提升常规通道标签（保留精确原串标签）。
            if !fuzzy_only && prio(tag) < prio(prev_tag) {
                self.tags.insert(key.clone(), tag);
            }
            return key;
        }
        self.order.push(key.clone());
        self.tags.insert(key.clone(), tag);
        self.map.insert(
            key.clone(),
            (
                Candidate {
                    text: display_text,
                    syllables,
                    score: 0,
                    from_user,
                    typo_fix,
                    fuzzy_only,
                    tag,
                },
                score,
                rank,
            ),
        );
        key
    }

    fn tags_snapshot(&self) -> std::collections::HashMap<String, RecallTag> {
        self.tags.clone()
    }

    /// 按插入序取出（排序前的稳定基准）。
    fn into_ordered_vec(self) -> Vec<(Candidate, i32, i32)> {
        let mut out = Vec::with_capacity(self.order.len());
        for key in &self.order {
            if let Some(v) = self.map.get(key) {
                out.push(v.clone());
            }
        }
        out
    }

    /// 按插入序的只读快照（判定用）。
    fn snapshot(&self) -> Vec<(Candidate, i32, i32)> {
        self.order
            .iter()
            .filter_map(|k| self.map.get(k).cloned())
            .collect()
    }

    fn retain<F: Fn(&Candidate, i32, i32) -> bool>(&mut self, f: F) {
        self.order.retain(|k| {
            self.map
                .get(k)
                .map(|(c, s, r)| f(c, *s, *r))
                .unwrap_or(false)
        });
        self.map.retain(|_, (c, s, r)| f(c, *s, *r));
    }

    /// 按 key 设置 rank（阶段提升用）。
    fn set_rank(&mut self, key: &str, rank: i32) {
        if let Some(slot) = self.map.get_mut(key) {
            slot.2 = rank;
        }
    }

    /// 候选的音节串（纠错提升配额按修正串分组用）。
    fn syllables_of(&self, key: &str) -> String {
        self.map
            .get(key)
            .map(|(c, _, _)| c.syllables.clone())
            .unwrap_or_default()
    }
}

/// 「折叠 = 边界修正 + 词频判据」：原串含 XX 连写、能干净切分；折叠一个 X 后的串
/// 也能干净切分，且**重复字母的位置恰好是折叠后切分的音节边界**（qinnai → qin|ai，
/// 用户漏打的是分隔符而非多敲）；同时折叠后整词词频 ≥ 原整词词频 × 2（原串不是词
/// 时 orig=0）。词频判据是防误伤的关键：diannao（电脑 81）、yinggai（应该 71）、
/// xianggang（香港 70）这类真实词的拼音天然含 XX 连写，折叠后要么不是词、要么
/// 词频远低于原词，不会被翻转。
fn collapse_hits_word_boundary(
    dict: &Dictionary,
    raw: &str,
    collapsed: &str,
    budget: &mut SearchBudget,
) -> bool {
    let Some(p) = raw.as_bytes().windows(2).position(|w| w[0] == w[1]) else {
        return false;
    };
    let pats = crate::syllable::tokenize_pinyin_budgeted(raw, budget);
    if !crate::syllable::has_clean_full_split(&pats) {
        return false;
    }
    let fold_pats = crate::syllable::tokenize_pinyin_budgeted(collapsed, budget);
    if !crate::syllable::has_clean_full_split(&fold_pats) {
        return false;
    }
    // 重复字母对 (p, p+1)：折叠保留 p、删 p+1，所以 p+1 应恰好是折叠后某音节的末尾。
    let mut end = 0usize;
    for t in &fold_pats[0] {
        end += t.text.len();
        if end == p + 1 {
            let orig = whole_word_freq(dict, raw, budget);
            let fold = whole_word_freq(dict, collapsed, budget);
            return fold > 0 && fold >= orig.saturating_mul(2);
        }
    }
    false
}

/// 整串作为「整词」在词库里的词频（全部音节精确匹配的首条）。
fn whole_word_freq(dict: &Dictionary, s: &str, budget: &mut SearchBudget) -> u32 {
    let pats = crate::syllable::tokenize_pinyin_budgeted(s, budget);
    let Some(p) = pats.first() else {
        return 0;
    };
    let refs: Vec<&str> = p.iter().map(|t| t.text.as_str()).collect();
    dict.exact_words_budgeted(&refs, budget)
        .first()
        .map(|e| e.freq)
        .unwrap_or(0)
}

/// 错拼修正的阶段一（Go addTypoCorrections）：生成修正串 → 查词库 → 以最低
/// 层 rankTypoFix 加入候选池并打 typo_fix 标记；对可组合的修正做分词 DP。
/// 只有输入形态被判定为可疑（typo/mid/tail）时才执行。
#[allow(clippy::too_many_arguments)]
/// 单条切分路径的模糊变体笛卡尔积（Go expandTokenVariants）：完整音节按
/// fuzzyVariants 展开、碎片原样保留，首条必为原路径，封顶 maxFuzzyPaths=8。
fn expand_token_variants(tokens: &[Token], fuzzy: bool) -> Vec<Vec<Token>> {
    const MAX_FUZZY_PATHS: usize = 8;
    if !fuzzy || tokens.is_empty() {
        return vec![tokens.to_vec()];
    }
    let sets: Vec<Vec<Token>> = tokens
        .iter()
        .map(|tok| {
            if tok.is_exact {
                crate::fuzzy::fuzzy_syllable_variants(&tok.text)
                    .into_iter()
                    .map(|fz| Token {
                        text: fz,
                        is_exact: true,
                    })
                    .collect()
            } else {
                vec![tok.clone()]
            }
        })
        .collect();
    let mut out: Vec<Vec<Token>> = Vec::new();
    let mut cur: Vec<Token> = Vec::new();
    fn build(
        i: usize,
        sets: &[Vec<Token>],
        cur: &mut Vec<Token>,
        out: &mut Vec<Vec<Token>>,
        max: usize,
    ) {
        if out.len() >= max {
            return;
        }
        if i == sets.len() {
            out.push(cur.clone());
            return;
        }
        for v in &sets[i] {
            cur.push(v.clone());
            build(i + 1, sets, cur, out, max);
            cur.pop();
        }
    }
    build(0, &sets, &mut cur, &mut out, MAX_FUZZY_PATHS);
    out
}

/// 单次 `compose()` 生命周期内复用的用户词库查询与评分缓存：
/// 同一把 RwLock 读锁 + 单次时间戳 + Bigram 键缓冲复用 + 词分结果缓存，
/// 同时对 `(tokens, limit)` 相同的用户库查询去重。
struct ComposeUserCache<'a> {
    ctx: Option<crate::userdict::UserQueryCtx<'a>>,
    prev: Option<&'a str>,
    bigram_buf: String,
    scores: std::collections::HashMap<String, (i32, bool)>,
    tokens_cache: std::collections::HashMap<String, usize>,
    tokens_results: Vec<(
        Vec<crate::userdict::TokenHit>,
        Vec<crate::userdict::TokenHit>,
    )>,
    exact_cache: std::collections::HashMap<String, usize>,
    exact_results: Vec<Vec<crate::userdict::TokenHit>>,
    key_buf: String,
}

impl<'a> ComposeUserCache<'a> {
    fn new(user: Option<&'a UserDict>, prev: Option<&'a str>) -> Self {
        Self {
            ctx: user.map(|u| u.query_ctx()),
            prev,
            bigram_buf: String::new(),
            scores: std::collections::HashMap::new(),
            tokens_cache: std::collections::HashMap::new(),
            tokens_results: Vec::new(),
            exact_cache: std::collections::HashMap::new(),
            exact_results: Vec::new(),
            key_buf: String::new(),
        }
    }

    fn score(&mut self, word: &str) -> (i32, bool) {
        let Some(ref ctx) = self.ctx else {
            return (0, false);
        };
        if let Some(&cached) = self.scores.get(word) {
            return cached;
        }
        let (b, f) = ctx.score_with_buf(word, self.prev, &mut self.bigram_buf);
        let res = (b as i32, f);
        self.scores.insert(word.to_string(), res);
        res
    }

    fn fill_token_key(&mut self, tokens: &[(&str, bool)], limit: usize) {
        use std::fmt::Write;
        self.key_buf.clear();
        let _ = write!(self.key_buf, "{limit}");
        for &(tok, exact) in tokens {
            self.key_buf.push('\u{0}');
            self.key_buf.push_str(tok);
            self.key_buf.push(if exact { '1' } else { '0' });
        }
    }

    fn query_tokens(
        &mut self,
        tokens: &[(&str, bool)],
        limit: usize,
        budget: &mut SearchBudget,
    ) -> &(
        Vec<crate::userdict::TokenHit>,
        Vec<crate::userdict::TokenHit>,
    ) {
        self.fill_token_key(tokens, limit);
        if let Some(&idx) = self.tokens_cache.get(self.key_buf.as_str()) {
            return &self.tokens_results[idx];
        }
        let res = self
            .ctx
            .as_ref()
            .expect("query_tokens requires active user ctx")
            .query_tokens_budgeted(tokens, limit, budget);
        let idx = self.tokens_results.len();
        self.tokens_results.push(res);
        self.tokens_cache.insert(self.key_buf.clone(), idx);
        &self.tokens_results[idx]
    }

    fn query_tokens_exact(
        &mut self,
        tokens: &[(&str, bool)],
        limit: usize,
        budget: &mut SearchBudget,
    ) -> &[crate::userdict::TokenHit] {
        self.fill_token_key(tokens, limit);
        if let Some(&idx) = self.exact_cache.get(self.key_buf.as_str()) {
            return &self.exact_results[idx];
        }
        let res = self
            .ctx
            .as_ref()
            .expect("query_tokens_exact requires active user ctx")
            .query_tokens_exact_budgeted(tokens, limit, budget);
        let idx = self.exact_results.len();
        self.exact_results.push(res);
        self.exact_cache.insert(self.key_buf.clone(), idx);
        &self.exact_results[idx]
    }
}

fn fill_dict_key(buf: &mut String, tokens: &[&str], limit: usize) {
    use std::fmt::Write;
    buf.clear();
    let _ = write!(buf, "{limit}");
    for tok in tokens {
        buf.push('\u{0}');
        buf.push_str(tok);
    }
}

fn syllable_letters_len(syllables: &str) -> usize {
    syllables.chars().filter(|c| *c != '\'').count()
}

fn compute_collapse_fix(
    dict: &Dictionary,
    input: &str,
    shape: &ComposeShape,
    budget: &mut SearchBudget,
) -> Option<String> {
    if shape.typo_suspicious || shape.mid_suspicious || shape.tail_suspicious {
        return None;
    }
    let bare = input.replace('\'', "");
    crate::syllable::collapse_repeated(&bare).filter(|collapsed| {
        let pats = crate::syllable::tokenize_pinyin_budgeted(&bare, budget);
        let vowel_case = crate::syllable::has_isolated_vowel_syllable(&pats)
            && crate::syllable::has_clean_syllable_split(collapsed);
        let boundary_case = collapse_hits_word_boundary(dict, &bare, collapsed, budget);
        vowel_case || boundary_case
    })
}

fn add_typo_corrections(
    dict: &Dictionary,
    user_cache: &mut ComposeUserCache<'_>,
    input: &str,
    shape: &ComposeShape,
    collapse_fix: Option<&str>,
    pool: &mut Pool,
    typo: &mut TypoState,
    budget: &mut SearchBudget,
) {
    const TYPO_MAX_CORRECTIONS: usize = 32;
    const TYPO_MAX_QUERIES: usize = 32;
    const NON_ADJACENT_TYPO_PENALTY: i32 = 15;
    const TYPO_MAX_PHRASE_QUERIES: usize = 16;

    let tail_suspicious = shape.tail_suspicious;
    // 「能干净切分但含重复字母」的连击手误，两种窄口（都只补一条连击折叠修正，走
    // 同一纠错管线固定第 3 位，不放开通用编辑——干净切分的正常输入不受影响）：
    //  ① 孤立元音：xiaaban → xia|a|ban，常规候选把 啊/而/哦 拼进首选（下啊办）；
    //  ② 边界修正 + 词频判据：qinnai（亲爱 漏打分隔符）被切成 qin|nai，折叠后的
    //     qinai 恰好以重复字母为音节边界（qin|ai）。单靠形态无法与 diannao（电脑）、
    //     yinggai（应该）这类天然含 XX 连写的真实词区分，必须加词频判据：折叠后整词
    //     词频 ≥ 原整词词频 × 2（原串不是词时 orig=0，任何折叠成词都满足）。实测
    //     高频真实词零误翻转（中国 81→0、应该 71→0、相关 66→39 不到 2 倍）。
    if shape.typo_suspicious || shape.mid_suspicious || tail_suspicious || collapse_fix.is_some() {
        // 含「反序双字母」时只使用最高置信度的归位修正；归位之外仍保留通用
        // 纠错作为兜底（单字候选来自这里），归位候选会无条件提升到精确层。
        //
        // 显式分隔符不参与编辑：生成器在含 `'` 的串上做互换/删除/插入，产物仍带
        // `'`，而 has_clean_syllable_split 在 `'` 上直接 break → 修正串全被判否，
        // 「分隔符 + 手误」（ni'hap）此前零纠错候选。改成按去分隔符的串生成，下文
        // tail 完整性比较也用同一口径。
        //
        // 只在「除末位之外没有孤立声母碎片」时去分隔符：`dao'f'e`（正在打 dao'feng）
        // 与 `ni'hap` 结构相同，但前者中段还有一个单字母碎片，属正常逐字输入——去
        // 分隔符后 daofe 的邻键替换会造出 道德/倒戈/导热 这类整词并顶掉真正的前缀
        // 候选（刀锋）。中段有碎片时保持原行为（不生成纠错），由前缀匹配接管。
        let bare_input = input.replace('\'', "");
        let input = if shape.mid_suspicious { input } else { bare_input.as_str() };
        let mistake_only = shape.mistake_input;
        let mut fixes: Vec<TypoCorrection> = Vec::new();
        if let Some(collapsed) = collapse_fix {
            // 只做连击折叠这一种修正：它是最高置信度的手误形态（重复字母在
            // 拼音里不存在），不混入通用编辑以免干净切分的正常输入被搅动。
            fixes.push(TypoCorrection {
                text: collapsed.to_string(),
                is_near: true,
            });
        } else if mistake_only {
            let cluster_fixes = crate::syllable::common_mistake_fixes(input);
            typo.cluster_fix_count = cluster_fixes.len();
            for f in cluster_fixes {
                fixes.push(TypoCorrection {
                    text: f,
                    is_near: true,
                });
            }
            fixes.extend(crate::syllable::typo_corrections(
                input,
                TYPO_MAX_CORRECTIONS,
            ));
        }
        if fixes.is_empty() {
            fixes = crate::syllable::typo_corrections(input, TYPO_MAX_CORRECTIONS);
        }
        if mistake_only {
            if let Some(first) = fixes.first() {
                let pats = crate::syllable::tokenize_pinyin_budgeted(&first.text, budget);
                if let Some(t0) = pats.first().and_then(|p| p.first()) {
                    typo.mistake_syllable = t0.text.clone();
                }
            }
        }
        // 只查询靠前的若干条：生成很便宜，每条一次的 Trie 查询才是主要成本。
        if fixes.len() > TYPO_MAX_QUERIES {
            fixes.truncate(TYPO_MAX_QUERIES);
        }

        for (fix_idx, fix) in fixes.iter().enumerate() {
            let is_cluster_fix = mistake_only && fix_idx < typo.cluster_fix_count;
            let patterns = crate::syllable::tokenize_pinyin_budgeted(&fix.text, budget);
            let Some(qp) = patterns.first() else { continue };
            if qp.is_empty() {
                continue;
            }
            let penalty = if fix.is_near {
                0
            } else {
                NON_ADJACENT_TYPO_PENALTY
            };

            let syll_refs: Vec<&str> = qp.iter().map(|t| t.text.as_str()).collect();
            let exacts: Vec<(String, Vec<String>, u32)> = dict
                .exact_words_budgeted(&syll_refs, budget)
                .iter()
                .take(8)
                .map(|e| (e.word.clone(), e.syllables.clone(), e.freq))
                .collect();
            for (word, syllables_vec, freq) in exacts {
                let syllables = syllables_vec.join("'");
                let (_, key) = pool.key_for(&word, &syllables);
                if typo.added.contains(&key) {
                    continue;
                }
                typo.added.insert(key.clone());
                typo.is_near.insert(key.clone(), fix.is_near);
                typo.lens.insert(key.clone(), fix.text.len());
                let mut boost = 0i32;
                if user_cache.ctx.is_some() && !mistake_only && !shape.mistake_input {
                    let (b, _) = user_cache.score(&word);
                    boost = b;
                }
                let mut score = freq as i32 + boost - penalty;
                if score < 1 {
                    score = 1;
                }
                pool.add(&word, syllables, score, boost > 0, RANK_TYPO_FIX, true);
                if is_cluster_fix {
                    typo.mistake_keys.insert(key);
                }
                typo.word_found = true;
                typo.word_found_segs = typo.word_found_segs.max(qp.len());
            }

            // 用户词库：自学习词与主词典同层参与纠错召回（Go 同口径：仅在非
            // mistake-only 且非反序输入时；用户词条本身即用户分，不再加 Score）。
            if user_cache.ctx.is_some() && !mistake_only && !shape.mistake_input {
                let qp_pairs: Vec<(&str, bool)> =
                    qp.iter().map(|t| (t.text.as_str(), t.is_exact)).collect();
                for hit in user_cache.query_tokens_exact(&qp_pairs, 4, budget) {
                    let syllables = hit.syllables.join("'");
                    let (_, key) = pool.key_for(&hit.word, &syllables);
                    if typo.added.contains(&key) {
                        continue;
                    }
                    typo.added.insert(key.clone());
                    typo.is_near.insert(key.clone(), fix.is_near);
                    typo.lens.insert(key.clone(), fix.text.len());
                    let mut score = hit.freq - penalty;
                    if score < 1 {
                        score = 1;
                    }
                    pool.add(&hit.word, syllables, score, true, RANK_TYPO_FIX, true);
                    if is_cluster_fix {
                        typo.mistake_keys.insert(key);
                    }
                    typo.word_found = true;
                    typo.word_found_segs = typo.word_found_segs.max(qp.len());
                }
            }

            // 纠错后的「按已有词切分」DP：修正串在词库里没有单条整词时
            // （changshuru 没有「长输入」词条，但「长」+「输入」都存在），
            // 把修正后的音节切成已有词序列给出词组候选。只有没有任何整词级
            // 纠错命中时才提升到精确层（见 promote_typo_compositions）。
            // tail_suspicious（合法混拼的末位声母）不生成；替换/插入类修正
            // 也不生成（单词语义已能覆盖，组合只会带来噪声）。
            if let Some(phrase_bonus) = typo_fix_phrase_bonus(input, &fix.text) {
                if !tail_suspicious && typo.phrase_queries < TYPO_MAX_PHRASE_QUERIES {
                    typo.phrase_queries += 1;
                    for e in
                        crate::typo::composed_phrase_entries_budgeted(dict, qp, 6, false, budget)
                    {
                        let syllables = e.syllables.join("'");
                        let (_, key) = pool.key_for(&e.word, &syllables);
                        if typo.added.contains(&key) {
                            continue;
                        }
                        typo.added.insert(key.clone());
                        typo.phrase_added.insert(key.clone());
                        typo.is_near.insert(key.clone(), fix.is_near);
                        typo.lens.insert(key.clone(), fix.text.len());
                        let mut score = e.freq - penalty + phrase_bonus;
                        if score < 1 {
                            score = 1;
                        }
                        pool.add(&e.word, syllables, score, false, RANK_TYPO_FIX, true);
                    }
                }
            }
        }
    }

    // 反序归位输入如果只有词组候选（chagnshuru → 常输入/长输入），补上修正后
    // 首音节的单字候选，保证「单字始终保留」、用户仍可逐字选择。
    if shape.mistake_input && !typo.mistake_syllable.is_empty() {
        let has_single = pool
            .snapshot()
            .iter()
            .any(|(c, _, _)| c.text.chars().count() == 1);
        if !has_single {
            let syll = typo.mistake_syllable.clone();
            let refs = [syll.as_str()];
            let singles: Vec<(String, Vec<String>, u32)> = dict
                .exact_words_budgeted(&refs, budget)
                .iter()
                .take(8)
                .map(|e| (e.word.clone(), e.syllables.clone(), e.freq))
                .collect();
            for (word, syllables_vec, freq) in singles {
                let syllables = syllables_vec.join("'");
                let (_, key) = pool.key_for(&word, &syllables);
                if typo.added.contains(&key) {
                    continue;
                }
                typo.added.insert(key.clone());
                typo.is_near.insert(key.clone(), true);
                typo.lens.insert(key.clone(), input.len());
                pool.add(&word, syllables, freq as i32, false, RANK_TYPO_FIX, true);
            }
        }
    }
}

/// 判断某个修正串是否允许做「分词 DP」组合，并返回修正类型的置信度加权。
/// 只允许两类修正：相邻互换（+50）与删除/粘键折叠（长度变少，+30）。
fn typo_fix_phrase_bonus(src: &str, fixed: &str) -> Option<i32> {
    if fixed.is_empty() || src.is_empty() || fixed == src {
        return None;
    }
    if fixed.len() < src.len() {
        // 连击折叠（删字符）是**最强**的单点编辑信号：拼音里不存在连续的相同字母，
        // 修复结果几乎无歧义。它比「替换/互换」高 20 分——`tamennlaile` 下折叠串
        // `tamenlaile` 的「他们来了」(231) 要压过替换串 `tamennalile` 的
        // 「他们那离了」(252)，靠同级 +50 拉不开，+70 刚好（+80 会过头：
        // `chagnshuru` 的误删串 `chanshuru` 会把「长输入」挤出首页）。
        return Some(70);
    }
    if fixed.len() != src.len() {
        return None; // 插入：交给单词语义
    }
    let sb = src.as_bytes();
    let fb = fixed.as_bytes();
    let mut diff = 0;
    let mut first: i32 = -1;
    for i in 0..sb.len() {
        if sb[i] != fb[i] {
            diff += 1;
            if first < 0 {
                first = i as i32;
            }
        }
    }
    if diff != 2 || first < 0 || first as usize + 1 >= sb.len() {
        return None;
    }
    let f = first as usize;
    if sb[f] == fb[f + 1] && sb[f + 1] == fb[f] {
        return Some(50);
    }
    None
}

/// 错拼修正的阶段二（Go promoteTypoCompositions）：只有该输入没有任何
/// 「整词级」纠错命中时，才把纠错组合 DP 候选提升到精确层。
fn promote_typo_compositions(pool: &mut Pool, typo: &TypoState) {
    const TYPO_PHRASE_PROMOTE_MAX: usize = 8;
    if typo.phrase_added.is_empty() {
        return;
    }
    let mut entries: Vec<(String, i32)> = Vec::new();
    for (cand, score, _) in pool.snapshot() {
        if !cand.typo_fix {
            continue;
        }
        let key = pool_key(&cand.text, &cand.syllables);
        if !typo.phrase_added.contains(&key) {
            continue;
        }
        // 整词命中的消费层级是硬门槛：**只消费了输入一部分**的整词（tamennlaile
        // 的「他们」= 2/4 音节）不能挡掉吃满全部音节的组合（「他们来了」）；
        // 反过来，整词已吃满全部音节时（nihaox 的「你好」），同批拼接产物就是
        // 噪声，继续丢弃。
        if typo.word_found {
            let segs = cand.syllables.split('\'').count();
            if segs <= typo.word_found_segs {
                continue;
            }
        }
        entries.push((key, score));
    }
    entries.sort_by(|a, b| b.1.cmp(&a.1));
    entries.truncate(TYPO_PHRASE_PROMOTE_MAX);
    for (key, _) in entries {
        pool.set_rank(&key, RANK_EXACT);
    }
}

/// 已有整词级纠错命中时，丢弃错拼修正的**组合候选**。
///
/// 组合候选（`phrase_added`）的设计意图是「修正串在词库里没有单条整词、但能切成
/// 已有词序列」（`changshuru` → 长+输入）。一旦本次输入已经命中整词级纠错
///（`word_found`，如 `nihaox` → 修正为 `nihao` 命中「你好」），同一串的拼合产物
/// 就只是把已命中的词拆成两段的噪声：`nihaox` 首页出现「你号/你毫/你薅」、
/// `womend`（打「我们的」的必经中间态）首页 6 条里 4 条是「我门/握们/我闷/沃们」、
/// `yiyii` 甚至 6 条全是拼合噪声。固定口径扫描（291 个常用词 × 26 尾字母 = 7566
/// 形态）里 50.7% 的形态首页含这类噪声——「完整前缀 + 末音音节首字母」是每个多音
/// 节输入的必经帧，不是罕见手误。整词命中已给出用户真正想打的词，拼合候选只剩
/// 干扰，故整词命中时整批丢弃（不提升、不保留到回退层）。
fn drop_typo_compositions_when_word_found(pool: &mut Pool, typo: &TypoState) {
    if !typo.word_found || typo.phrase_added.is_empty() {
        return;
    }
    pool.retain(|cand, _, _| {
        let key = pool_key(&cand.text, &cand.syllables);
        !typo.phrase_added.contains(&key)
    });
}

/// 错拼修正的阶段三（Go promoteTypoCorrections）：排序前按词典事实把高置信度
/// 纠错提升到精确层，并取消「常规路径也能命中」的候选的 typo_fix 标记。
fn promote_typo_corrections(pool: &mut Pool, typo: &TypoState, shape: &ComposeShape, input: &str) {
    const TYPO_PROMOTE_RATIO: i32 = 2;
    if typo.added.is_empty() {
        return;
    }
    // tail 完整性比较用去分隔符的输入：typo.lens 是修正串（已去分隔符）的长度，
    // 含 `'` 的原串会让合法的插入修正被误判为「不完整」而不提升。
    let bare_input_len = input.replace('\'', "").len();
    // 只有**纯错拼来源**的候选才保留整串消费标记：常规切分路径也命中的候选
    // 说明输入本身就能按音节消费到该词，渐进上屏必须保持既有语义。
    // rank 在常规路径命中去重时会降到 < rankTypoFix（add 只降不升），所以
    // 「rank 仍是 rankTypoFix」= 只有错拼路径找到过它。
    let mut clear_keys: Vec<String> = Vec::new();
    for (cand, _, rank) in pool.snapshot() {
        if !cand.typo_fix || rank == RANK_TYPO_FIX {
            continue;
        }
        let key = pool_key(&cand.text, &cand.syllables);
        if typo.phrase_added.contains(&key) {
            continue; // 组合 DP 候选的整串消费语义必须保留
        }
        clear_keys.push(key);
    }
    for key in clear_keys {
        if let Some(slot) = pool.map.get_mut(&key) {
            slot.0.typo_fix = false;
        }
    }

    let snapshot = pool.snapshot();
    let mut best_typo_freq: i32 = 0;
    for (cand, score, _) in &snapshot {
        let key = pool_key(&cand.text, &cand.syllables);
        if typo.phrase_added.contains(&key) {
            continue;
        }
        if shape.mistake_input && !typo.mistake_keys.contains(&key) {
            continue;
        }
        if typo.added.contains(&key)
            && *typo.is_near.get(&key).unwrap_or(&false)
            && (!shape.tail_suspicious || *typo.lens.get(&key).unwrap_or(&0) >= bare_input_len)
            && *score > best_typo_freq
        {
            best_typo_freq = *score;
        }
    }

    // 「常规候选有多强」只能采信单词级精确匹配，必须排除一切拼接产物：
    // 只认 rankExact / rankInitialExact 两级（直接命中词典词条）。
    let mut best_regular_freq: i32 = 0;
    let mut has_regular_word = false;
    for (cand, score, rank) in &snapshot {
        let key = pool_key(&cand.text, &cand.syllables);
        if typo.added.contains(&key) {
            continue;
        }
        if *rank != RANK_EXACT && *rank != RANK_INITIAL_EXACT {
            continue;
        }
        // transpose 触发的手误场景：只有「音节数 == 输入段数」的全消耗精确词
        // 才算常规候选（中间夹声母的组合产物与单字碎片都是强行切分的产物）。
        if (shape.typo_suspicious || shape.mid_suspicious || shape.tail_suspicious)
            && shape.input_segs > 0
            && (cand.syllables.matches('\'').count() as i32 + 1) != shape.input_segs
        {
            continue;
        }
        has_regular_word = true;
        if *score > best_regular_freq {
            best_regular_freq = *score;
        }
    }

    if best_typo_freq > 0
        && (shape.mistake_input
            || !has_regular_word
            || best_typo_freq >= TYPO_PROMOTE_RATIO * best_regular_freq)
    {
        // 收集待提升的纠错候选（带分数：提升后同层按分数排序，必须按真实强弱取舍）。
        let mut promote_keys: Vec<(String, i32)> = Vec::new();
        for (cand, score, _) in &snapshot {
            let key = pool_key(&cand.text, &cand.syllables);
            if typo.phrase_added.contains(&key) {
                continue; // 组合候选只由阶段二提升
            }
            if shape.mistake_input && !typo.mistake_keys.contains(&key) {
                continue; // 反序归位输入只提升归位修正
            }
            if typo.added.contains(&key)
                && *typo.is_near.get(&key).unwrap_or(&false)
                && (!shape.tail_suspicious || *typo.lens.get(&key).unwrap_or(&0) >= bare_input_len)
            {
                promote_keys.push((key, *score));
            }
        }
        // 提升数量封顶（与组合候选的 TYPO_PHRASE_PROMOTE_MAX=8 对齐）：每个修正串
        // 最多取 8 个同音词，几十个修正串可累积上百条 typo_fix；一旦没有任何常规
        // 精确词，它们会全部升到 RANK_EXACT、被 place_typo_fixed_position 整块插到
        // 第 3 位之后，把续接/前缀/单字挤到后面。
        //
        // 先按分数降序、再按「每修正串取首个」分配名额：同一修正串的同音词入池时相邻，
        // 若按池内插入序直接取前 8 条，等于只提升第一个修正串的 8 个同音词，第二个修正
        // 串的最佳候选（doa 的「大」，来自 da 删 o）会被截在门外；而按池内序又会因为
        // 「我们的」排在「我们」之前把更常用的后者挤掉（womd 的首选回归）。按分数排序
        // 两个问题一起解决：强候选先占名额，同串同音词只保首个。
        promote_keys.sort_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(&b.0)));
        let promote_limit = 8usize;
        let mut promoted = 0usize;
        let mut rest: Vec<String> = Vec::new();
        let mut seen_fix: std::collections::HashSet<String> = std::collections::HashSet::new();
        for (key, _) in promote_keys {
            if seen_fix.insert(pool.syllables_of(&key)) {
                pool.set_rank(&key, RANK_EXACT);
                promoted += 1;
                if promoted >= promote_limit {
                    break;
                }
            } else {
                rest.push(key);
            }
        }
        for key in rest {
            if promoted >= promote_limit {
                break;
            }
            pool.set_rank(&key, RANK_EXACT);
            promoted += 1;
        }
    }
}

/// 正常输入的「已有词组合」候选（Go addCompositionCandidates）：
/// 正确拼写的多音节输入如果整串在词库里没有单条词条、但能切成已有词的序列
/// （changshuru → 长+输入、tuzhong → 图+中），也作为候选给出。约束：只允许
/// 词典中真实存在的词段（不造词）；放在 RANK_COMPOSITION 层（真实词条与逐级
/// 回退之后），不会挤掉正常首选；最多 4 条。
fn add_composition_candidates(
    dict: &Dictionary,
    user_cache: &mut ComposeUserCache<'_>,
    shape: &ComposeShape,
    patterns: &[Vec<Token>],
    pool: &mut Pool,
    budget: &mut SearchBudget,
) {
    if shape.typo_suspicious || shape.mid_suspicious || shape.tail_suspicious || patterns.is_empty()
    {
        return;
    }
    let clean = &patterns[0];
    if clean.len() < 2 || clean.iter().any(|t| !t.is_exact) {
        return;
    }
    for e in crate::typo::composed_phrase_entries_budgeted(dict, clean, 4, true, budget) {
        let (boost, from_user) = user_cache.score(&e.word);
        pool.add(
            &e.word,
            e.syllables.join("'"),
            e.freq + boost,
            from_user,
            RANK_COMPOSITION,
            false,
        );
    }
}

/// 单段输入的单字过滤（Go filterSingleSegment）：单音节全拼（diao/yi/jie）与
/// 单段声母（d/y）不再出任何词语——既不是前缀扩展词，也不是连写恰好等于
/// 输入的全匹配词（xian 的「西安」、jie 的「饥饿」）。词语只能通过显式分段
/// （xi'an/ji'e）或完整多音节输入匹配。
fn filter_single_segment(pool: &mut Pool, patterns: &[Vec<Token>]) {
    let Some(first_pat) = patterns.first() else {
        return;
    };
    if first_pat.len() != 1 {
        return;
    }
    let tok = &first_pat[0];
    // 单字母声母（d/y）才是「单段输入」；sh/ch/zh 是多字母简拼，继续按词候选
    // 处理，不做单字过滤。
    if !tok.is_exact && tok.text.chars().count() != 1 {
        return;
    }
    // 单音节全拼只保留「整个输入就是该音节」的单字；回退/另一切分产生的其他
    // 音节单字（diao 的 di 声母字「第」）也不应混进来。模糊音/别名输入的候选
    // 音节按 canonical + fuzzyVariants 归一后比较。
    let canon = crate::syllable::canonical_syllable(&tok.text).to_string();
    let mut allowed: std::collections::HashSet<String> = std::collections::HashSet::new();
    allowed.insert(canon.clone());
    for v in crate::fuzzy::fuzzy_syllable_variants(&canon) {
        allowed.insert(v);
    }
    let tok_text = tok.text.clone();
    let tok_is_exact = tok.is_exact;
    pool.retain(|cand, _, _| {
        let text = &cand.text;
        if text.chars().count() > 1 {
            return false; // 单段输入的拼音匹配层只允许单字
        }
        let syll = cand.syllables.replace('\'', "");
        if !tok_is_exact {
            // 单字母声母：只保留该声母能匹配的单字（matchSyllable 语义：
            // 前缀匹配 + z/c/s 兼容 zh/ch/sh）。
            let canon_syll = crate::syllable::canonical_syllable(&syll).to_string();
            return canon_syll.starts_with(&tok_text)
                || (tok_text == "z" && canon_syll.starts_with("zh"))
                || (tok_text == "c" && canon_syll.starts_with("ch"))
                || (tok_text == "s" && canon_syll.starts_with("sh"));
        }
        allowed.contains(&syll)
    });
}

/// 分页交织（用户需求：常用词前两页可得；常用词没有时能迅速到单字逐字拼；逐字拼出
/// 的词组学习后下次直接在前两页）。排序后的列表是「词组全部在前、首段同音单字
/// （最多 300 个）全部在后」，逐字挑选要翻过整块词组。这里按页重排为：**首页纯词组**
/// （6 位全给排序最前的候选，含用户学过的单字/回退单字——首页与交织前逐字节一致），
/// **第 2 页起每页词组/单字各半（3+3）**，一方不足由另一方补满；总数与总页数不变。
///
/// 为什么首页不让位（用户心理学 + 3000 词量化）：首页第 4–6 位是「少打一个字母」的
/// 续接词高频位（zhonggu→中国），首页让出 1 位续接词首页命中 96.0%→93.8%、3+3 →
/// 84.5%；首页 6 位全给词组则零损失，且「常用词前两页」= 前 9 个词组（首页 6 +
/// 第 2 页 3），第 2 页起每页都有单字可逐字拼。只在同时存在前后半时启用——单段
/// 输入（全单字）与无兜底的输入保持原序。必须在 `cap_dict_phrases` 之后：词组封顶
/// 按交织前的连续词组计数，`place_typo_fixed_position` 的「第 3 位」也在首页词组块内。
/// 交织双方按排序层划分：前半 = `RANK_SINGLE_BACKFILL` 之前的全部候选（真实词组、
/// 续接/前缀词、回退层单字、组合候选——彼此原有先后不变，所以组合候选不会被提到
/// 首页）；后半 = 兜底单字块。
fn interleave_single_chars(
    sorted: Vec<(Candidate, i32, i32)>,
    page_size: usize,
) -> Vec<(Candidate, i32, i32)> {
    let has_backoff = sorted.iter().any(|(_, _, r)| *r >= RANK_SINGLE_BACKFILL);
    let has_head = sorted.iter().any(|(_, _, r)| *r < RANK_SINGLE_BACKFILL);
    if !has_head || !has_backoff || page_size < 2 {
        return sorted;
    }
    let mut phrases: std::collections::VecDeque<(Candidate, i32, i32)> = Default::default();
    let mut singles: std::collections::VecDeque<(Candidate, i32, i32)> = Default::default();
    for item in sorted {
        if item.2 < RANK_SINGLE_BACKFILL {
            phrases.push_back(item);
        } else {
            singles.push_back(item);
        }
    }
    let half = page_size / 2;
    let mut out = Vec::with_capacity(phrases.len() + singles.len());
    let mut page_no = 0usize;
    while !phrases.is_empty() || !singles.is_empty() {
        // 首页全给前半（常用词零损失）；之后每页各半，一方剩余不足时让出名额给另一方补满。
        let head_quota = if page_no == 0 { page_size } else { half };
        let mut s_quota = singles.len().min(page_size - head_quota);
        let p_quota = phrases.len().min(page_size - s_quota);
        s_quota = singles.len().min(page_size - p_quota);
        out.extend(phrases.drain(..p_quota));
        out.extend(singles.drain(..s_quota));
        page_no += 1;
    }
    out
}

/// 词典多字词组封顶（MAX_DICT_PHRASES = 2 页）：按排好的顺序数过去，超出上限的
/// 非用户多字候选直接丢弃；用户词组与单字不计数、不截断。只数不剔位：逐级回退的
/// 真实词组排在用户学过的单字之后是既有语义（Linux E2E：`n'ce'shi'ci` 下学过的
/// 「你」在前、导入词「测试词」紧随其后必须在首页），不能按「单字之后无词组」剔掉。
fn cap_dict_phrases(sorted: Vec<(Candidate, i32, i32)>) -> Vec<(Candidate, i32, i32)> {
    let mut kept_phrases = 0usize;
    sorted
        .into_iter()
        .filter(|(c, _, _)| {
            // 纠错候选（typo_fix）不占词典词组配额：错拼时最多 8 条纠错组合排在最前，
            // 计入 12 条会把常规词组直接丢弃（而不是后移到下一页）。
            if c.from_user || c.typo_fix || c.text.chars().count() < 2 {
                return true;
            }
            if kept_phrases >= MAX_DICT_PHRASES {
                return false;
            }
            kept_phrases += 1;
            true
        })
        .collect()
}

// 组合候选层（Go rankComposition = rankBackoff+64）：把多音节输入切成「词库里
// 真实存在的词」序列（changshuru → 长+输入）。放在所有真实词条与逐级回退碎片
// 之后，只作为列表末尾的额外选项——组合没有语言模型，不得改变原有候选先后。
pub(crate) const RANK_COMPOSITION: i32 = RANK_BACKOFF + 64;
// 单字收尾（Go rankSingleBackfill = rankComposition+16）：排序上在列表最末（纯单字块），
// 分页时再由 interleave_single_chars 与词组按页平分呈现；
// 单字块之后不得再出现词组。
pub(crate) const RANK_SINGLE_BACKFILL: i32 = RANK_COMPOSITION + 16;

/// 续接候选每多补一个字符的得分折价。Go 数据扫描定型值：30 是唯一同时保住
/// 「全拼完整输入首选率」与「末音节残缺首选率」的点（中国 85−30=55 > 中古 36）。
const CONTINUATION_PENALTY: i32 = 30;

/// 单音节全拼/单段声母/单字兜底的 exact 上限：同音字全量召回（yi 141 等都放得下）。
const SINGLE_SYLLABLE_EXACT_LIMIT: usize = 300;
/// 多段简拼/混拼的词候选上限：放大到 300 会让 zg/dz 候选膨胀到 ~80 页，稀释单字页位。
const INITIALS_EXACT_LIMIT: usize = 120;
/// 用户学习词组（完整消费输入的那部分）的查询上限：**不设上限**——用户明确要求
/// 自己输入过的词组全部展示、数目不限。实际条数受用户词典规模约束（几百条量级），
/// 续接/回退层的用户词仍各用自己的小上限（它们不消费完整输入，属预测而非匹配）。
const USER_PHRASES_UNLIMITED: usize = usize::MAX;
/// 预制（词典）多字词组在候选列表里的封顶 = 2 页。超出部分直接截掉，其后紧接首段
/// 全量单字：用户要的词不在前 2 页时，第 3 页起就能逐字/部分选取拼词，不必翻过
/// 几十页词典词组（实测 shiji 46 条 8 页、zg 140 条 24 页才到单字）；拼出的词经
/// 学习成为用户词组，下次置顶且不计入本上限。单字与用户词组不截断。
const MAX_DICT_PHRASES: usize = 2 * PAGE_SIZE;
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize, Default)]
pub struct Candidate {
    pub text: String,
    pub syllables: String,
    #[serde(default)]
    pub score: i32,
    #[serde(default, skip_serializing_if = "std::ops::Not::not")]
    pub from_user: bool,
    /// 错拼修正标记（Go cand.typoFix）：该候选来自「错拼修正」。内部字段，
    /// 不进 IPC JSON——三端壳按序号选择，不需要也不应感知该字段。服务
    /// SelectPrefix 的整串消费语义与「纠错固定第 3 位」排序契约。
    #[serde(skip, default)]
    pub typo_fix: bool,
    /// 仅模糊音变体召回（未同时被原串非模糊召回）：内部排序标记，不进 IPC JSON。
    #[serde(skip, default)]
    pub(crate) fuzzy_only: bool,
    /// 召回通道标签（内部排序用，不进 IPC JSON）。
    #[serde(skip, default)]
    pub(crate) tag: RecallTag,
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize, Default)]
pub struct Composition {
    pub input: String,
    pub preedit: String,
    pub candidates: Vec<Candidate>,
    pub page: usize,
    pub page_count: usize,
    #[serde(skip_serializing_if = "String::is_empty", default)]
    pub committed: String,
    #[serde(skip_serializing_if = "String::is_empty", default)]
    pub shuangpin: String,
    #[serde(skip_serializing_if = "String::is_empty", default)]
    pub dp_pending: String,
}

pub struct Session {
    dict: Arc<Dictionary>,
    user_dict: Option<Arc<UserDict>>,
    pub fuzzy: bool,
    pub traditional: bool,
    pub shuangpin: Option<ShuangpinScheme>,
    shuangpin_decoder: Option<ShuangpinDecoder>,
    /// 双拼首键（等待第二键成对解码；None = 无）。
    dp_pending: Option<char>,
    /// 双拼退格栈：每次「按键事件」实际追加到输入串的字符数（退格回滚用）。
    dp_lens: Vec<usize>,
    punct_state: PunctState,

    input_raw: String,
    tokens: Vec<Token>,
    all_candidates: Vec<(Candidate, u32)>, // (Candidate, Score)
    /// 最近一次 compose() 的 preedit，供 next_page / prev_page 直接复用缓存分页。
    last_preedit: String,
    page: usize,
    page_size: usize,

    last_committed: Option<String>,
    /// 刚上屏词的音节（Go s.prevSylls）：联想剥前缀的切分基准，壳传的不可信。
    prev_sylls: Vec<String>,
    /// 最近几次上屏（词, 音节），词组进化观察「相邻共现」用（Go s.history）。
    history: Vec<(String, Vec<String>)>,
    /// 本次组词中已「渐进上屏」的各段（词, 音节）。整串耗尽时拼成整句习惯写入
    /// 用户词库（见 `learn_progressive_sequence`）；从空组词重新开始时作废。
    seq_segs: Vec<(String, Vec<String>)>,
}

/// 从输入串开头按音节消费候选（Go consumeInputPrefix 的 Rust 版）。
///
/// 输入保留用户原始敲法：可能是省写/别名（xve→xue、niou→niu）、模糊形态
/// （zheng 命中 zen）、声母（nh）或半截拼音（zhongg），候选音节是规范拼写。
/// 因此不能按「token 字母数」切字节串——`ni'hao` 会从 hao 中间截断；必须
/// 逐音节块匹配，并在块之间跳过显式分隔符。返回 (剩余输入, 已匹配音节数)；
/// matched==0 表示一个音节都对不上，调用方回退整串上屏语义。
///
/// 对齐方式是**回溯**而不是逐音节贪心取最长：同一音节在块头可能有多种对齐
/// （精确 `xin`=3、模糊 `xing`=4、省写 `jiou`/`jiu`），只看当前块取最长会吞掉
/// 下一个音节的首字母——模糊音下 `xingai` 选「新改」[xin,gai] 会按 `xing`+`ai`
/// 对齐，只匹配到 1 个音节、把 `ai` 留给下一轮（issue #162）。这里枚举所有对齐，
/// 按以下优先级取最优：
///   1) 匹配上的候选音节更多；
///   2) 剩余输入更能独立成词：空 > 全部是完整音节（`ge`）> 含碎片（`g`）；
///   3) 精确匹配（非模糊/非前缀）更多；
///   4) 消耗字母更多（省写 `niou` 对 niu 取 4 而不是 3）。
///
/// 模糊音下 `xing` 选「新」仍整串消耗（剩余 `g` 不如空）；`xinge` 选「心」剩
/// `ge`（两种对齐的剩余都能成词，精确优先）；`xingan` 选「新港」[xin,gang] 整串
/// 消耗（`gan` 是 gang 的 an/ang 模糊形态，`an` 不再残留）。带显式分隔符时每个块
/// 对应用户划好的一个音节：优先整块消费（`xing'ai` 选「新」按模糊吃满 `xing` 剩
/// `ai`），块不拆给两个音节。
fn consume_input_prefix(input: &str, sylls: &[String], fuzzy: bool) -> (String, usize) {
    let mut aligner = PrefixAligner {
        input,
        bytes: input.as_bytes(),
        sylls,
        fuzzy,
        memo: std::collections::HashMap::new(),
        grade: std::collections::HashMap::new(),
        multi_chunk: input.contains('\''),
    };
    let best = aligner.align(0, 0);
    (input[best.end..].to_string(), best.matched)
}

/// 一条对齐路径的终点与比较键（`key()` 的字段顺序即优先级，越大越好）。
#[derive(Clone, Copy, Debug)]
struct AlignBest {
    matched: usize,
    /// `u8::MAX - 剩余等级`：剩余为空（0 级）→ 255，含碎片（2 级）→ 253。
    rest_rank: u8,
    exact: usize,
    consumed: usize,
    /// 终点在输入串中的字节偏移（已跳过尾部分隔符）。
    end: usize,
}

impl AlignBest {
    fn key(&self) -> (usize, u8, usize, usize) {
        (self.matched, self.rest_rank, self.exact, self.consumed)
    }
}

/// 候选音节与输入串的对齐器：枚举每个音节在当前块头的全部对齐（精确/模糊/
/// 省写/前缀），按 `AlignBest::key` 取最优路径。同一 (音节下标, 偏移) 只算一次，
/// 节点数 ≤ 音节数 × 输入长度，只在 select_prefix / backspace_word 调用。
struct PrefixAligner<'a> {
    input: &'a str,
    bytes: &'a [u8],
    sylls: &'a [String],
    fuzzy: bool,
    memo: std::collections::HashMap<(usize, usize), AlignBest>,
    /// 偏移 → 剩余等级缓存。
    grade: std::collections::HashMap<usize, u8>,
    /// 输入含显式分隔符：每个块是用户划好的一个音节，不允许把同一块拆给两个
    /// 候选音节（`xing'ai` 不能按 xin + g|ai 对齐），音节没吃满块时对齐到此为止。
    multi_chunk: bool,
}

impl<'a> PrefixAligner<'a> {
    fn skip_separators(&self, mut pos: usize) -> usize {
        while pos < self.bytes.len() && self.bytes[pos] == b'\'' {
            pos += 1;
        }
        pos
    }

    /// 剩余输入的等级：0 空 / 1 存在全部由完整音节组成的切分 / 2 其它。
    fn rest_grade(&mut self, pos: usize) -> u8 {
        if let Some(&g) = self.grade.get(&pos) {
            return g;
        }
        let g = if pos >= self.bytes.len() {
            0
        } else if tokenize_pinyin(&self.input[pos..])
            .iter()
            .any(|pat| pat.iter().all(|t| t.is_exact))
        {
            1
        } else {
            2
        };
        self.grade.insert(pos, g);
        g
    }

    /// 从第 `si` 个候选音节、字节偏移 `pos` 起对齐到底的最优路径。
    fn align(&mut self, si: usize, pos: usize) -> AlignBest {
        let pos = self.skip_separators(pos);
        if si < self.sylls.len() {
            if let Some(best) = self.memo.get(&(si, pos)) {
                return *best;
            }
        }
        // 这里停止（后续候选音节不再匹配）也是一种候选路径。
        let mut best = self.stop(pos, si);
        if si < self.sylls.len() && pos < self.bytes.len() && !self.sylls[si].is_empty() {
            // 当前音节块（到下一个 ' 或输入结尾）：对齐不跨块。
            let end = self.bytes[pos..]
                .iter()
                .position(|&b| b == b'\'')
                .map(|p| pos + p)
                .unwrap_or(self.bytes.len());
            let mut opts =
                syllable_chunk_matches(&self.input[pos..end], &self.sylls[si], self.fuzzy);
            if self.multi_chunk {
                // 显式分块：块是用户划好的一个音节，优先整块消费——`xing'ai` 选「新」
                // 按模糊吃满 xing 剩 ai，而不是按精确 xin 剩 g'ai。没有任何对齐能
                // 吃满时才允许部分消费，并在此停止（块内残余不交给下一音节）。
                let block_len = end - pos;
                let full: Vec<(usize, bool)> = opts
                    .iter()
                    .copied()
                    .filter(|(l, _)| *l == block_len)
                    .collect();
                if !full.is_empty() {
                    opts = full;
                }
            }
            for (len, exact) in opts {
                // 显式分块输入：音节没吃满当前块时，块内残余不交给下一音节。
                let sub = if self.multi_chunk && pos + len < end {
                    self.stop(pos + len, si + 1)
                } else {
                    self.align(si + 1, pos + len)
                };
                let cand = AlignBest {
                    matched: sub.matched,
                    rest_rank: sub.rest_rank,
                    exact: sub.exact + usize::from(exact),
                    consumed: sub.consumed,
                    end: sub.end,
                };
                if cand.key() > best.key() {
                    best = cand;
                }
            }
        }
        if si < self.sylls.len() {
            self.memo.insert((si, pos), best);
        }
        best
    }

    /// 在偏移 `pos` 停止对齐的路径。
    fn stop(&mut self, pos: usize, matched: usize) -> AlignBest {
        let end = self.skip_separators(pos);
        AlignBest {
            matched,
            rest_rank: u8::MAX - self.rest_grade(end),
            exact: 0,
            consumed: end,
            end,
        }
    }
}

/// 输入块开头与候选音节的**全部**可能对齐：(消耗字母数, 是否精确匹配)。
/// 1) 精确：块前缀规范化后等于候选音节。同一音节可能有多个长度（jiou/jiu 都
///    归一到 jiu），全部保留交给回溯取舍；
/// 2) 模糊：fuzzy 开启且块前缀规范化后属于候选音节的模糊变体（xing→xin、
///    gan→gang），且不是精确匹配；
/// 3) 前缀：块里没有任何精确/模糊对齐时，用户可能只敲了该音节的一部分——块首
///    最长完整音节是候选前缀（gu→guo）、整块是候选前缀（zho→zhong）或块首
///    声母是候选前缀（k→kan、zh→zhong），按该段消耗。
///
/// 完整音节对齐存在时**不退回前缀/声母**：用户敲的是另一个音节（zheng ≠ zen），
/// 不能把 zheng 拆成 z + heng 混进后续音节；zzz 对 jin 必须整体不匹配。
fn syllable_chunk_matches(chunk: &str, syl: &str, fuzzy: bool) -> Vec<(usize, bool)> {
    let max_l = chunk.len().min(crate::syllable::MAX_SYLLABLE_LEN);
    let mut out = Vec::new();
    for l in 1..=max_l {
        let canon = crate::syllable::canonical_syllable(&chunk[..l]);
        if canon.as_ref() == syl {
            out.push((l, true));
        } else if fuzzy
            && crate::fuzzy::fuzzy_syllable_variants(syl)
                .iter()
                .any(|v| v == canon.as_ref())
        {
            out.push((l, false));
        }
    }
    if !out.is_empty() {
        return out;
    }
    // 整块是候选音节前缀（zho→zhong、nia→nian、gu→guo）：用户只敲了这个音节的
    // 前半段，消耗整块。
    if syl.starts_with(chunk) {
        out.push((chunk.len(), false));
        return out;
    }
    // 块首最长完整音节是候选前缀（块的后半段属于别的音节时才走这里）。
    let mut longest = 0usize;
    for l in (1..=max_l).rev() {
        if crate::syllable::is_syllable(&chunk[..l]) {
            longest = l;
            break;
        }
    }
    if longest > 0 {
        if syl.starts_with(&chunk[..longest]) {
            out.push((longest, false));
        }
        return out;
    }
    // 块首声母是候选前缀（k→kan、zh→zhong）。
    let init = ["zh", "ch", "sh"]
        .iter()
        .find(|c| chunk.starts_with(**c))
        .copied()
        .unwrap_or(&chunk[..chunk.len().min(1)]);
    if !init.is_empty() && syl.starts_with(init) {
        out.push((init.len(), false));
    }
    out
}

impl Session {
    pub fn new(dict: Arc<Dictionary>, user_dict: Option<Arc<UserDict>>) -> Self {
        Self {
            dict,
            user_dict,
            fuzzy: false,
            traditional: false,
            shuangpin: None,
            shuangpin_decoder: None,
            dp_pending: None,
            dp_lens: Vec::new(),
            punct_state: PunctState::default(),
            input_raw: String::new(),
            tokens: Vec::new(),
            all_candidates: Vec::new(),
            last_preedit: String::new(),
            page: 0,
            page_size: PAGE_SIZE,
            last_committed: None,
            prev_sylls: Vec::new(),
            history: Vec::new(),
            seq_segs: Vec::new(),
        }
    }

    pub fn set_fuzzy(&mut self, fuzzy: bool) {
        self.fuzzy = fuzzy;
    }

    pub fn set_traditional(&mut self, traditional: bool) {
        self.traditional = traditional;
    }

    pub fn set_shuangpin(&mut self, scheme: Option<ShuangpinScheme>) {
        if scheme != self.shuangpin {
            self.dp_pending = None;
            self.dp_lens.clear();
        }
        self.shuangpin = scheme;
        self.shuangpin_decoder = scheme.map(ShuangpinDecoder::new);
    }

    pub fn page_size(&self) -> usize {
        self.page_size
    }

    /// 核心组词函数
    pub fn compose(&mut self) -> Composition {
        let mut budget = SearchBudget::new(MAX_SEARCH_STEPS);
        self.compose_with_budget(&mut budget)
    }

    /// 与 `compose` 相同，但由调用方提供搜索预算；测试用它核对搜索始终在
    /// 确定性步数上限内。
    fn compose_with_budget(&mut self, search_budget: &mut SearchBudget) -> Composition {
        if self.input_raw.is_empty() {
            self.tokens.clear();
            self.all_candidates.clear();
            self.last_preedit.clear();
            self.page = 0;
            return Composition {
                shuangpin: self
                    .shuangpin
                    .map(|s| s.name().to_string())
                    .unwrap_or_default(),
                dp_pending: self
                    .dp_pending
                    .map(|c| c.to_string())
                    .unwrap_or_default(),
                ..Default::default()
            };
        }

        // 1. 匹配串：全拼保留用户大小写，双拼的输入串在 input() 里已解码成
        //    音节（与 Go 一致：input 存解码结果，不是键码），这里统一取小写视图。
        let pinyin_query = self.match_input();

        // 2. 音节切分
        let patterns =
            crate::syllable::tokenize_pinyin_budgeted(&pinyin_query, search_budget);
        let best_pattern = patterns.first().cloned().unwrap_or_default();
        self.tokens = best_pattern.clone();

        // 4. 召回与打分（分层召回，对齐 Go compose.go 的编排顺序）：
        // 层级是第一排序维度，词频打分只在同层内决定先后——这是与 Go 一致的
        // 关键语义（旧的「词频 × 5000/1000 加成」方案用打分模拟分层，跨层会被
        // 高词频挤压，正是 tail 形态命中率 32% vs 89% 的根源）。
        //
        // 调用顺序即语义，不能交换（见 Go compose.go 注释）：
        //   续接（D）→ 错拼（E）→ 组合提升（F）→ 常规 token（H）→ 单字收尾（I）
        //   → 纠错提升（K）→ 单段过滤（L）→ 排序（M）→ 纠错固定位（N）。
        let match_input = self.match_input();
        let shape = analyze_shape(&match_input, &patterns);
        let mut typo = TypoState::default();
        let mut pool = Pool::new(self.traditional);

        // 两条续接路径共用层级：存在干净解析时落在 RANK_CONTINUATION——严格排在
        // 「完整消费输入」的精确匹配之后（用户要求：输入 shiji 先给 shi'ji 的词，
        // 再给 shi'jie/shi'jian 这类还要补字母的续接；此前与精确层同层按「词频 −
        // 补全折价」竞争，高频续接 世界 会插到 事迹 前面）。无法干净切分时常规
        // 候选全是碎片假词，续接必须领跑。
        let continuation_rank = if shape.all_exact_shape {
            RANK_CONTINUATION
        } else {
            RANK_CONTINUATION_LEAD
        };
        let dict = Arc::clone(&self.dict);
        let prev = self.last_committed.as_deref();
        let mut user_cache = ComposeUserCache::new(self.user_dict.as_deref(), prev);
        let mut dict_key_buf = String::new();
        let mut dict_full_cache: std::collections::HashMap<
            String,
            (Vec<&crate::dict::WordEntry>, Vec<&crate::dict::WordEntry>),
        > = std::collections::HashMap::new();
        let mut dict_exact_cache: std::collections::HashMap<String, Vec<&crate::dict::WordEntry>> =
            std::collections::HashMap::new();

        // 4.1 末段残缺续接（Go addContinuations）：
        // 路径一：末音节本身合法但还能延长（gu→guo、jin→jing、xu→xue），把
        // 末音节当「待补全」续接，才能让 zhonggu 出「中国」、daxu 出「大学」；
        // 路径二：末段整体连音节都不是（quanmia 的 mia），把「前面已完整 + 末段
        // 整体待补全」再查一次，否则常规切分只会命中「全米啊」这类碎片假词。
        for pat in &patterns {
            if pat.len() < 2 {
                continue;
            }
            let last = pat.last().unwrap();
            if !last.is_exact || crate::syllable::syllable_continuations(&last.text).is_empty() {
                continue;
            }
            let head: Vec<&str> = pat[..pat.len() - 1]
                .iter()
                .map(|t| t.text.as_str())
                .collect();
            let mut hits: Vec<(String, Vec<String>, u32, String)> = dict
                .query_continuation_budgeted(&head, &last.text, 24, search_budget)
                .into_iter()
                .map(|(idx, remain)| {
                    let e = &dict.entries[idx];
                    (e.word.clone(), e.syllables.clone(), e.freq, remain)
                })
                .collect();
            if let Some(ref ctx) = user_cache.ctx {
                let head_tokens: Vec<(&str, bool)> = pat[..pat.len() - 1]
                    .iter()
                    .map(|t| (t.text.as_str(), t.is_exact))
                    .collect();
                for (hit, remain) in
                    ctx.query_continuation_budgeted(&head_tokens, &last.text, 8, search_budget)
                {
                    // 整句式学习记录只在完整输入时作为整句候选；部分输入的末音节
                    // 续接层同样不能把它带出来（与下方前缀层、partial_tail 层同一
                    // 守卫，避免「jintianxin」把「今天星期一」顶到首选）。
                    if self.is_sentence_continuation_entry(&hit.word, &hit.syllables, &hit.segs) {
                        continue;
                    }
                    hits.push((hit.word, hit.syllables, hit.freq.max(0) as u32, remain));
                }
            }
            for (word, syllables_vec, freq, remain) in hits {
                if remain.is_empty() {
                    continue; // 末音节本身已是完整音节：等同精确匹配，由常规路径覆盖
                }
                let (boost, from_user) = user_cache.score(&word);
                // 补全越长越不确定（gu→guo 远强于 gu→guang），按字符数折价
                let score = freq as i32 + boost - CONTINUATION_PENALTY * remain.len() as i32;
                pool.add(
                    &word,
                    syllables_vec.join("'"),
                    score,
                    from_user,
                    continuation_rank,
                    false,
                );
            }
        }
        for (head_syls, frag) in crate::syllable::partial_tail_splits(&match_input) {
            let head: Vec<&str> = head_syls.iter().map(|s| s.as_str()).collect();
            let mut hits: Vec<(String, Vec<String>, u32, String)> = dict
                .query_continuation_budgeted(&head, &frag, 24, search_budget)
                .into_iter()
                .map(|(idx, remain)| {
                    let e = &dict.entries[idx];
                    (e.word.clone(), e.syllables.clone(), e.freq, remain)
                })
                .collect();
            if let Some(ref ctx) = user_cache.ctx {
                let head_tokens: Vec<(&str, bool)> = head.iter().map(|s| (*s, true)).collect();
                for (hit, remain) in
                    ctx.query_continuation_budgeted(&head_tokens, &frag, 8, search_budget)
                {
                    // 同 4.1 末音节续接：partial_tail_splits 分支也不能让整句记录
                    // 从部分输入泄漏成候选（项目红线）。
                    if self.is_sentence_continuation_entry(&hit.word, &hit.syllables, &hit.segs) {
                        continue;
                    }
                    hits.push((hit.word, hit.syllables, hit.freq.max(0) as u32, remain));
                }
            }
            for (word, syllables_vec, freq, remain) in hits {
                let (boost, from_user) = user_cache.score(&word);
                let score = freq as i32 + boost - CONTINUATION_PENALTY * remain.len() as i32;
                pool.add(
                    &word,
                    syllables_vec.join("'"),
                    score,
                    from_user,
                    continuation_rank,
                    false,
                );
            }
        }

        // 4.1.5 连写匹配（Go addJoinedMatches）：拼音连写恰好等于输入的词条，
        // 按精确层推出——不依赖切分枚举，兜住枚举上限导致的漏匹配。错拼形态
        // 不做（产物全是假词），输入含显式分隔符时也不做（用户已划分音节，
        // 去掉分隔符按连写匹配会把 b'a 误当成 ba）。
        if !shape.typo_suspicious && !self.input_raw.contains('\'') {
            for e in dict.query_joined_pinyin_budgeted(&match_input, 20, search_budget) {
                let (boost, from_user) = user_cache.score(&e.word);
                pool.add(
                    &e.word,
                    e.syllables.join("'"),
                    e.freq as i32 + boost,
                    from_user,
                    RANK_EXACT,
                    false,
                );
            }
            if let Some(ref ctx) = user_cache.ctx {
                for h in ctx.query_joined_pinyin_budgeted(
                    &match_input,
                    USER_PHRASES_UNLIMITED,
                    search_budget,
                ) {
                    pool.add(
                        &h.word,
                        h.syllables.join("'"),
                        h.freq,
                        true,
                        RANK_EXACT,
                        false,
                    );
                }
            }
        }

        // 4.2 错拼修正（Go addTypoCorrections）+ 组合候选提升（F）
        let collapse_fix = compute_collapse_fix(&dict, &match_input, &shape, search_budget);
        add_typo_corrections(
            &dict,
            &mut user_cache,
            &match_input,
            &shape,
            collapse_fix.as_deref(),
            &mut pool,
            &mut typo,
            search_budget,
        );
        promote_typo_compositions(&mut pool, &typo);
        // 整词级纠错已命中时，同批组合候选是重复噪声（见函数注释）：整批丢弃。
        drop_typo_compositions_when_word_found(&mut pool, &typo);

        // 4.3 常规 token 匹配（Go addTokenMatches）：纯音节 pattern 优先，
        // 全部空手而归才回退含碎片的 pattern（简拼兜底）。上限口径（取值依据
        // 见 Go compose_query.go addTokenMatches 注释的 2026-10-28 实测）：
        //   - 单音节全拼/单段声母 exact=300：同音字全量（yi 141 / ji 130）；
        //   - 多段简拼/混拼 exact=120：放大到 300 会让候选膨胀 ~80 页；
        //   - 常规多音节 20/20（多条歧义切分 × 条数是乘法放大）；
        //   - prefix 一律 20：低频衍生词组洪水会稀释单字页位。
        let pattern_has_fragment = |pat: &[Token]| pat.iter().any(|t| !t.is_exact);
        let has_pure_pattern = patterns.iter().any(|p| !pattern_has_fragment(p));

        for pass in 0..2 {
            // 有纯音节 pattern：第一遍跑纯音节、全部空手而归第二遍放开碎片；
            // 全是碎片 pattern（无任何纯音节解，如 nh/zzz）：第一遍直接跑碎片。
            let want_fragment = if has_pure_pattern {
                pass == 1
            } else {
                pass == 0
            };
            if pass == 1 && (!has_pure_pattern || !pool.is_empty()) {
                break;
            }
            for pat in patterns
                .iter()
                .filter(|p| pattern_has_fragment(p) == want_fragment)
            {
                // 原串切分与模糊变体分通道召回：模糊变体打 fuzzy_only 标记，不与精确词同层比分。
                let mut variant_list = vec![(pat.clone(), false)];
                if self.fuzzy && !shape.mistake_input {
                    for qp in expand_token_variants(pat, true).into_iter().skip(1) {
                        variant_list.push((qp, true));
                    }
                }
                for (qp, is_fuzzy_variant) in variant_list {
                    let has_fragment_in_pat = pattern_has_fragment(&qp);
                    let tokens: Vec<&str> = qp.iter().map(|t| t.text.as_str()).collect();

                    // 上限分配与 Go 同序（顺序有意义）：单段（含单段声母）放开到
                    // 单字上限 300——逐字挑选时才能选到 top 之外的同声母单字；
                    // 多段简拼/混拼 120；常规多音节 20（歧义切分是乘法放大）。
                    let exact_limit = if tokens.len() == 1 {
                        SINGLE_SYLLABLE_EXACT_LIMIT
                    } else if has_fragment_in_pat {
                        INITIALS_EXACT_LIMIT
                    } else {
                        20
                    };
                    let single_seg_single_char =
                        tokens.len() == 1 && (qp[0].is_exact || qp[0].text.chars().count() == 1);

                    // Go drop 段：回退上限 6 层；回退到单个完整音节且原输入 ≥4 段
                    // 时放开同音字全量（对齐单音节口径，SelectPrefix 逐字挑选才选
                    // 得到 top 之外的字），其余回退层 10。
                    let backoff_floor = tokens.len().saturating_sub(6).max(1);
                    // Go drop 段的提升特例：整串没有任何精确命中、去掉 1 段后剩余
                    // 全部是完整音节、且被去掉的段里有声母碎片（nihaox → [ni,hao] +
                    // 碎片 x）时，把「你好」这类回退命中提升到精确层置顶推出。
                    let mut full_exact_len: usize = 0;
                    // 错拼形态（Go addTokenMatches）：主查询换 QueryTokensExact（不展开
                    // prefix 子树——碎片前缀的 BFS 展开量大且产物全是假词），且不做逐级
                    // 回退（回退层产物同样会被纠错候选压掉，只徒增页数）。
                    let typo_shape = shape.typo_suspicious;
                    for l in (backoff_floor..=tokens.len()).rev() {
                        if typo_shape && l != tokens.len() {
                            continue;
                        }
                        let sub = &tokens[..l];
                        let is_full = l == tokens.len();
                        let (exacts, prefixes): (
                            &[&crate::dict::WordEntry],
                            &[&crate::dict::WordEntry],
                        ) = if typo_shape {
                            fill_dict_key(&mut dict_key_buf, sub, 20);
                            if !dict_exact_cache.contains_key(dict_key_buf.as_str()) {
                                let res = dict.query_exact_budgeted(sub, 20, search_budget);
                                dict_exact_cache.insert(dict_key_buf.clone(), res);
                            }
                            (dict_exact_cache[dict_key_buf.as_str()].as_slice(), &[])
                        } else if is_full {
                            fill_dict_key(&mut dict_key_buf, sub, exact_limit);
                            if !dict_full_cache.contains_key(dict_key_buf.as_str()) {
                                let res = dict.query_exact_and_prefix_budgeted(
                                    sub,
                                    exact_limit,
                                    20,
                                    search_budget,
                                );
                                dict_full_cache.insert(dict_key_buf.clone(), res);
                            }
                            let cached = &dict_full_cache[dict_key_buf.as_str()];
                            (cached.0.as_slice(), cached.1.as_slice())
                        } else {
                            let first_exact = qp.first().map(|t| t.is_exact).unwrap_or(false);
                            let backoff_limit =
                                if sub.len() == 1 && first_exact && tokens.len() >= 4 {
                                    SINGLE_SYLLABLE_EXACT_LIMIT
                                } else {
                                    10
                                };
                            fill_dict_key(&mut dict_key_buf, sub, backoff_limit);
                            if !dict_exact_cache.contains_key(dict_key_buf.as_str()) {
                                let res =
                                    dict.query_exact_budgeted(sub, backoff_limit, search_budget);
                                dict_exact_cache.insert(dict_key_buf.clone(), res);
                            }
                            (dict_exact_cache[dict_key_buf.as_str()].as_slice(), &[])
                        };
                        if is_full {
                            full_exact_len = exacts.len();
                        }

                        let rank_exact = if has_fragment_in_pat {
                            RANK_INITIAL_EXACT
                        } else {
                            RANK_EXACT
                        };
                        let rank_prefix = if has_fragment_in_pat {
                            RANK_INITIAL_PREFIX
                        } else {
                            RANK_PREFIX
                        };
                        // Go rankBackoff + drop：回退越深（l 越小）排越后
                        let backoff_rank = RANK_BACKOFF + (tokens.len() - l) as i32;
                        // 提升特例（见上）：drop=1、剩余全整音节、整串无精确命中、
                        // 被去掉的末段含碎片
                        let promote_to_exact = !is_full
                            && full_exact_len == 0
                            && (tokens.len() - l) == 1
                            && qp[..l].iter().all(|t| t.is_exact)
                            && qp[l..].iter().any(|t| !t.is_exact);
                        let effective_rank = if promote_to_exact {
                            RANK_EXACT
                        } else {
                            backoff_rank
                        };

                        for e in exacts {
                            let (boost, from_user) = user_cache.score(&e.word);
                            let rank = if is_full { rank_exact } else { effective_rank };
                            let tag = if is_full {
                                if has_fragment_in_pat {
                                    RecallTag::Initials
                                } else {
                                    RecallTag::Exact
                                }
                            } else if promote_to_exact {
                                RecallTag::Exact
                            } else {
                                RecallTag::Backoff
                            };
                            pool.add_tagged(
                                &e.word,
                                e.syllables.join("'"),
                                e.freq as i32 + boost,
                                from_user,
                                rank,
                                false,
                                is_fuzzy_variant,
                                tag,
                            );
                        }
                        // 单段输入只出单字：前缀扩展词不进池（exact 池天然只有单字）
                        for e in prefixes {
                            if single_seg_single_char {
                                continue;
                            }
                            let (boost, from_user) = user_cache.score(&e.word);
                            pool.add_tagged(
                                &e.word,
                                e.syllables.join("'"),
                                e.freq as i32 + boost,
                                from_user,
                                rank_prefix,
                                false,
                                is_fuzzy_variant,
                                RecallTag::Prefix,
                            );
                        }
                        // 用户词库：自学习词组/调频词与主词典同层参与召回（Go 同
                        // 口径）：完整 token 查询层查 queryTokens（exact+prefix），
                        // 回退层只补 QueryTokensExact(shorter, 5)。前缀层的整句式
                        // 学习记录必须跳过（候选硬约束：部分输入不得出现整词候选）。
                        if user_cache.ctx.is_some() {
                            if is_full {
                                let qp_pairs: Vec<(&str, bool)> =
                                    qp.iter().map(|t| (t.text.as_str(), t.is_exact)).collect();
                                // 用户词组不设上限（用户明确要求：自己输入过的词组
                                // 数目不限、全部展示；它们经排序置顶且不受词典封顶约束）。
                                let (u_exacts, u_prefixes) = user_cache.query_tokens(
                                    &qp_pairs,
                                    USER_PHRASES_UNLIMITED,
                                    search_budget,
                                );
                                // 纯首字母（每个 token 都不是完整音节）且 query_tokens
                                // 返回 exact，说明输入已用首字母覆盖候选的每个音节：
                                // 这是完整简拼，不是部分前缀。允许完整的整句学习记录
                                // 参与召回（xzsj → 学过的「现在时间」）。混有完整音节
                                // 的输入仍保守过滤：jintianxingqiy 的末段 y 可能是还没
                                // 打完的 yi，不能借首字母匹配提前放出整句。
                                let initials_only = qp.iter().all(|t| !t.is_exact);
                                for hit in u_exacts {
                                    // 只有全简拼能把整句记录当作完整输入；混有完整
                                    // 音节的末段碎片（jintianxingqiy 的 y）仍保守视为
                                    // 部分输入，不能借“精确命中”的层位放出整句。
                                    if has_fragment_in_pat
                                        && !initials_only
                                        && self.is_sentence_continuation_entry(
                                            &hit.word,
                                            &hit.syllables,
                                            &hit.segs,
                                        )
                                    {
                                        continue;
                                    }
                                    pool.add_tagged(
                                        &hit.word,
                                        hit.syllables.join("'"),
                                        hit.freq,
                                        true,
                                        rank_exact,
                                        false,
                                        is_fuzzy_variant,
                                        if has_fragment_in_pat {
                                            RecallTag::Initials
                                        } else {
                                            RecallTag::Exact
                                        },
                                    );
                                }
                                for hit in u_prefixes {
                                    if self.is_sentence_entry(&hit.word, &hit.syllables, &hit.segs)
                                    {
                                        continue;
                                    }
                                    pool.add_tagged(
                                        &hit.word,
                                        hit.syllables.join("'"),
                                        hit.freq,
                                        true,
                                        rank_prefix,
                                        false,
                                        is_fuzzy_variant,
                                        RecallTag::Prefix,
                                    );
                                }
                            } else {
                                let sub_tokens: Vec<(&str, bool)> = qp[..l]
                                    .iter()
                                    .map(|t| (t.text.as_str(), t.is_exact))
                                    .collect();
                                for hit in
                                    user_cache.query_tokens_exact(&sub_tokens, 5, search_budget)
                                {
                                    // 回退层（非完整输入）同样不得放出整句式学习记录。
                                    if self.is_sentence_continuation_entry(
                                        &hit.word,
                                        &hit.syllables,
                                        &hit.segs,
                                    ) {
                                        continue;
                                    }
                                    pool.add_tagged(
                                        &hit.word,
                                        hit.syllables.join("'"),
                                        hit.freq,
                                        true,
                                        effective_rank,
                                        false,
                                        is_fuzzy_variant,
                                        if promote_to_exact {
                                            RecallTag::Exact
                                        } else {
                                            RecallTag::Backoff
                                        },
                                    );
                                }
                            }
                        }
                    }
                }
            }
        }

        // 4.5 首段全量单字收尾（Go addSingleCharBackfill）：任何多段输入都在
        // 列表最末追加首段全量单字（rankSingleBackfill），让 SelectPrefix 能
        // 选到 top 之外的字；单段输入本身已是全量单字，不重复追加。
        // **错拼输入不追加单字兜底**（项目硬约束）：纠错候选固定第 3 位，其余
        // 位置只保留纠错与真实词条，否则列表会被几百个同音单字淹没。
        if !shape.typo_suspicious {
            if let Some(first_pat) = patterns.first() {
                if first_pat.len() >= 2 {
                    let first = [first_pat[0].text.as_str()];
                    let singles: Vec<(String, Vec<String>, u32)> = dict
                        .query_exact_budgeted(&first, SINGLE_SYLLABLE_EXACT_LIMIT, search_budget)
                        .iter()
                        .filter(|e| e.word.chars().count() == 1)
                        .map(|e| (e.word.clone(), e.syllables.clone(), e.freq))
                        .collect();
                    for (word, syllables_vec, freq) in singles {
                        pool.add(
                            &word,
                            syllables_vec.join("'"),
                            freq as i32,
                            false,
                            RANK_SINGLE_BACKFILL,
                            false,
                        );
                    }
                    // 用户词库的首音节单字同样补齐（Go 同口径）
                    if user_cache.ctx.is_some() {
                        let first_pairs = [(first_pat[0].text.as_str(), first_pat[0].is_exact)];
                        for hit in user_cache.query_tokens_exact(
                            &first_pairs,
                            SINGLE_SYLLABLE_EXACT_LIMIT,
                            search_budget,
                        )
                        {
                            if hit.word.chars().count() != 1 {
                                continue;
                            }
                            pool.add(
                                &hit.word,
                                hit.syllables.join("'"),
                                hit.freq,
                                true,
                                RANK_SINGLE_BACKFILL,
                                false,
                            );
                        }
                    }
                }
            }
        }

        // 4.6 已有词组合候选（Go addCompositionCandidates，J 段）
        add_composition_candidates(
            &dict,
            &mut user_cache,
            &shape,
            &patterns,
            &mut pool,
            search_budget,
        );
        // 在写回 self 字段前显式释放 user_cache（及其 UserDict 读锁与 self.last_committed 借用）。
        drop(user_cache);

        // 阶段 1 预处理 + 阶段 4 排序裁决（pipeline 模块）：
        let bare_in = match_input.replace('\'', "");
        let has_typo_last_char_fix = shape.tail_suspicious
            && !shape.mistake_input
            && pool.snapshot().iter().any(|(c, _, _)| {
                let key = pool_key(&c.text, &c.syllables);
                if !typo.added.contains(&key) || typo.phrase_added.contains(&key) {
                    return false;
                }
                let t_len = typo.lens.get(&key).copied().unwrap_or(0);
                let near = typo.is_near.get(&key).copied().unwrap_or(false);
                let t_syll_len = syllable_letters_len(&c.syllables);
                near && t_len >= bare_in.len() && t_syll_len == t_len
            });
        let preplan = pipeline::analyze_preprocess(
            &match_input,
            &shape,
            collapse_fix.as_deref(),
            has_typo_last_char_fix,
        );
        promote_typo_compositions(&mut pool, &typo);
        drop_typo_compositions_when_word_found(&mut pool, &typo);
        promote_typo_corrections(&mut pool, &typo, &shape, &match_input);
        filter_single_segment(&mut pool, &patterns);

        let input_plain = bare_in.clone();
        let typo_meta: std::collections::HashMap<String, (usize, bool, bool, bool)> = pool
            .snapshot()
            .into_iter()
            .filter(|(c, _, _)| c.typo_fix)
            .map(|(c, _, _)| {
                let key = pool_key(&c.text, &c.syllables);
                (
                    key.clone(),
                    (
                        typo.lens.get(&key).copied().unwrap_or(bare_in.len()),
                        typo.is_near.get(&key).copied().unwrap_or(false),
                        typo.phrase_added.contains(&key),
                        typo.mistake_keys.contains(&key),
                    ),
                )
            })
            .collect();
        let tag_map = pool.tags_snapshot();
        let items: Vec<pipeline::RankItem> = pool
            .into_ordered_vec()
            .into_iter()
            .map(|(mut c, s, r)| {
                let key = pool_key(&c.text, &c.syllables);
                let tag = tag_map.get(&key).copied().unwrap_or(RecallTag::Exact);
                let pure_typo = tag == RecallTag::Typo;
                c.typo_fix = pure_typo;
                c.tag = tag;
                let meta = typo_meta.get(&key).copied();
                let fz = c.fuzzy_only;
                (c, s, r, fz, meta)
            })
            .collect();
        let mut alt_blocks: Vec<Vec<String>> = Vec::new();
        for (head, frag) in crate::syllable::partial_tail_splits(&input_plain) {
            if head.is_empty() || frag.is_empty() {
                continue;
            }
            let mut b = head;
            b.push(frag);
            alt_blocks.push(b);
        }
        let tier_ctx = pipeline::RankCtx::new(
            input_plain,
            &patterns,
            alt_blocks,
            shape.clone(),
            preplan,
            &items,
        );
        let sorted = pipeline::sort_ranked(items, &tier_ctx);
        let sorted = cap_dict_phrases(sorted);
        // 分页交织：词组与单字按页平分（见函数注释），在封顶与纠错固定位之后。
        let sorted = interleave_single_chars(sorted, self.page_size);
        let raw_input = self.input_raw.clone();
        self.all_candidates = sorted
            .into_iter()
            .map(|(mut c, s, _)| {
                c.text = restore_mixed_case_literals(&raw_input, &c.syllables, &c.text);
                (c, s as u32)
            })
            .collect();

        // 预编辑（Go buildComposition 口径）：默认原样输入；有候选、有首选切分且
        // 首选本身不是错拼纠错时只按切分边界插入分隔符，字符保留原始输入
        // （如 NI'HAO、LUE；别名 lue→lve 也不改写）。当首选为错拼纠错
        // （zhezhogn → 这种）或无切分时保留原始输入，避免产生像
        // `zhe'zh'o'g'n` 这样的碎片伪分词。
        let top_is_typo = self
            .all_candidates
            .first()
            .map(|(c, _)| c.typo_fix)
            .unwrap_or(false);
        // 展示切分（预编辑分隔 + 按词退格粒度）：默认取首选切分（最长贪心）；
        // 首选候选的音节字母序列与输入完全一致、且输入没有显式分隔符时，跟随
        // 首选候选的切分——`jineng` 首选「技能」[ji'neng] 时显示 ji'neng 而不是
        // 最长贪心的 jin'eng（henan/hunan/keneng/sange 等高频词都属此类，词库审计
        // 占 0.7%）。显式分隔符是用户划好的音节边界不改写；续接/模糊/纠错候选的
        // 字母序列与输入不一致，自然不跟随。无候选时保留首选切分供按词退格。
        let mut display_tokens: Vec<Token> = patterns.first().cloned().unwrap_or_default();
        if !self.all_candidates.is_empty() && !top_is_typo && !self.input_raw.contains('\'') {
            if let Some((top, _)) = self.all_candidates.first() {
                let top_sylls: Vec<&str> = top.syllables.split('\'').collect();
                if !top_sylls.iter().any(|s| s.is_empty()) && top_sylls.concat() == match_input {
                    display_tokens = top_sylls
                        .iter()
                        .map(|s| Token {
                            text: s.to_string(),
                            is_exact: true,
                        })
                        .collect();
                }
            }
        }
        self.tokens = display_tokens.clone();
        self.last_preedit =
            if !self.all_candidates.is_empty() && !display_tokens.is_empty() && !top_is_typo {
                preedit_with_case(&self.input_raw, &display_tokens)
            } else {
                self.input_raw.clone()
            };

        self.paginate()
    }

    /// 仅按当前 `self.page` 从 `all_candidates` 切出 Composition（供 `compose()`
    /// 与 `next_page()` / `prev_page()` 复用，翻页无需重跑整条匹配管线）。
    fn paginate(&mut self) -> Composition {
        let total = self.all_candidates.len();
        let page_count = if total == 0 {
            0
        } else {
            (total + self.page_size - 1) / self.page_size
        };

        if self.page >= page_count {
            self.page = 0;
        }

        let start = self.page * self.page_size;
        let end = (start + self.page_size).min(total);
        let page_cands = if start < total {
            self.all_candidates[start..end]
                .iter()
                .map(|(c, score)| {
                    let mut cand = c.clone();
                    cand.score = *score as i32;
                    cand
                })
                .collect()
        } else {
            Vec::new()
        };

        Composition {
            input: self.input_raw.clone(),
            preedit: self.last_preedit.clone(),
            candidates: page_cands,
            page: self.page,
            page_count,
            committed: String::new(),
            shuangpin: self
                .shuangpin
                .map(|s| s.name().to_string())
                .unwrap_or_default(),
            dp_pending: self
                .dp_pending
                .map(|c| c.to_string())
                .unwrap_or_default(),
        }
    }

    /// 用户键盘输入
    ///
    /// 与 Go engine.Session.Input 同契约：壳是标点唯一真源，input 只收拼音
    /// 字母，其余字符静默丢弃（标点走 punct()）。**大小写都收且保留原样**：
    /// 用户回车（commit_raw）应原样上屏自己敲的字母，不必为大写切输入法；
    /// 拼音匹配另走 match_input() 小写视图。双拼按键与大小写无关，统一小写
    /// 后成对解码。例外：双拼模式 ';' 是韵母键（mspy 的 ing），必须放行。
    pub fn input(&mut self, text: &str, half_width: bool) -> Result<Composition, String> {
        // 从空组词重新开始：上一轮渐进上屏的未完成分段不能带入本轮组词（否则
        // 渐进选「今天」→ 退格到空 → 打 wo 选「我」会把 [今天 我] 拼成伪整句）。
        if self.input_raw.is_empty() {
            self.seq_segs.clear();
        }
        // 与 Go engine.Session.Input 同契约：壳是标点唯一真源，input 只收拼音
        // 字母，其余字符静默丢弃（标点走 punct()）。**大小写都收且保留原样**：
        // 用户回车（commit_raw）应原样上屏自己敲的字母，不必为大写切输入法；
        // 拼音匹配另走 match_input() 小写视图。
        //
        // 双拼模式不同：按键大小写不敏感，两键成对解码后把**音节**写进输入串
        // （Go 同口径：input 是解码结果，不是键码）；dp_lens 记录每次按键事件
        // 实际追加的字符数，退格按「按键事件」整段回滚。
        for c in text.chars() {
            if self.shuangpin_decoder.is_some() {
                let lower = c.to_ascii_lowercase();
                match lower {
                    '\'' => {
                        self.input_raw.push('\'');
                        self.dp_lens.push(1);
                        self.after_append();
                    }
                    ';' if self.dp_pending.is_none() || !self.scheme_accepts_semicolon() => {
                        // ';' 只在微软双拼里是键码（ing）；其它方案或没有暂存首键时它
                        // 只能是标点：走完整 punct 语义（含半角与「组词中先上屏首选」，
                        // 暂存半键随首选一起上屏并清栈），上屏文本放进 committed。
                        // 此前自然码/小鹤下「半键 + ;」会走配对解码失败路径，既不出
                        // 分号、半键也被吞掉。不处理同一 text 中 ';' 之后的字符：punct
                        // 已结束本轮组词，壳按单键转发。
                        let out = self.punct(";", half_width)?;
                        let mut comp = self.compose();
                        comp.committed = out;
                        return Ok(comp);
                    }
                    'a'..='z' | ';' => match self.dp_pending {
                        None => self.dp_pending = Some(lower),
                        Some(pending) => {
                            self.dp_pending = None;
                            let pair = format!("{}{}", pending, lower);
                            let syl = self
                                .shuangpin_decoder
                                .as_ref()
                                .and_then(|d| d.decode(&pair));
                            match syl {
                                Some(syl) => {
                                    // 相邻两个已解码音节之间插显式分隔符：两键一对已
                                    // 保证音节边界，但连写后可能恰好构成另一个合法音节
                                    // （zrm 的 xi + an → xian，会被切成「先」而不是
                                    // 「西安」）。分隔符让 tokenize_pinyin 按真实边界
                                    // 切分；它不是一次按键，不进 dp_lens（退格按整音节
                                    // 回滚，前一音节弹出时顺带带走它）。
                                    if !self.input_raw.is_empty()
                                        && !self.input_raw.ends_with('\'')
                                    {
                                        self.input_raw.push('\'');
                                    }
                                    self.input_raw.push_str(&syl);
                                    self.dp_lens.push(syl.chars().count());
                                    self.after_append();
                                }
                                // 无效键码对：整体丢弃（与 Go 一致）
                                None => return Ok(self.compose()),
                            }
                        }
                    },
                    _ => {}
                }
                continue;
            }
            if c.is_ascii_alphabetic() || c == '\'' {
                self.input_raw.push(c);
                self.after_append();
            }
        }

        Ok(self.compose())
    }

    /// 壳重连后重建组词状态：把输入串整体置为 `text` 并重新组词，等价于用户
    /// 逐键敲出这一串。`text` 在全拼下是原始拼音、在双拼下是**已解码的音节串**
    /// （即上一次 Composition 的 input）。
    ///
    /// 用途（issue #122）：壳侧按键请求超时后管道断开，daemon 会话随连接消失，
    /// 而壳本地仍持有用户已输入的内容。重连后壳把「上次确认的输入串 + 此后
    /// 按键」一次送回（IPC `input` 的 `base` 参数），不必拆掉组词让用户重打。
    fn restore_input_state(&mut self, text: &str) {
        let mut cleaned = String::with_capacity(text.len());
        for c in text.chars() {
            if c.is_ascii_alphabetic() || c == '\'' {
                cleaned.push(c);
            }
        }
        self.input_raw = cleaned;
        self.dp_pending = None;
        self.dp_lens.clear();
        self.page = 0;
        if self.shuangpin_decoder.is_some() {
            self.rebuild_dp_lens();
        }
    }

    /// 当前双拼方案是否把 `;` 当键码（只有微软双拼的 `ing` 用它）。
    fn scheme_accepts_semicolon(&self) -> bool {
        self.shuangpin_decoder
            .as_ref()
            .map(|d| d.accepts_semicolon_key())
            .unwrap_or(false)
    }

    /// 双拼按键栈清空（整段上屏 / 组词结束时调用）：暂存半键与栈一起清，
    /// 绝不让下一个按键与旧半键配成幽灵音节。
    fn clear_dp_state(&mut self) {
        self.dp_pending = None;
        self.dp_lens.clear();
    }

    /// 双拼按键栈按当前 `input_raw` 重建：双拼退格按「按键事件」整段回滚，重建后
    /// 没有逐键记录，回滚粒度取首选切分的各音节长度（与逐键解码时的 dp_lens 同构）。
    /// 显式分隔符不占栈：它要么是引擎在已解码音节之间自动插入的，要么是用户敲的——
    /// 退格弹出前一音节时顺带带走（见 `backspace`），不单独算一次退格。
    fn rebuild_dp_lens(&mut self) {
        self.dp_lens.clear();
        let lower = self.match_input();
        for (is_sep, run) in split_separator_runs(&lower) {
            if is_sep {
                continue;
            }
            if let Some(first) = tokenize_pinyin(run).first() {
                self.dp_lens
                    .extend(first.iter().map(|t| t.text.chars().count()));
            }
        }
    }

    pub fn restore_input(&mut self, text: &str) -> Composition {
        self.restore_input_state(text);
        self.compose()
    }

    /// `input` 的带基底版本：先把输入串整体重建为 `base`（见 `restore_input`），
    /// 再按 `input` 的语义追加 `text`。`base` 为 None 时与 `input` 完全等价。
    pub fn input_with_base(
        &mut self,
        text: &str,
        half_width: bool,
        base: Option<&str>,
    ) -> Result<Composition, String> {
        if let Some(base) = base {
            // 双拼 ';' 且当前无 pending 时会直接走 punct(";") 提交候选，
            // 需要 all_candidates 已就绪；其余路径跳过中间 compose 避免双重计算。
            if self.shuangpin_decoder.is_some() && text.contains(';') {
                self.restore_input(base);
            } else {
                self.restore_input_state(base);
            }
        }
        self.input(text, half_width)
    }

    /// 追加音节后的公共状态（Go afterAppend）：截断超长输入、同步双拼退格栈、
    /// 回第一页。
    fn after_append(&mut self) {
        const MAX_INPUT_RUNES: usize = 64;
        let chars: Vec<char> = self.input_raw.chars().collect();
        if chars.len() > MAX_INPUT_RUNES {
            self.input_raw = chars[chars.len() - MAX_INPUT_RUNES..].iter().collect();
        }
        // 截断后栈的总长度可能超出输入长度：从头弹出多余项（Go reconcileDpLens）
        let mut total: usize = self.dp_lens.iter().sum();
        let len = self.input_raw.chars().count();
        while total > len && !self.dp_lens.is_empty() {
            total -= self.dp_lens.remove(0);
        }
        self.page = 0;
    }

    /// 用于拼音**匹配**的小写视图（对齐 Go matchInput）。
    ///
    /// 大写字母保留在 input_raw 里供预编辑显示与回车原样上屏；切分、查词、
    /// 纠错、联想一律按小写口径，保证「NIHAO」与「nihao」候选一致。
    fn match_input(&self) -> String {
        self.input_raw.to_ascii_lowercase()
    }

    /// 退格删除最后一个按键字符
    pub fn backspace(&mut self) -> Composition {
        // 双拼：删除粒度是「按键事件」——暂存中的首键直接清除，已解码音节
        // 整段回滚（对应两键），与 Go Backspace 同语义。
        if self.shuangpin_decoder.is_some() {
            if self.dp_pending.is_some() {
                self.dp_pending = None;
                return self.compose();
            }
            match self.dp_lens.pop() {
                Some(cnt) => {
                    let chars: Vec<char> = self.input_raw.chars().collect();
                    let cnt = cnt.min(chars.len());
                    let keep = chars.len() - cnt;
                    self.input_raw = chars[..keep].iter().collect();
                    // 已解码音节之间由引擎插入的分隔符不是一次按键：弹出前一音节时
                    // 顺带带走，否则退格后输入串以 `'` 结尾、预编辑残留分隔符。
                    while self.input_raw.ends_with('\'') {
                        self.input_raw.pop();
                    }
                }
                None if !self.input_raw.is_empty() => {
                    // 栈已空但输入串还有字符（截断对齐留下的半个音节等无主字符）：
                    // 按单字符回退兜底，绝不让退格失效、把孤儿字符留到回车上屏。
                    self.input_raw.pop();
                }
                None => {}
            }
            self.page = 0;
            return self.compose();
        }
        self.input_raw.pop();
        self.page = 0;
        self.compose()
    }

    /// 删除最后一个整词音节（按词退格）
    pub fn backspace_word(&mut self) -> Composition {
        // 双拼模式下单次 Backspace 已是完整音节回滚，直接复用（Go 同口径）。
        if self.shuangpin_decoder.is_some() {
            return self.backspace();
        }
        if self.tokens.len() <= 1 {
            if self.tokens.is_empty() {
                self.input_raw.pop();
            } else {
                self.input_raw.clear();
            }
        } else {
            // 按前 k-1 个音节从头消费 input_raw，兼容显式分隔符（'）与省写别名（niou）。
            let prefix_sylls: Vec<String> = self.tokens[..self.tokens.len() - 1]
                .iter()
                .map(|t| t.text.clone())
                .collect();
            let (rest, matched) =
                consume_input_prefix(&self.match_input(), &prefix_sylls, self.fuzzy);
            if matched == prefix_sylls.len() && rest.len() <= self.input_raw.len() {
                let keep = self.input_raw.len() - rest.len();
                self.input_raw.truncate(keep);
                while self.input_raw.ends_with('\'') {
                    self.input_raw.pop();
                }
            } else if let Some(last_tok) = self.tokens.pop() {
                for _ in 0..last_tok.text.len() {
                    self.input_raw.pop();
                }
            }
        }
        self.page = 0;
        self.compose()
    }

    /// 选择指定候选词（0~page_size-1）直接全部上屏
    pub fn select(&mut self, index: usize) -> Result<String, String> {
        let global_idx = self.page * self.page_size + index;
        if global_idx >= self.all_candidates.len() {
            // 与 Go 同文案：数量是**当前页**候选数（Composition.Candidates 长度）
            let page_count =
                (self.all_candidates.len() - self.page * self.page_size).min(self.page_size);
            return Err(format!(
                "候选序号 {} 越界（当前共 {} 个候选）",
                index + 1,
                page_count
            ));
        }

        let cand = self.all_candidates[global_idx].0.clone();
        let sylls: Vec<String> = cand.syllables.split('\'').map(|s| s.to_string()).collect();
        // 记录用户调频、共现、历史与词组进化（整句式记录按分段逐段学）
        let segs = self.candidate_segs(&cand, &sylls);
        self.learn_selection(&cand.text, &sylls, &segs);
        self.seq_segs.clear(); // 一次整词上屏：本次组词的渐进分段作废
        self.input_raw.clear();
        self.clear_dp_state(); // 双拼：暂存半键与按键栈随组词一起清空
        self.compose();

        Ok(cand.text)
    }

    /// 渐进上屏：只消耗匹配的前缀音节，剩余部分继续组词
    pub fn select_prefix(&mut self, index: usize) -> Result<Composition, String> {
        let global_idx = self.page * self.page_size + index;
        if global_idx >= self.all_candidates.len() {
            let page_count =
                (self.all_candidates.len() - self.page * self.page_size).min(self.page_size);
            return Err(format!(
                "候选序号 {} 越界（当前共 {} 个候选）",
                index + 1,
                page_count
            ));
        }

        let cand = self.all_candidates[global_idx].0.clone();
        let sylls: Vec<String> = cand.syllables.split('\'').map(|s| s.to_string()).collect();

        // 按音节消费输入前缀（Go consumeInputPrefix）：显式分隔符、省写/别名
        // （niou→niu）、模糊形态与半截拼音都按音节块匹配，不能按 token 字母数
        // 切字节串——旧实现选完「你好」后 `ni'hao'shi'jie` 会剩 `o'shi'jie`。
        // 一个音节都对不上（整句/简拼展开形态差异）或候选是纯错拼修正时回退
        // 整串上屏语义（Go 同口径：错拼修正候选把整串都解释掉了，残留字母不
        // 是待续组词的拼音）。
        let lower = self.input_raw.to_ascii_lowercase();
        let (rest, matched) = consume_input_prefix(&lower, &sylls, self.fuzzy);
        // 完整匹配契约（用户硬要求）：候选音节的字母序列与输入完全一致（精确/连写/
        // 歧义切分一致）时，无论逐音节对齐怎么判，都必须消耗全部拼音——这是对回溯
        // 对齐的契约级兜底，将来改动对齐逻辑也不会让「xingai→新改」残留 ai。显式分隔
        // 符（xing'ai）是用户划好的边界，不在此列；模糊/省写形态字母不一致，由回溯对齐
        // 覆盖；纠错候选整串清空。
        // 双拼下的分隔符是引擎在已解码音节之间自动插入的（不是用户划的边界），判「字母
        // 序列完全一致」时先去分隔符再比；全拼的显式分隔符仍是用户划定，不在此列。
        let lower_for_exact = if self.shuangpin_decoder.is_some() {
            lower.replace('\'', "")
        } else {
            lower.clone()
        };
        let exact_letters = (!lower.contains('\'') || self.shuangpin_decoder.is_some())
            && sylls
                .iter()
                .map(|s| crate::syllable::canonical_syllable(s).into_owned())
                .collect::<String>()
                == lower_for_exact;
        let rest = if matched == 0 || cand.typo_fix || exact_letters {
            String::new()
        } else {
            rest
        };
        let rest_empty = rest.is_empty();
        if rest_empty {
            self.input_raw.clear();
            // 双拼：整段消费后暂存半键与按键栈随组词一起清空——半键残留会让已上屏
            // 的段留在壳侧 marked 区不收尾，且下一键与旧半键配成幽灵音节。
            self.clear_dp_state();
        } else {
            // rest 来自小写视图，ASCII 长度与原输入一致：按长度切回原输入，
            // 保留剩余字母的大小写。
            let keep = self.input_raw.len() - rest.len();
            self.input_raw = self.input_raw[keep..].to_string();
            // 双拼：按键栈按剩余串重建，否则渐进选词后的退格粒度仍按旧栈算
            // （选「你」后 hao 退一次剩 h 而不是空）。
            if self.shuangpin_decoder.is_some() {
                self.rebuild_dp_lens();
            }
        }

        // 记录调频、共现、历史与词组进化
        let segs = self.candidate_segs(&cand, &sylls);
        self.learn_selection(&cand.text, &sylls, &segs);
        // 组词内容变了回到第一页（Go 同口径）：否则在第 N 页选段后，剩余拼音
        // 会停在原页码，首屏候选被跳过。
        self.page = 0;
        if rest_empty {
            // 本次组词由若干渐进上屏段拼完：把整串固化成整句习惯（分段 = 各段
            // 上屏词）。单段选完整个输入不触发（不是整句）。
            if !self.seq_segs.is_empty() {
                let mut all = std::mem::take(&mut self.seq_segs);
                all.push((cand.text.clone(), sylls.clone()));
                self.learn_progressive_sequence(&all);
            }
        } else {
            self.seq_segs.push((cand.text.clone(), sylls.clone()));
        }

        let mut comp = self.compose();
        comp.committed = cand.text;
        Ok(comp)
    }

    /// 下一页
    pub fn next_page(&mut self) -> Composition {
        let total = self.all_candidates.len();
        let page_count = if total == 0 {
            0
        } else {
            (total + self.page_size - 1) / self.page_size
        };

        if page_count > 0 && self.page + 1 < page_count {
            self.page += 1;
        }
        self.paginate()
    }

    /// 上一页
    pub fn prev_page(&mut self) -> Composition {
        if self.page > 0 {
            self.page -= 1;
        }
        self.paginate()
    }

    /// 重置清空当前输入会话与上下文
    pub fn reset(&mut self) -> Composition {
        self.input_raw.clear();
        self.dp_pending = None;
        self.dp_lens.clear();
        self.last_committed = None;
        self.prev_sylls.clear();
        self.history.clear();
        self.seq_segs.clear();
        self.punct_state.reset();
        self.compose()
    }

    /// 仅重置当前组词，保留历史上下文
    pub fn reset_composition(&mut self) -> Composition {
        self.input_raw.clear();
        self.dp_pending = None;
        self.dp_lens.clear();
        self.seq_segs.clear();
        self.compose()
    }

    /// 直接将未转化的原始拼音按键作为文本上屏
    pub fn commit_raw(&mut self) -> Result<String, String> {
        let text = self.input_raw.clone();
        self.input_raw.clear();
        self.dp_pending = None;
        self.dp_lens.clear();
        self.seq_segs.clear();
        self.page = 0;
        self.compose();
        Ok(text)
    }

    /// 联想候选查询
    pub fn associate(&self, sylls: &[String]) -> Vec<Candidate> {
        const MAX_ASSOCIATE: usize = 30;
        // 必须刚上屏过词（s.prev）：联想的语义是「词组续接」，不是按拼音猜词。
        let prev = match self.last_committed.as_deref() {
            Some(p) if !p.is_empty() => p,
            _ => return Vec::new(),
        };
        // 剥前缀的切分基准一律取引擎自己记录的上屏音节（Go s.prevSylls），
        // 调用方传的 sylls 只作兜底：壳传来的数组长度不可信（Linux/Windows 壳
        // 的渐进上屏收尾把「上屏词文本」当音节传，单字「题」会被当成 1 个音节）。
        let prev_sylls: Vec<String> = if !self.prev_sylls.is_empty() {
            self.prev_sylls.clone()
        } else {
            sylls.to_vec()
        };

        // 1. 字前缀层命中：主词典 + 用户词组 + 用户调频词。
        // 严格按**字**（不回退音节前缀）：回退层会混入同音其它字的续接词
        // （选「测试」也弹「策士团」）。字前缀没有续接词时不弹联想。
        struct RawHit {
            word: String,
            syllables: Vec<String>,
            freq: i32,
            segs: Vec<String>,
            learned: bool,
        }
        let mut raw: Vec<RawHit> = Vec::new();
        for e in self.dict.query_word_prefix(prev, 200) {
            raw.push(RawHit {
                word: e.word.clone(),
                syllables: e.syllables.clone(),
                freq: e.freq as i32,
                segs: Vec::new(),
                learned: false,
            });
        }
        if let Some(u) = &self.user_dict {
            for h in u.query_phrases_by_word_prefix(prev) {
                raw.push(RawHit {
                    word: h.word,
                    syllables: h.syllables,
                    freq: h.freq,
                    segs: h.segs,
                    learned: true,
                });
            }
            for h in u.query_words_by_word_prefix(prev) {
                raw.push(RawHit {
                    word: h.word,
                    syllables: h.syllables,
                    freq: h.freq,
                    segs: h.segs,
                    learned: true,
                });
            }
        }

        // 2. 剥掉已上屏前缀：整句式学习记录只在用户确认过的分段边界剥
        // （打「今」绝不给「天星期一」）。
        let prev_chars = prev.chars().count();
        let mut out: Vec<(Candidate, bool)> = Vec::new();
        let mut seen: std::collections::HashSet<String> = std::collections::HashSet::new();
        for h in raw {
            let key = format!("{}|{}", h.word, h.syllables.join("'"));
            if !seen.insert(key) {
                continue;
            }
            let mut text = h.word.clone();
            let mut syl_str = h.syllables.join("'");
            if h.word.starts_with(prev) && h.syllables.len() > prev_sylls.len() {
                if h.learned {
                    let segs = self.entry_segs(&h.word, &h.syllables, &h.segs);
                    if segs.len() >= 2 {
                        match self.strip_at_segment_boundary(
                            &h.word,
                            &h.syllables,
                            &segs,
                            prev,
                            &prev_sylls,
                        ) {
                            Some((t, s)) => {
                                text = t;
                                syl_str = s;
                            }
                            None => continue, // 不在确认过的分段边界：不提供整词尾巴
                        }
                    } else {
                        text = h.word.chars().skip(prev_chars).collect();
                        syl_str = h.syllables[prev_sylls.len()..].join("'");
                    }
                } else {
                    text = h.word.chars().skip(prev_chars).collect();
                    syl_str = h.syllables[prev_sylls.len()..].join("'");
                }
                if text.is_empty() {
                    continue;
                }
            }
            out.push((
                Candidate {
                    text,
                    syllables: syl_str,
                    score: h.freq,
                    from_user: false,
                    typo_fix: false,
                    fuzzy_only: false,
                    tag: RecallTag::Exact,
                },
                true, // 全部来自字前缀层
            ));
        }

        // 3. 上下文加成：调频 + 「上屏词 → 联想词」共现（Bigram）。
        if let Some(u) = &self.user_dict {
            for item in out.iter_mut() {
                item.0.score += u.score_full(&item.0.text, Some(prev));
            }
        }

        // 4. 字前缀层优先，层内按加成后得分降序、同分按文本（与 Go 稳定排序一致）
        out.sort_by(|a, b| {
            b.1.cmp(&a.1)
                .then(b.0.score.cmp(&a.0.score))
                .then(a.0.text.cmp(&b.0.text))
        });
        out.truncate(MAX_ASSOCIATE);
        out.into_iter().map(|(c, _)| c).collect()
    }

    /// 联想词直接上屏
    pub fn associate_select(&mut self, word: &str, sylls: &[String]) -> Result<String, String> {
        // 联想上屏只回传 word+sylls：分段用主词典推断（Go 同口径），走与选词
        // 相同的学习入口（调频 / 共现 / 历史 / 词组进化）。
        let segs = self.infer_segs(word, sylls);
        self.learn_selection(word, sylls, &segs);
        self.seq_segs.clear();
        Ok(word.to_string())
    }

    /// 处理标点输入（组词中先上屏首选词再上屏标点）。
    ///
    /// 标点意味着本轮组词结束，无论有没有候选都要把用户已经敲进来的东西交代
    /// 清楚：有候选先上屏首选；**没有候选**（残缺拼音、`v` 这类非法音节）把原
    /// 始输入串原样上屏——旧实现直接清空输入串，打 `v` 再按 `,` 只得到「，」，
    /// 用户打过的字符凭空消失。双拼暂定的半键同样属于「用户看得见的输入」，
    /// 随标点一起上屏并清掉，否则它会与下一个字母配对成凭空出现的音节
    /// （`m` + `.` + `a` 会拼出「吗」）。
    pub fn punct(&mut self, key: &str, half_width: bool) -> Result<String, String> {
        let c = key.chars().next().ok_or("标点键为空")?;
        if !crate::punct::is_punct_key(c) {
            return Err(format!("未知标点键 {:?}", key));
        }

        let mut committed = String::new();
        if !self.input_raw.is_empty() {
            if c == '\'' {
                return Err("组词中的 ' 是音节分隔符，不作为标点提交".to_string());
            }

            if !self.all_candidates.is_empty() {
                committed = self.select(0)?;
            } else {
                committed = std::mem::take(&mut self.input_raw);
                self.tokens.clear();
                self.all_candidates.clear();
                self.seq_segs.clear();
            }
        }
        // 结束本轮组词：双拼半键一并上屏并作废，退格栈随之清空。
        if let Some(pending) = self.dp_pending.take() {
            committed.push(pending);
        }
        self.dp_lens.clear();

        let punct_str = self.punct_state.process(c, half_width);
        Ok(format!("{}{}", committed, punct_str))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn create_test_session() -> Session {
        let mut dict = Dictionary::new();
        dict.insert(crate::dict::WordEntry {
            word: "你好".to_string(),
            syllables: vec!["ni".to_string(), "hao".to_string()],
            freq: 9000,
        });
        dict.insert(crate::dict::WordEntry {
            word: "你".to_string(),
            syllables: vec!["ni".to_string()],
            freq: 5000,
        });
        dict.sort_nodes();

        Session::new(Arc::new(dict), None)
    }

    #[test]
    fn test_session_input_and_select() {
        let mut sess = create_test_session();
        let comp = sess.input("nihao", false).unwrap();
        assert_eq!(comp.preedit, "ni'hao");
        assert!(!comp.candidates.is_empty());
        assert_eq!(comp.candidates[0].text, "你好");

        let committed = sess.select(0).unwrap();
        assert_eq!(committed, "你好");

        let comp_after = sess.compose();
        assert!(comp_after.input.is_empty());
    }

    #[test]
    fn test_session_select_prefix() {
        let mut sess = create_test_session();
        sess.input("nihao", false).unwrap();

        // 假设选择第 2 项「你」（单音节），应消耗 "ni"，剩余 "hao"
        let comp = sess.select_prefix(1).unwrap();
        assert_eq!(comp.committed, "你");
        assert_eq!(comp.input, "hao");
    }

    /// 在全部候选页里找 (文本, 音节)，把 session 翻到该页并返回页内下标。
    fn find_candidate(
        sess: &mut Session,
        comp: &Composition,
        text: &str,
        syllables: &str,
    ) -> usize {
        let mut c = comp.clone();
        loop {
            if let Some(i) = c
                .candidates
                .iter()
                .position(|c| c.text == text && c.syllables == syllables)
            {
                return i;
            }
            if c.page + 1 >= c.page_count {
                panic!("候选里应有 {text}[{syllables}]: {:?}", c.candidates)
            }
            c = sess.next_page();
        }
    }

    /// issue #162 根因：模糊音下按块贪心取最长对齐（xin 把输入的 xing 整段吞掉），
    /// 下一个音节对不上就提前停止，`ai` 被留给下一轮。回溯对齐后能完整消费就
    /// 全部消费：精确切分词（xingai→新改）、续接词（xinge→薪给 ge→gei）、
    /// an/ang 模糊续接（xingan→新港）都整串消耗。
    #[test]
    fn test_select_prefix_fuzzy_alignment_consumes_all() {
        for (input, text, syllables) in [
            ("xingai", "新改", "xin'gai"),
            ("xinge", "信鸽", "xin'ge"),
            ("xinge", "薪给", "xin'gei"),
        ] {
            let mut sess = Session::new(common_dict(), None);
            sess.set_fuzzy(true);
            let comp = sess.input(input, false).unwrap();
            let idx = find_candidate(&mut sess, &comp, text, syllables);
            let out = sess.select_prefix(idx).unwrap();
            assert_eq!(out.committed, text);
            assert!(
                out.input.is_empty(),
                "{input} 选「{text}」必须整串消耗，实际残留 {:?}",
                out.input
            );
        }
    }

    /// 反向锁定：回溯对齐不反噬模糊音单字与「精确优先」——
    /// `xing` 选「心」(xin) 仍整串消耗（剩余 g 不能成词，不如空）；
    /// `xinge` 选「心」剩 `ge`（两种对齐的剩余都能成词，精确优先，用户接着
    /// 打 ge 继续组词）；`xing'ai` 显式分隔符按块对齐不跨块，选「新改」剩 `ai`。
    #[test]
    fn test_select_prefix_fuzzy_alignment_keeps_remainder_semantics() {
        let mut sess = Session::new(common_dict(), None);
        sess.set_fuzzy(true);
        let comp = sess.input("xing", false).unwrap();
        let idx = find_candidate(&mut sess, &comp, "心", "xin");
        let out = sess.select_prefix(idx).unwrap();
        assert_eq!(out.committed, "心");
        assert!(
            out.input.is_empty(),
            "模糊音 xing→xin 整串消耗，实际 {:?}",
            out.input
        );

        let mut sess = Session::new(common_dict(), None);
        sess.set_fuzzy(true);
        let comp = sess.input("xinge", false).unwrap();
        let idx = find_candidate(&mut sess, &comp, "心", "xin");
        let out = sess.select_prefix(idx).unwrap();
        assert_eq!(out.committed, "心");
        assert_eq!(out.input, "ge", "剩余能独立成词时精确对齐优先");

        let (rest, matched) = consume_input_prefix("xing'ai", &["xin".into(), "gai".into()], true);
        assert_eq!((rest.as_str(), matched), ("ai", 1), "显式分隔符不跨块");
    }

    /// consume_input_prefix 的对齐表：精确/模糊/省写/前缀/分隔符/不匹配各一条。
    #[test]
    fn test_consume_input_prefix_alignment_table() {
        let s = |v: &[&str]| v.iter().map(|x| x.to_string()).collect::<Vec<_>>();
        let cases: Vec<(&str, Vec<String>, bool, &str, usize)> = vec![
            // 精确切分（非模糊音也对）
            ("xingai", s(&["xin", "gai"]), false, "", 2),
            // 模糊音：xin 对 xing 整段、gan 对 gang（an/ang）
            ("xing", s(&["xin"]), true, "", 1),
            ("xinge", s(&["xin"]), true, "ge", 1),
            ("xingan", s(&["xin", "gang"]), true, "", 2),
            // 续接前缀：gu→guo、ge→gei
            ("zhonggu", s(&["zhong", "guo"]), false, "", 2),
            ("xinge", s(&["xin", "gei"]), false, "", 2),
            // 省写取最长；显式分隔符跳过；对不上整体不匹配
            ("niounai", s(&["niu"]), false, "nai", 1),
            ("ni'hao'shi'jie", s(&["ni", "hao"]), false, "shi'jie", 2),
            // 显式分块优先整块消费：模糊形态吃满块，不按精确前缀留残余
            ("xing'ai", s(&["xin"]), true, "ai", 1),
            ("xing'ai", s(&["xin", "ai"]), true, "", 2),
            ("zzz", s(&["jin"]), false, "zzz", 0),
            ("duankou", s(&["ni"]), false, "duankou", 0),
        ];
        for (input, sylls, fuzzy, want_rest, want_matched) in cases {
            let (rest, matched) = consume_input_prefix(input, &sylls, fuzzy);
            assert_eq!(
                (rest.as_str(), matched),
                (want_rest, want_matched),
                "{input} + {:?} fuzzy={fuzzy}",
                sylls
            );
        }
    }

    /// 预编辑与按词退格跟随首选候选切分（词库审计：henan/hunan/jineng/keneng/sange
    /// 等高频词的最长贪心切分与首选候选不一致，占 0.7%）。反向：显式分隔符不改写、
    /// 首选为续接词（字母序列与输入不一致）时保持首选切分、大小写保留。
    #[test]
    fn test_preedit_follows_top_candidate_split() {
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("jineng", false).unwrap();
        assert_eq!(comp.candidates[0].text, "技能");
        assert_eq!(
            comp.preedit, "ji'neng",
            "预编辑应跟随首选「技能」的切分，而非最长贪心 jin'eng"
        );
        // 按词退格粒度与预编辑一致：删掉 neng 剩 ji
        let comp = sess.backspace_word();
        assert_eq!(comp.input, "ji");

        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("JINeng", false).unwrap();
        assert_eq!(comp.preedit, "JI'Neng", "预编辑保留用户大小写");

        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("jin'eng", false).unwrap();
        assert_eq!(comp.preedit, "jin'eng", "显式分隔符是用户划好的边界，不改写");

        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("zhongg", false).unwrap();
        assert_eq!(comp.candidates[0].text, "中国");
        assert_eq!(
            comp.preedit, "zhong'g",
            "首选是续接词时字母序列与输入不一致，保持首选切分"
        );
    }

    /// 分页交织（用户需求：常用词前两页可得、没有时迅速到单字）：首页纯词组（与交织
    /// 前逐字节一致），第 2 页起每页词组/单字各半，一方不足由另一方补满；单段输入、
    /// 无兜底单字的输入保持原序；组合候选不会被提到首页；总数与页数不变。
    #[test]
    fn test_pages_interleave_backoff_single_chars() {
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("xuesheng", false).unwrap();
        let kinds = |c: &Composition| -> Vec<bool> {
            c.candidates.iter().map(|x| x.text.chars().count() >= 2).collect()
        };
        assert_eq!(
            kinds(&comp),
            vec![true, true, true, true, true, true],
            "首页应全是词组（常用词零损失）: {:?}",
            comp.candidates
        );
        let page1 = sess.next_page();
        assert_eq!(
            kinds(&page1),
            vec![true, true, true, false, false, false],
            "第 2 页应 3 词组 + 3 单字: {:?}",
            page1.candidates
        );
        let page2 = sess.next_page();
        assert_eq!(
            kinds(&page2),
            vec![true, true, true, false, false, false],
            "第 3 页应 3 词组 + 3 单字（12 个词组至此用完）: {:?}",
            page2.candidates
        );

        // 首页本就有单字：与交织前完全一致。单字权重来自自建字频表，
        // 泥/拟 的先后随 1..99 量化变化；这里锁定的是「首页纯词组」契约。
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("nihao", false).unwrap();
        let texts: Vec<&str> = comp.candidates.iter().map(|c| c.text.as_str()).collect();
        assert_eq!(texts, vec!["你好", "拟好", "你", "尼", "呢", "拟"]);

        // 单段输入全是单字，无交织
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("ni", false).unwrap();
        assert!(comp.candidates.iter().all(|c| c.text == "你" || c.text.chars().count() == 1));
    }

    /// 用户词组优先级最高且出现在前两页：逐字拼出的词组（shipei → 适 + 配）学习后，
    /// 再输入同一拼音时置顶首页，排在词典词之前；用户词组不封顶，超过 6 个时第 2 页
    /// 继续排列、不被单字挤到第 3 页之后。
    #[test]
    fn test_user_phrase_ranks_first_within_two_pages() {
        let user = Arc::new(UserDict::new::<&str>(None));
        // 逐字拼「适配」：shipei 选「适」再选「配」→ 渐进上屏固化整句/词组
        let mut sess = Session::new(common_dict(), Some(Arc::clone(&user)));
        let comp = sess.input("shipei", false).unwrap();
        let idx = find_candidate(&mut sess, &comp, "适", "shi");
        let rest = sess.select_prefix(idx).unwrap();
        assert_eq!(rest.input, "pei");
        let idx = find_candidate(&mut sess, &rest, "配", "pei");
        sess.select_prefix(idx).unwrap();

        // 下次输入 shipei：学过的「适配」置顶首页（from_user），排在词典词之前
        let mut sess = Session::new(common_dict(), Some(Arc::clone(&user)));
        let comp = sess.input("shipei", false).unwrap();
        assert!(
            comp.candidates.first().map(|c| c.text == "适配" && c.from_user).unwrap_or(false),
            "学过的词组应置顶首页: {:?}",
            comp.candidates
        );

        // 10 个用户词组：前两页的 9 个词组位（首页 6 + 第 2 页 3）全给用户词组且按序排列，
        // 第 10 个在第 3 页首位——优先级最高 = 排在所有词典词之前，不是「不限数全在前两页」。
        let user = Arc::new(UserDict::new::<&str>(None));
        for i in 0..10 {
            user.bump_word(&format!("组词{i}"), Some("shi'ji"), None);
        }
        let mut sess = Session::new(common_dict(), Some(Arc::clone(&user)));
        let comp = sess.input("shiji", false).unwrap();
        let page1 = sess.next_page();
        let page2 = sess.next_page();
        let phrases: Vec<&str> = comp
            .candidates
            .iter()
            .chain(page1.candidates.iter())
            .chain(page2.candidates.iter())
            .filter(|c| c.text.chars().count() >= 2)
            .map(|c| c.text.as_str())
            .collect();
        assert_eq!(
            &phrases[..10],
            (0..10).map(|i| format!("组词{i}")).collect::<Vec<_>>(),
            "10 个用户词组应按序排在一切词典词之前（前两页 9 个词组位 + 第 3 页首位）"
        );
    }

    /// 完整匹配契约（用户硬要求）：候选音节与输入字母序列完全一致（精确/歧义切分/偏长
    /// 词）、纠错候选、双拼解码音节，选词后必须消耗全部拼音。模糊/省写形态由回溯
    /// 对齐覆盖（见 test_select_prefix_fuzzy_alignment_*）。
    #[test]
    fn test_full_match_always_consumes_all_input() {
        // 精确（歧义切分 xing|ai vs xin|gai）
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("xingai", false).unwrap();
        let idx = find_candidate(&mut sess, &comp, "新改", "xin'gai");
        assert!(sess.select_prefix(idx).unwrap().input.is_empty());
        // 偏长词（xin'gai'nian 对 xingai：输入在第 2 音节后耗尽）
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("xingai", false).unwrap();
        let idx = find_candidate(&mut sess, &comp, "新概念", "xin'gai'nian");
        assert!(sess.select_prefix(idx).unwrap().input.is_empty());
        // 续接（zhonggu → 中国，gu 是 guo 的前缀）
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("zhonggu", false).unwrap();
        let idx = find_candidate(&mut sess, &comp, "中国", "zhong'guo");
        assert!(sess.select_prefix(idx).unwrap().input.is_empty());
        // 纠错候选（typo_fix）：整串清空
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("zhezhogn", false).unwrap();
        let idx = comp
            .candidates
            .iter()
            .position(|c| c.typo_fix)
            .expect("zhezhogn 应有纠错候选");
        assert!(sess.select_prefix(idx).unwrap().input.is_empty());
        // 双拼：解码后的音节串与候选音节一致
        let mut sess = Session::new(common_dict(), None);
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));
        let comp = sess.input("nihk", false).unwrap(); // 自然码 ni + hao → 你好
        let idx = find_candidate(&mut sess, &comp, "你好", "ni'hao");
        assert!(sess.select_prefix(idx).unwrap().input.is_empty());
    }

    #[test]
    fn test_session_backspace() {
        let mut sess = create_test_session();
        sess.input("ni", false).unwrap();
        let comp = sess.backspace();
        assert_eq!(comp.input, "n");
    }

    /// 双拼经 base 重建（壳重连/读超时整串重放）后，退格栈必须与输入串对齐：显式
    /// 分隔符是用户敲的一次按键，退格要能一路退到空。此前栈按 tokenize_pinyin 的
    /// 切分重建、丢掉了分隔符，退到 `'` 就再也退不掉（残留的 `'` 会被回车原样上屏）。
    #[test]
    fn test_shuangpin_backspace_after_restore_with_separator() {
        let mut sess = Session::new(common_dict(), None);
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));
        sess.input_with_base("", false, Some("ni'hao")).unwrap();
        // 退格粒度是按键事件：整音节 hao（顺带带走前面的分隔符）→ 整音节 ni → 空。
        // 分隔符不单独占一次退格：双拼下它要么是引擎插的，要么用户敲的，都随前一音节
        // 一起回滚。
        assert_eq!(sess.backspace().input, "ni");
        let comp = sess.backspace();
        assert_eq!(comp.input, "");
        assert!(comp.candidates.is_empty());
        // 再退一次仍是空，不 panic（栈与输入串都已为空）。
        assert_eq!(sess.backspace().input, "");
    }

    /// 栈已空但输入串仍有字符（超长截断对齐留下的半个音节）时按单字符回退兜底，
    /// 退格绝不失效。
    #[test]
    fn test_shuangpin_backspace_falls_back_when_stack_underflow() {
        let mut sess = Session::new(common_dict(), None);
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));
        sess.input_with_base("", false, Some("ni'hao")).unwrap();
        // 人为制造栈短于输入串：只留一项（ni）。
        sess.dp_lens.truncate(1);
        assert_eq!(sess.backspace().input, "ni'h");
        assert_eq!(sess.backspace().input, "ni'");
        assert_eq!(sess.backspace().input, "ni");
        assert_eq!(sess.backspace().input, "n");
        assert_eq!(sess.backspace().input, "");
    }

    /// 输入过滤契约（对齐 Go Input）：整体小写、只收 [a-z']，其余字符
    /// 静默丢弃（标点由壳路由到 punct()，不在 input 里顶字上屏）。
    #[test]
    fn test_input_filters_non_pinyin_chars() {
        let mut sess = create_test_session();
        let comp = sess.input("NI1hao!?", false).unwrap();
        // 大小写保留（回车原样上屏），非字母丢弃；预编辑同样保留大小写。
        assert_eq!(comp.input, "NIhao");
        assert_eq!(comp.preedit, "NI'hao");
        assert!(comp.committed.is_empty(), "input 不得代行标点上屏");
        assert_eq!(comp.candidates[0].text, "你好");

        // 全部为非法字符：组词保持为空（新会话，input 累积语义与 Go 一致——
        // 非法字符不产生新组词，也不清掉既有组词）
        let mut sess2 = create_test_session();
        let comp2 = sess2.input("123", false).unwrap();
        assert!(comp2.input.is_empty());
        assert!(comp2.candidates.is_empty());
    }

    #[test]
    fn test_long_mixed_input_finishes_within_search_budget() {
        let mut sess = Session::new(common_dict(), None);
        sess.input_raw = "bangwofenxixiaxiazhouAgu".to_string();
        let mut budget = SearchBudget::new(MAX_SEARCH_STEPS);
        let comp = sess.compose_with_budget(&mut budget);
        assert_eq!(comp.candidates.len(), PAGE_SIZE);
        assert!(comp.candidates[0].text.starts_with("帮我分析下下周"));
        assert!(budget.remaining() > 0, "正常长输入不应触及安全上限");

        let mut limited = Session::new(common_dict(), None);
        limited.input_raw = "bangwofenxixiaxiazhouAgu".to_string();
        let mut tiny = SearchBudget::new(8);
        let comp = limited.compose_with_budget(&mut tiny);
        assert_eq!(comp.input, "bangwofenxixiaxiazhouAgu");
        assert!(tiny.is_exhausted(), "小预算必须在固定步数内停住");
    }

    /// 大写输入：匹配与全小写等价，输入/预编辑保留大小写，退格保留剩余大小写，
    /// commit_raw 原样返回 —— 中文模式下直接敲大写 + 回车即可上屏英文。
    #[test]
    fn test_uppercase_input_preserved() {
        let mut sess = create_test_session();
        let comp = sess.input("NIHAO", false).unwrap();
        assert_eq!(comp.input, "NIHAO");
        assert_eq!(comp.preedit, "NI'HAO");
        assert_eq!(
            comp.candidates[0].text, "你好",
            "大写应按小写匹配: {:?}",
            comp.candidates
        );

        let comp = sess.backspace();
        assert_eq!(comp.input, "NIHA");

        let raw = sess.commit_raw().unwrap();
        assert_eq!(raw, "NIHA", "commit_raw 应原样返回用户敲的字符");
    }

    #[test]
    fn test_mixed_case_single_letter_stays_literal_in_candidates() {
        assert_eq!(
            restore_mixed_case_literals("Agu", "a'gu", "啊股"),
            "A股"
        );
        assert_eq!(
            restore_mixed_case_literals("NIHAO", "ni'hao", "你好"),
            "你好",
            "全大写拼音仍按中文候选处理"
        );
        assert_eq!(
            restore_mixed_case_literals("agu", "a'gu", "啊股"),
            "啊股",
            "全小写输入不变"
        );

        let mut sess = Session::new(common_dict(), None);
        let comp = sess
            .input("bangwofenxixiaxiazhouAgu", false)
            .unwrap();
        assert!(
            comp.candidates
                .iter()
                .any(|c| c.text == "帮我分析下下周A股"),
            "独立大写 A 应保留在逐字对齐的候选里: {:?}",
            comp.candidates
        );
    }

    /// CommitRaw 全串原样（含大小写）——Enter 直接上屏英文。
    #[test]
    fn test_commit_raw_keeps_case() {
        let mut sess = create_test_session();
        sess.input("HelloWorld", false).unwrap();
        assert_eq!(sess.commit_raw().unwrap(), "HelloWorld");
    }

    /// 预编辑必须是原始输入的预览：别名归一（lue→lve）也不得把用户敲下的
    /// 字符改写成规范拼写（issue #147「不要更改我的原始输入」；大写别名
    /// 旧实现会显示成 LvE/NvE）。长度不一致时（niou→niu）连分隔符也不猜。
    #[test]
    fn test_preedit_never_rewrites_raw_input() {
        let dict = common_dict();
        for (input, want) in [
            ("LUE", "LUE"),
            ("lue", "lue"),
            ("NUE", "NUE"),
            ("NI'LUE", "NI'LUE"),
            ("NIHAO", "NI'HAO"),
            ("ni'hao", "ni'hao"),
            ("niou", "niou"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_eq!(comp.input, input, "{input}");
            assert_eq!(
                comp.preedit, want,
                "{input}: 预编辑不得改写原始输入: {comp:?}"
            );
            assert_eq!(sess.commit_raw().unwrap(), input, "{input}: 回车必须原样上屏");
        }
    }

    /// 纯音节切分优先于声母碎片：xian 是合法音节，不得混入 xia'n
    /// 这类碎片切分展开的候选（对齐 Go：碎片只在整段无音节解时兜底）。
    #[test]
    fn test_fragment_patterns_lose_to_pure_syllables() {
        let mut dict = Dictionary::new();
        dict.insert(crate::dict::WordEntry {
            word: "先".to_string(),
            syllables: vec!["xian".to_string()],
            freq: 5000,
        });
        dict.insert(crate::dict::WordEntry {
            word: "瞎闹".to_string(),
            syllables: vec!["xia".to_string(), "nao".to_string()],
            freq: 9000, // 词频更高也不得靠碎片切分胜出
        });
        dict.sort_nodes();
        let mut sess = Session::new(Arc::new(dict), None);

        let comp = sess.input("xian", false).unwrap();
        for cd in &comp.candidates {
            let first = cd.syllables.split('\'').next().unwrap_or("");
            assert_ne!(
                first, "xia",
                "碎片切分不得污染纯音节输入: {:?}",
                comp.candidates
            );
        }
        assert_eq!(comp.candidates[0].text, "先");
    }

    /// 简拼与无候选兜底：整段没有合法音节切分时，碎片导航才参与召回
    /// （nh → n/h 展开、zzz → z'z'z 展开）。
    #[test]
    fn test_fragment_fallback_recall() {
        let mut dict = Dictionary::new();
        dict.insert(crate::dict::WordEntry {
            word: "你好".to_string(),
            syllables: vec!["ni".to_string(), "hao".to_string()],
            freq: 9000,
        });
        dict.insert(crate::dict::WordEntry {
            word: "自治州".to_string(),
            syllables: vec!["zi".to_string(), "zhi".to_string(), "zhou".to_string()],
            freq: 800,
        });
        dict.sort_nodes();
        let mut sess = Session::new(Arc::new(dict), None);

        // 简拼 nh：n/h 碎片展开召回 你好
        let comp = sess.input("nh", false).unwrap();
        assert!(
            comp.candidates.iter().any(|c| c.text == "你好"),
            "简拼应召回 你好: {:?}",
            comp.candidates
        );

        // zzz：无任何合法音节，碎片 z'z'z 兜底召回 自治州（zi'zhi'zhou 每个
        // 音节都以 z 开头）
        sess.reset();
        let comp2 = sess.input("zzz", false).unwrap();
        assert!(
            comp2.candidates.iter().any(|c| c.text == "自治州"),
            "碎片兜底应召回 自治州: {:?}",
            comp2.candidates
        );
    }

    /// 末段残缺续接（RANK_CONTINUATION）严格排在完整消费输入的精确匹配之后：
    /// zhonggu 先给 中古（zhong'gu），续接 中国（gu→guo，词频再高也在精确层之后）
    /// 留在首页可达；daxu 没有精确竞争者，续接 大学 仍是首选。
    #[test]
    fn test_exact_consumption_beats_continuation() {
        let mut dict = Dictionary::new();
        dict.insert(crate::dict::WordEntry {
            word: "中国".to_string(),
            syllables: vec!["zhong".to_string(), "guo".to_string()],
            freq: 85,
        });
        dict.insert(crate::dict::WordEntry {
            word: "中古".to_string(),
            syllables: vec!["zhong".to_string(), "gu".to_string()],
            freq: 36,
        });
        dict.insert(crate::dict::WordEntry {
            word: "大学".to_string(),
            syllables: vec!["da".to_string(), "xue".to_string()],
            freq: 80,
        });
        dict.sort_nodes();
        let mut sess = Session::new(Arc::new(dict), None);

        let comp = sess.input("zhonggu", false).unwrap();
        assert_eq!(
            comp.candidates[0].text, "中古",
            "完整消费输入的 中古 应先于续接 中国: {:?}",
            comp.candidates
        );
        assert_eq!(
            comp.candidates[1].text, "中国",
            "续接 中国 须紧随其后、首页可达: {:?}",
            comp.candidates
        );

        sess.reset();
        let comp2 = sess.input("daxu", false).unwrap();
        assert_eq!(
            comp2.candidates[0].text, "大学",
            "xu→xue 续接: {:?}",
            comp2.candidates
        );
    }

    /// 末段整体非音节的续接领跑（rankContinuationLead）：quanmia 常规切分
    /// 只能出碎片假词，续接必须领跑出「全面」。
    #[test]
    fn test_continuation_lead_for_broken_tail() {
        let mut dict = Dictionary::new();
        dict.insert(crate::dict::WordEntry {
            word: "全面".to_string(),
            syllables: vec!["quan".to_string(), "mian".to_string()],
            freq: 80,
        });
        dict.sort_nodes();
        let mut sess = Session::new(Arc::new(dict), None);

        let comp = sess.input("quanmia", false).unwrap();
        assert!(
            comp.candidates.iter().any(|c| c.text == "全面"),
            "残缺末段应续接出 全面: {:?}",
            comp.candidates
        );
    }

    /// 单段输入只出单字（Go 硬约束）：xian 只出先/线等同音单字，西安必须
    /// 显式 xi'an；zh/ch/sh 双字母简拼仍出词候选。
    #[test]
    fn test_single_segment_only_single_chars() {
        let mut dict = Dictionary::new();
        dict.insert(crate::dict::WordEntry {
            word: "先".to_string(),
            syllables: vec!["xian".to_string()],
            freq: 5000,
        });
        dict.insert(crate::dict::WordEntry {
            word: "西安".to_string(),
            syllables: vec!["xi".to_string(), "an".to_string()],
            freq: 9000, // 词频更高也不得出现在 xian 单段输入
        });
        dict.insert(crate::dict::WordEntry {
            word: "中国".to_string(),
            syllables: vec!["zhong".to_string(), "guo".to_string()],
            freq: 9000,
        });
        dict.sort_nodes();
        let mut sess = Session::new(Arc::new(dict), None);

        let comp = sess.input("xian", false).unwrap();
        assert!(
            comp.candidates.iter().all(|c| c.text.chars().count() == 1),
            "单段全拼只出单字: {:?}",
            comp.candidates
        );

        // zh 是双字母简拼，仍出词候选
        sess.reset();
        let comp2 = sess.input("zh", false).unwrap();
        assert!(
            comp2.candidates.iter().any(|c| c.text == "中国"),
            "双字母简拼 zh 应保留词候选: {:?}",
            comp2.candidates
        );
    }

    /// 回退提升特例（Go drop 段）：nihaox 整串无精确命中、去掉末位碎片 x 后
    /// 剩余全整音节，你好 提升到精确层置顶；且多段输入末尾是纯单字收尾
    /// （rankSingleBackfill）。
    #[test]
    fn test_backoff_promotion_and_single_backfill() {
        let mut sess = create_test_session();
        sess.input("nihao", false).unwrap();
        // 构造 nihaox：在 create_test_session 的词库下，nihaox 首选 你好
        sess.reset();
        let comp = sess.input("nihaox", false).unwrap();
        assert_eq!(
            comp.candidates[0].text, "你好",
            "回退提升应让 你好 置顶: {:?}",
            comp.candidates
        );
        // 多段输入：列表最末是单字（rankSingleBackfill 收尾）
        let last = comp.candidates.last().unwrap();
        assert_eq!(
            last.text.chars().count(),
            1,
            "多段输入应以单字收尾: {:?}",
            comp.candidates
        );
    }

    /// 超段仲裁（仅全拼输入）：候选音节数多于输入段数的后置——你好吗
    /// （3 音节）词频再高也不得排到 你好（2 音节=完全消耗）之前。
    #[test]
    fn test_over_segment_arbitration() {
        let mut dict = Dictionary::new();
        dict.insert(crate::dict::WordEntry {
            word: "你好".to_string(),
            syllables: vec!["ni".to_string(), "hao".to_string()],
            freq: 100, // 词频低
        });
        dict.insert(crate::dict::WordEntry {
            word: "你好吗".to_string(),
            syllables: vec!["ni".to_string(), "hao".to_string(), "ma".to_string()],
            freq: 9000, // 词频极高但音节数超过输入段数
        });
        dict.sort_nodes();
        let mut sess = Session::new(Arc::new(dict), None);

        let comp = sess.input("nihao", false).unwrap();
        assert_eq!(
            comp.candidates[0].text, "你好",
            "完全消耗优先于超段: {:?}",
            comp.candidates
        );
        assert!(
            comp.candidates
                .iter()
                .position(|c| c.text == "你好吗")
                .unwrap()
                > comp
                    .candidates
                    .iter()
                    .position(|c| c.text == "你好")
                    .unwrap()
        );
    }
    // ── 会话级错拼回归（Go typo_test.go / typo_common_mistakes_test.go 镜像）──

    /// 加载内置词库（与 Go mustCommonDict 同源：仓库根 data/dict_common.tsv）。
    fn common_dict() -> Arc<Dictionary> {
        let path = concat!(env!("CARGO_MANIFEST_DIR"), "/../../data/dict_common.tsv");
        let mut dict = Dictionary::new();
        dict.load_tsv(path)
            .unwrap_or_else(|e| panic!("加载内置词库失败 {path}: {e}"));
        Arc::new(dict)
    }

    /// 纠错结果位置断言：前面最多允许 2 个常规（`!typo_fix`）候选，高置信度
    /// 纠错紧随其后（无常规候选即第 1 位，有 1 个常规候选即第 2 位，≥2 个即第 3 位）。
    fn assert_typo_position(cands: &[Candidate], input: &str, want: &str) {
        let idx = cands.iter().position(|c| c.text == want);
        let Some(idx) = idx else {
            panic!("{input}: 候选里没有纠错结果「{want}」: {cands:?}");
        };
        if idx <= 2 && cands[..idx].iter().all(|c| !c.typo_fix) {
            return;
        }
        panic!("{input}: 纠错「{want}」位置 {idx}（期望 ≤2 且前面全为常规候选）: {cands:?}");
    }

/// 错拼组合候选的「同批噪声」必须随整词命中一起丢弃（2026-11-24 用户要求：
    /// 错拼形态在日常输入中高频出现——「完整前缀 + 末音节首字母」是每个多音节输入
    /// 的必经帧）。
    ///
    /// 正向：`word_found`（已有整词级纠错命中）时，同一串的拼合产物（把已命中的词
    /// 拆成两段：你+号、我+门）不得留在候选里——固定口径扫描 291 常用词 × 26 尾字母
    /// = 7566 形态，修复前 50.7% 的首页含这类噪声，修复后 0.0%。
    /// 反向：无整词命中的错拼（chagnshuru → 长输入）必须仍出组合候选；常规拼写与
    /// 整词纠错候选（一周目）不受影响；错拼固定第 3 位契约不变。
    #[test]
    fn test_typo_compositions_dropped_when_word_found() {
        let dict = common_dict();
        let comp_of = |input: &str| {
            let mut sess = Session::new(Arc::clone(&dict), None);
            sess.input(input, false).unwrap()
        };

        // 正向：整词命中「你好」后，拼合噪声（你+号/你+毫/你+薅）必须消失。
        let comp = comp_of("nihaox");
        assert_eq!(comp.candidates[0].text, "你好", "整词纠错仍须首选: {:?}", comp.candidates);
        for noise in ["你号", "你毫", "你薅"] {
            assert!(
                !comp.candidates.iter().any(|c| c.text == noise),
                "nihaox: 整词命中后不得出现拼合噪声「{noise}」: {:?}",
                comp.candidates
            );
        }

        // 正向：womend 是打「我们的」的必经中间态——「我们的」把 wo'men'd 全部字母吃完
        // （延长全消耗），排在只吃掉 wo'men 的「我们」之前；两者都在首页且拼合噪声不得占位。
        let comp = comp_of("womend");
        assert_eq!(comp.candidates[0].text, "我们的");
        assert_eq!(comp.candidates[1].text, "我们");
        for noise in ["我门", "握们", "我闷", "沃们"] {
            assert!(
                !comp.candidates.iter().any(|c| c.text == noise),
                "womend: 不得出现拼合噪声「{noise}」: {:?}",
                comp.candidates
            );
        }

        // 正向：jintianx 的「进天」（进+天）同样不得出现。
        let comp = comp_of("jintianx");
        assert_eq!(comp.candidates[0].text, "今天");
        assert!(
            !comp.candidates.iter().any(|c| c.text == "进天"),
            "jintianx: 不得出现拼合噪声「进天」: {:?}",
            comp.candidates
        );

        // 反向：无整词级命中的错拼仍须给组合候选（chagnshuru 没有整词纠错命中，
        // 「长输入」是把修正串切成已有词的唯一线索，promote_typo_compositions 会提升它）。
        let comp = comp_of("chagnshuru");
        assert!(
            comp.candidates.iter().any(|c| c.text == "长输入" && c.typo_fix),
            "chagnshuru: 无整词命中时组合候选必须保留: {:?}",
            comp.candidates
        );

        // 反向：整词纠错候选（一周目）是正确修复结果，不能被当组合噪声删除。
        let comp = comp_of("yizhoumui");
        assert!(
            comp.candidates.iter().any(|c| c.text == "一周目" && c.typo_fix),
            "yizhoumui: 整词纠错「一周目」必须保留: {:?}",
            comp.candidates
        );

        // 反向：常规拼写与既有首选完全不受影响。
        assert_eq!(comp_of("nihao").candidates[0].text, "你好");
        assert_eq!(comp_of("zhongguo").candidates[0].text, "中国");
    }

    /// 单次编辑能修正的常见手误（相邻颠倒 / 多敲 / 连击 / 漏敲）。
    #[test]
    fn test_typo_correction_fixes_common_mistakes() {
        let dict = common_dict();
        let cases = [
            ("zhogn", "中"),
            ("zhonng", "中"),
            ("zhoonng", "中"),
            ("zhonguo", "中国"),
            ("jisuanjii", "计算机"),
            ("niihao", "你好"),
            ("niihaoo", "你好"),
        ];
        for (input, want) in cases {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert!(
                !comp.candidates.is_empty(),
                "{input}: 应有候选（期望「{want}」）"
            );
            assert_typo_position(&comp.candidates, input, want);
        }
    }

    /// 反序双字母归位（gn/hz/hc/hs）：dign→定、hzong→中、hcang→常、hsang→上。
    #[test]
    fn test_common_mistake_bigrams() {
        let dict = common_dict();
        for (input, want) in [
            ("dign", "定"),
            ("dagn", "当"),
            ("zhogn", "中"),
            ("chagn", "常"),
            ("shagn", "上"),
            ("hzong", "中"),
            ("hcang", "常"),
            ("hsang", "上"),
            ("hsuo", "说"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert!(
                !comp.candidates.is_empty(),
                "{input}: 应有候选（期望「{want}」）"
            );
            assert_typo_position(&comp.candidates, input, want);
        }
    }

    /// 反向约束（最关键）：错拼修正绝不能污染正常输入的首选。
    /// 合法简拼 / 混拼与手误在串形态上高度相似，判据一放宽就会挤掉正常结果。
    #[test]
    fn test_typo_does_not_disturb_normal_inputs() {
        let dict = common_dict();
        for (input, want) in [
            ("zg", "中国"),
            ("bj", "北京"),
            ("jsj", "计算机"),
            ("zhongg", "中国"),
            ("chifanl", "吃饭"),
            // `womd` 是「wo + m + d」的合法混拼整词匹配（我们的），不是纠错候选——
            // 词库收录「我们的」后它排在续接层给出的「我们」之前是正常匹配语义。
            ("womd", "我们的"),
            ("nihao", "你好"),
            ("jingchang", "经常"),
            ("jisuanji", "计算机"),
            ("zhongguo", "中国"),
            ("shanghai", "上海"),
            ("diannao", "电脑"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert!(!comp.candidates.is_empty(), "{input}: 应有候选");
            assert_eq!(
                comp.candidates[0].text, want,
                "{input}: 第一候选 = {:?}, 期望「{want}」（纠错候选不得挤掉正常结果）",
                comp.candidates[0].text
            );
            // 本测试的核心不变量：首选必须是常规候选，纠错候选只能排在它之后。
            assert!(
                !comp.candidates[0].typo_fix,
                "{input}: 首选不得是纠错候选: {:?}",
                comp.candidates[0]
            );
        }
    }

    /// 反序归位在多音节词里也要能救回来（dignxiang→丁香、zhognguo→中国…）。
    #[test]
    fn test_common_mistake_bigrams_in_words() {
        let dict = common_dict();
        for (input, want) in [
            ("zhognguo", "中国"),
            ("beijign", "北京"),
            ("shagnhai", "上海"),
            ("xignfu", "幸福"),
            ("degndai", "等待"),
            ("pegnyou", "朋友"),
            ("jignchang", "经常"),
            ("zhognwen", "中文"),
            ("hzongguo", "中国"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert!(
                comp.candidates.iter().take(2).any(|c| c.text == want),
                "{input}: 纠错后应进入前 2 候选「{want}」，实际 {:?}",
                comp.candidates
                    .iter()
                    .take(6)
                    .map(|c| &c.text)
                    .collect::<Vec<_>>()
            );
        }
        // issue #147：zhezhogn 的第一候选必须是「这种」（单字兜底「这」不得反超），
        // 且预编辑不再拆成碎片 `zhe'zh'o'g'n`；大小写原样保留。
        for (input, want_preedit) in [("zhezhogn", "zhezhogn"), ("ZheZhogn", "ZheZhogn")] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_eq!(comp.candidates[0].text, "这种", "{input}: {comp:?}");
            assert_eq!(comp.preedit, want_preedit, "{input}: {comp:?}");
            assert_eq!(sess.commit_raw().unwrap(), input);
        }
    }

    /// 同层内来源优先：用户自定义/导入/学过的词条排在内置词条之前。
    #[test]
    fn test_user_source_outranks_builtin() {
        let dict = common_dict();
        let user = Arc::new(UserDict::new(None::<&str>));
        user.bump_phrase("长输入法", "chang'shu'ru'fa", None);
        let mut sess = Session::new(Arc::clone(&dict), Some(Arc::clone(&user)));
        let comp = sess.input("changshurufa", false).unwrap();
        assert_eq!(comp.candidates[0].text, "长输入法", "{:?}", comp.candidates);
        assert!(comp.candidates[0].from_user, "首选必须是用户来源: {:?}", comp.candidates[0]);
    }

    /// 反向约束：已有真实词整词命中时，拼接产物不得抢到单字前面（「你号/你毫」类噪声）。
    #[test]
    fn test_composition_noise_not_promoted_when_real_word_exists() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("nihao", false).unwrap();
        let texts: Vec<&str> = comp.candidates.iter().map(|c| c.text.as_str()).collect();
        let single = texts.iter().position(|t| *t == "你").expect("应出单字「你」");
        let noise = texts.iter().position(|t| *t == "你号");
        if let Some(noise) = noise {
            assert!(single < noise, "单字必须排在拼接噪声之前: {texts:?}");
        }
        assert_eq!(texts[0], "你好", "{:?}", comp.candidates);
    }

    /// issue #147 原始样例：连写/大写输入与手工分词都必须是可选取的候选，
    /// 渐进选词后剩余输入保留用户原始大小写与分隔符（此前无法选中即回退）。
    #[test]
    fn test_issue_147_reported_inputs_selectable() {
        let dict = common_dict();

        for input in ["huashetianzu", "HuaSheTianZu", "HUA'SHE'TIAN'ZU"] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_eq!(comp.candidates[0].text, "画蛇添足", "{input}: {comp:?}");
            let comp = sess.select_prefix(0).unwrap();
            assert_eq!(comp.committed, "画蛇添足", "{input}");
            assert!(comp.input.is_empty(), "{input}: {comp:?}");
        }

        // 「完整消费输入」优先：整串拼起来恰好吃完输入的组合候选（小写+消息）排第一，
        // 一次上屏即可；渐进选段仍可用（「小写」排在第 5 位）。
        for input in ["xiaoxiexiaoxi", "xiao'xie'xiao'xi", "XiaoXieXiaoXi"] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_eq!(comp.candidates[0].text, "小写消息", "{input}: {comp:?}");
            assert_eq!(sess.select_prefix(0).unwrap().committed, "小写消息", "{input}");
            let texts: Vec<&str> = comp.candidates.iter().map(|c| c.text.as_str()).collect();
            assert!(texts.contains(&"小写"), "{input}: 渐进选段仍须可选: {texts:?}");
        }

        // 渐进选段路径本身不变：先选「小写」再接「消息」，剩余输入保留原始形态。
        for (input, rest) in [("xiaoxiexiaoxi", "xiaoxi"), ("XiaoXieXiaoXi", "XiaoXi")] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            let idx = comp
                .candidates
                .iter()
                .position(|c| c.text == "小写")
                .unwrap_or_else(|| panic!("{input}: 候选里没有「小写」: {comp:?}"));
            let comp = sess.select_prefix(idx).unwrap();
            assert_eq!(comp.committed, "小写", "{input}");
            assert_eq!(comp.input, rest, "{input}: 剩余输入必须保留原始形态");
            let comp = sess.select_prefix(0).unwrap();
            assert_eq!(comp.committed, "消息", "{input}");
            assert!(comp.input.is_empty(), "{input}: {comp:?}");
        }
    }

    /// 全拼输入翻页归零、64 字符上限、含撇号/省写按词退格与逐段选择等价性。
    #[test]
    fn test_quanpin_append_reset_and_backspace_word() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        // 第 2 页再追加字母必须回到第 1 页（此前全拼漏调 after_append 导致停在旧页码）
        sess.input("huashetian", false).unwrap();
        let p2 = sess.next_page();
        assert_eq!(p2.page, 1);
        let appended = sess.input("zu", false).unwrap();
        assert_eq!(appended.page, 0);
        assert_eq!(appended.candidates[0].text, "画蛇添足");
        assert_eq!(sess.select_prefix(0).unwrap().committed, "画蛇添足");

        // 含分隔符与省写别名按词退格
        let mut s = create_test_session();
        s.input("NI'hao", false).unwrap();
        let after = s.backspace_word();
        assert_eq!(after.input, "NI");

        let mut alias = Session::new(Arc::clone(&dict), None);
        alias.input("niouhao", false).unwrap();
        let after_alias = alias.backspace_word();
        assert_eq!(after_alias.input, "niou");
    }

    /// 软纠错（韵母级反序 ao/ua/ue/ve）：hoa→好、hau→化、xeu→学、lev→略；
    /// 且正确拼写（hao/hua/xue/lve/que）首选不能被软纠错改变。
    #[test]
    fn test_common_mistake_soft_bigrams() {
        let dict = common_dict();
        for (input, want) in [
            ("hoa", "好"),
            ("doa", "大"),
            ("hau", "化"),
            ("xeu", "学"),
            ("lev", "略"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert!(
                !comp.candidates.is_empty(),
                "{input}: 应有候选（期望「{want}」）"
            );
            assert_typo_position(&comp.candidates, input, want);
        }
        for (input, want) in [
            ("hao", "好"),
            ("hua", "化"),
            ("xue", "学"),
            ("lve", "略"),
            ("que", "却"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_eq!(
                comp.candidates[0].text, want,
                "{input}: 第一候选 = {:?}, 期望「{want}」（正常输入不应被软纠错影响）",
                comp.candidates[0].text
            );
        }
    }
    /// 联想按**上屏词的字**续接（Go Associate）：选「测试」→ 联想「测试题/测试员」，
    /// 不混入同音其它字的续接词（策士团），层内按词频降序。
    #[test]
    fn test_associate_word_prefix() {
        let mut dict = Dictionary::new();
        for (word, pinyin, freq) in [
            ("测试", "ce'shi", 100u32),
            ("测试题", "ce'shi'ti", 40),
            ("测试员", "ce'shi'yuan", 30),
            ("策士团", "ce'shi'tuan", 90),
        ] {
            dict.insert(crate::dict::WordEntry {
                word: word.to_string(),
                syllables: pinyin.split('\'').map(|s| s.to_string()).collect(),
                freq,
            });
        }
        dict.sort_nodes();
        let mut sess = Session::new(std::sync::Arc::new(dict), None);
        sess.input("ceshi", false).unwrap();
        let idx = sess
            .all_candidates
            .iter()
            .position(|(c, _)| c.text == "测试")
            .expect("应有「测试」候选");
        sess.select(idx).unwrap();
        let assoc = sess.associate(&["ce".to_string(), "shi".to_string()]);
        let texts: Vec<&str> = assoc.iter().map(|c| c.text.as_str()).collect();
        assert_eq!(texts, ["题", "员"], "只续接同字前缀、按词频降序: {texts:?}");
    }

    /// 整句安全约束（项目红线）：整句式学习记录只在用户确认过的**分段边界**
    /// 剥前缀——确认过「今天 / 星期一」时，上屏「今天」给出「星期一」，
    /// 上屏「今」绝不给「天星期一」。
    #[test]
    fn test_associate_sentence_only_at_segment_boundary() {
        let dict = std::sync::Arc::new(Dictionary::new());
        let user = std::sync::Arc::new(UserDict::new::<&str>(None));
        user.bump_word(
            "今天星期一",
            Some("jin'tian'xing'qi'yi"),
            Some(vec!["今天".to_string(), "星期一".to_string()]),
        );
        let mut sess = Session::new(dict, Some(user));

        // 边界：上屏「今天」→ 只给「星期一」
        sess.last_committed = Some("今天".to_string());
        sess.prev_sylls = vec!["jin".to_string(), "tian".to_string()];
        let assoc = sess.associate(&[]);
        let texts: Vec<&str> = assoc.iter().map(|c| c.text.as_str()).collect();
        assert_eq!(texts, ["星期一"], "分段边界上应给出续接段: {texts:?}");
        assert_eq!(assoc[0].syllables, "xing'qi'yi");

        // 非边界：上屏「今」→ 不得给出整词尾巴「天星期一」
        sess.last_committed = Some("今".to_string());
        sess.prev_sylls = vec!["jin".to_string()];
        let assoc = sess.associate(&[]);
        assert!(
            assoc.is_empty(),
            "未确认的分段边界不得提供整词尾巴: {:?}",
            assoc.iter().map(|c| c.text.as_str()).collect::<Vec<_>>()
        );
    }
    /// 模糊变体展开（Go expandTokenVariants）：关模糊时原样一条；开模糊时
    /// 完整音节展开、碎片保留，首条必为原路径，路径数封顶 8。
    #[test]
    fn test_expand_token_variants() {
        let tokens = vec![Token {
            text: "shi".to_string(),
            is_exact: true,
        }];
        let off = expand_token_variants(&tokens, false);
        assert_eq!(off.len(), 1);
        assert_eq!(off[0][0].text, "shi");

        let on = expand_token_variants(&tokens, true);
        assert_eq!(on[0][0].text, "shi", "首条必须是原路径");
        assert!(on.len() > 1, "模糊变体应展开出多条路径: {}", on.len());
        assert!(on.len() <= 8, "路径数封顶 8: {}", on.len());
        assert!(
            on.iter().flatten().any(|t| t.text == "si"),
            "shi 的模糊变体应含 si"
        );

        // 多音节：各音节变体做笛卡尔积（受 8 条上限约束）
        let multi = vec![
            Token {
                text: "shi".to_string(),
                is_exact: true,
            },
            Token {
                text: "shi".to_string(),
                is_exact: true,
            },
        ];
        let paths = expand_token_variants(&multi, true);
        assert!(paths.len() > 1);
        assert!(paths.len() <= 8);
        for p in &paths {
            assert_eq!(p.len(), 2, "每条路径音节数不变");
        }
    }
    /// 双拼流式集成（与 Go TestDoublePinyinSession 同口径）：逐键输入成对解码、
    /// 退格按「按键事件」整段回滚、暂存首键的退格只清暂存。
    #[test]
    fn test_shuangpin_session_stream() {
        let mut sess = create_test_session();
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));

        // 首键暂存：组成状态为空（不显示未解码的键码）
        let comp = sess.input("n", false).unwrap();
        assert!(
            comp.candidates.is_empty() && comp.input.is_empty(),
            "首键暂存应为空组成: {:?}",
            comp
        );

        let comp = sess.input("i", false).unwrap();
        assert_eq!(comp.input, "ni", "成对后输入应为解码音节");

        sess.input("h", false).unwrap();
        let comp = sess.input("k", false).unwrap();
        // 已解码音节之间由引擎插入显式分隔符（两键一对保证边界；连写可能构成另一
        // 个合法音节，如 xi+an → xian），input 与 preedit 都按真实边界切分。
        assert_eq!(comp.input, "ni'hao");
        assert_eq!(comp.preedit, "ni'hao");
        assert!(
            comp.candidates.iter().any(|c| c.text == "你好"),
            "nihao 应命中「你好」: {:?}",
            comp.candidates
        );

        // 退格：整段回滚 hao → 只剩 ni
        let comp = sess.backspace();
        assert_eq!(comp.input, "ni", "退格应整段回滚 hao");

        // 暂存首键的退格：清除暂存，输入不变
        sess.input("h", false).unwrap();
        let comp = sess.backspace();
        assert_eq!(comp.input, "ni", "暂存首键的退格只清暂存");
    }

    /// 组词中按标点：先上屏首选，再出中文标点（三端壳只转发按键）。
    #[test]
    fn test_punct_commits_top_candidate() {
        let mut sess = create_test_session();
        sess.input("nihao", false).unwrap();
        assert_eq!(sess.punct(",", false).unwrap(), "你好，");
        assert!(sess.compose().input.is_empty(), "标点后组词应结束");
    }

    /// 标点键永远出中文标点：旧实现同键连按会在「。⇄.」「，⇄,」间循环，
    /// 用户在句号后按空格/回车/点鼠标再按句号就会莫名得到英文句号。
    #[test]
    fn test_punct_never_cycles_to_ascii() {
        let mut sess = create_test_session();
        for _ in 0..4 {
            assert_eq!(sess.punct(".", false).unwrap(), "。");
            assert_eq!(sess.punct(",", false).unwrap(), "，");
        }
        // 半角是壳显式下发的宽度，不是「连按」推断出来的。
        assert_eq!(sess.punct(".", true).unwrap(), ".");
        assert_eq!(sess.punct(".", false).unwrap(), "。");
    }

    /// 无候选的残缺组词也必须保住用户敲过的字符：打 `v` 再按 `,` 不得只出「，」。
    #[test]
    fn test_punct_keeps_raw_input_without_candidates() {
        let mut sess = create_test_session();
        let comp = sess.input("v", false).unwrap();
        assert!(comp.candidates.is_empty(), "测试前提：v 无候选");
        assert_eq!(sess.punct(",", false).unwrap(), "v，");
        assert_eq!(sess.compose().input, "", "原始输入已随标点上屏");
    }

    /// 双拼暂定的半键随标点作废：否则 `m` + `.` + `a` 会拼出凭空出现的「吗」。
    #[test]
    fn test_punct_clears_shuangpin_pending() {
        let mut sess = create_test_session();
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));
        sess.input("m", false).unwrap();
        assert_eq!(sess.punct(".", false).unwrap(), "m。");
        let comp = sess.input("a", false).unwrap();
        assert!(comp.input.is_empty(), "半键不得与后续按键配对: {:?}", comp);
        assert_eq!(comp.dp_pending, "a", "a 应作为新的暂存首键");
    }

    /// 标点输出必须是**确定性**的：同一个键 + 同一个宽度永远出同一个字符，
    /// 不依赖之前的输入历史（退格/选词/会话复位/切中英都不得改变结果）。
    /// 这是用户明确要求的行为契约，任何「连按循环」式实现都会被这条测试拦住。
    #[test]
    fn test_punct_output_is_deterministic() {
        let mut sess = create_test_session();
        assert_eq!(sess.punct(".", false).unwrap(), "。");
        // 会话复位（切中英/透传/Esc 走 resetComposition）不得改变同一按键的输出。
        sess.reset_composition();
        assert_eq!(sess.punct(".", false).unwrap(), "。");
        // 上屏过内容与没上屏过内容，同一按键输出一致。
        sess.input("nihao", false).unwrap();
        assert_eq!(sess.select(0).unwrap(), "你好");
        assert_eq!(sess.punct(",", false).unwrap(), "，");
        // 连按不漂移（旧实现这里是「，,，」）。
        for _ in 0..4 {
            assert_eq!(sess.punct(",", false).unwrap(), "，", "连按不得改变输出");
        }
        // 残缺组词按标点只影响本次随标点上屏的原始输入，不改变标点本身。
        sess.input("v", false).unwrap();
        assert_eq!(sess.punct(".", false).unwrap(), "v。");
        // 唯一允许影响输出的外部输入是壳下发的宽度状态。
        assert_eq!(sess.punct(".", true).unwrap(), ".");
        assert_eq!(sess.punct(".", false).unwrap(), "。");
    }

    /// 引号配对跨组词仍然有效：`"` + 「你好」 + `"` 必须是「“你好”」。
    #[test]
    fn test_punct_quote_pairing_survives_composition() {
        let mut sess = create_test_session();
        assert_eq!(sess.punct("\"", false).unwrap(), "“");
        sess.input("nihao", false).unwrap();
        assert_eq!(sess.select(0).unwrap(), "你好");
        assert_eq!(sess.punct("\"", false).unwrap(), "”");
        assert_eq!(sess.punct("\"", false).unwrap(), "“");
    }

    /// 错拼输入不追加单字兜底（项目硬约束，Go 同口径）：lianxiagn 的候选里
    /// 不得出现只靠 rankSingleBackfill 层才会召回的冷僻同音字。
    #[test]
    fn test_typo_input_has_no_single_char_backfill() {
        let mut sess = Session::new(common_dict(), None);
        let comp = sess.input("lianxiagn", false).unwrap();
        assert!(!comp.candidates.is_empty(), "错拼输入应有纠错候选");
        assert!(
            !comp.candidates.iter().any(|c| c.text == "莲"),
            "错拼输入不得追加单字兜底层（莲 只靠兜底才会出现）: {:?}",
            comp.candidates
                .iter()
                .map(|c| c.text.as_str())
                .collect::<Vec<_>>()
        );
    }
    /// 用户词库参与组词召回（Go 同口径）：主词典没有的词，学过之后能打出来，
    /// 且候选带 from_user 标记（壳据此显示学习标记）。
    #[test]
    fn test_user_word_recall() {
        let user = std::sync::Arc::new(UserDict::new::<&str>(None));
        user.bump_word("幂等性", Some("mi deng xing"), None);
        let mut sess = Session::new(common_dict(), Some(user));
        let comp = sess.input("midengxing", false).unwrap();
        let hit = comp.candidates.iter().find(|c| c.text == "幂等性");
        assert!(
            hit.is_some(),
            "用户学过的词应出现在候选: {:?}",
            comp.candidates
                .iter()
                .map(|c| c.text.as_str())
                .collect::<Vec<_>>()
        );
        assert!(hit.unwrap().from_user, "用户词条应带 from_user 标记");
    }

    /// 整句安全（项目红线）：整句式学习记录不得作为部分输入的前缀候选——
    /// 打「今」不能出「今天星期一」；完整输入时才作为整句候选出现。
    #[test]
    fn test_user_sentence_not_prefix_candidate() {
        let user = std::sync::Arc::new(UserDict::new::<&str>(None));
        user.bump_word(
            "今天星期一",
            Some("jin tian xing qi yi"),
            Some(vec!["今天".to_string(), "星期一".to_string()]),
        );
        let mut sess = Session::new(common_dict(), Some(user));
        let comp = sess.input("jin", false).unwrap();
        assert!(
            !comp.candidates.iter().any(|c| c.text == "今天星期一"),
            "部分输入不得出现整句记录: {:?}",
            comp.candidates
                .iter()
                .map(|c| c.text.as_str())
                .collect::<Vec<_>>()
        );
        let comp = sess.input("tianxingqiyi", false).unwrap();
        assert!(
            comp.candidates.iter().any(|c| c.text == "今天星期一"),
            "完整输入应给出整句候选: {:?}",
            comp.candidates
                .iter()
                .map(|c| c.text.as_str())
                .collect::<Vec<_>>()
        );
    }

    /// 续接层同样不得把整句式学习记录当成部分输入候选：用户学完「今天星期一」
    /// 后输入 `jintianxin` / `jintianxi` / `jintianxingqiy`，整句不能出现在候选里；
    /// 完整输入仍应给出整句（守卫不能把整句能力一起删掉）。
    #[test]
    fn test_user_sentence_not_continuation_candidate() {
        let user = std::sync::Arc::new(UserDict::new::<&str>(None));
        user.bump_word(
            "今天星期一",
            Some("jin tian xing qi yi"),
            Some(vec!["今天".to_string(), "星期一".to_string()]),
        );
        for input in ["jintianxin", "jintianxi"] {
            let mut sess = Session::new(common_dict(), Some(std::sync::Arc::clone(&user)));
            let comp = sess.input(input, false).unwrap();
            let texts: Vec<&str> = comp.candidates.iter().map(|c| c.text.as_str()).collect();
            assert!(
                !texts.contains(&"今天星期一"),
                "{input}: 部分输入不得从续接层带出整句记录: {texts:?}"
            );
        }
        // 末段丢字母属于「纠错」而不是续接：整句可以作为纠错候选出现，但
        // 必须由 place_typo_fixed_position 固定在第 3 位起，绝不能顶到首选。
        let mut sess = Session::new(common_dict(), Some(std::sync::Arc::clone(&user)));
        let comp = sess.input("jintianxingqiy", false).unwrap();
        let texts: Vec<&str> = comp.candidates.iter().map(|c| c.text.as_str()).collect();
        let pos = texts.iter().position(|t| *t == "今天星期一");
        assert!(pos.map_or(true, |p| p >= 2), "整句纠错候选只能从第 3 位起: {texts:?}");
        let mut sess = Session::new(common_dict(), Some(user));
        let comp = sess.input("jintianxingqiyi", false).unwrap();
        assert!(
            comp.candidates.iter().any(|c| c.text == "今天星期一"),
            "完整输入应给出整句候选: {:?}",
            comp.candidates
                .iter()
                .map(|c| c.text.as_str())
                .collect::<Vec<_>>()
        );
    }

    /// 用户学过的普通续接词（非整句）仍要从续接层出现，防止整句守卫误伤。
    #[test]
    fn test_user_word_still_continuation_candidate() {
        let user = std::sync::Arc::new(UserDict::new::<&str>(None));
        user.bump_word("你好", Some("ni hao"), None);
        let mut sess = Session::new(common_dict(), Some(user));
        let comp = sess.input("nih", false).unwrap();
        assert!(
            comp.candidates.iter().any(|c| c.text == "你好"),
            "学过的普通续接词不应被整句守卫过滤: {:?}",
            comp.candidates
                .iter()
                .map(|c| c.text.as_str())
                .collect::<Vec<_>>()
        );

        // 2–4 音节、不在词典的用户词组不能被 infer_segs 推断成整句：
        // 冻结回放 user-continuation 依赖「你好呀」在 nihaoy 下置顶。
        let phrase_user = std::sync::Arc::new(UserDict::new::<&str>(None));
        phrase_user.bump_word("你好呀", Some("ni hao ya"), None);
        let mut sess = Session::new(common_dict(), Some(phrase_user));
        let comp = sess.input("nihaoy", false).unwrap();
        assert_eq!(
            comp.candidates.first().map(|c| c.text.as_str()),
            Some("你好呀"),
            "学过的用户词组应继续作为续接首选: {:?}",
            comp.candidates
                .iter()
                .map(|c| c.text.as_str())
                .collect::<Vec<_>>()
        );
    }
    /// 双拼：选词/渐进选词后暂存半键与按键栈必须清干净。此前半键残留会让已上屏的段
    /// 留在壳侧 marked 区不收尾，且下一个按键与旧半键配成幽灵音节（n,i,h 选「你」后
    /// 再敲 a 出「哈」）。
    #[test]
    fn test_shuangpin_selection_clears_pending_key() {
        let mut sess = Session::new(common_dict(), None);
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));
        for k in ["n", "i", "h"] {
            sess.input(k, false).unwrap();
        }
        let comp = sess.input("", false).unwrap();
        assert_eq!(comp.dp_pending, "h");
        let idx = comp.candidates.iter().position(|c| c.text == "你").unwrap();
        let rest = sess.select_prefix(idx).unwrap();
        assert!(rest.input.is_empty() && rest.dp_pending.is_empty());
        // 下一个按键是新音节的首键，不与旧 h 配对。
        let next = sess.input("a", false).unwrap();
        assert!(next.input.is_empty(), "{:?}", next.input);
        assert_eq!(next.dp_pending, "a");
    }

    /// 双拼：相邻已解码音节连写可能恰好构成另一个合法音节（zrm xi + an → xian），
    /// 引擎在音节之间插显式分隔符让切分按真实边界走，「西安」必须排首页。
    #[test]
    fn test_shuangpin_decoded_syllables_keep_boundary() {
        let mut sess = Session::new(common_dict(), None);
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));
        for k in ["x", "i", "a", "j"] {
            sess.input(k, false).unwrap();
        }
        let comp = sess.input("", false).unwrap();
        assert_eq!(comp.input, "xi'an");
        assert_eq!(comp.preedit, "xi'an");
        assert_eq!(comp.candidates[0].text, "西安", "{:?}", comp.candidates);
    }

    /// 双拼：非微软方案下 ';' 永远是标点——有暂存半键时也走 punct 语义（半键随首选
    /// 一起上屏），不再被拿去配对解码失败后整体吞掉。
    #[test]
    fn test_shuangpin_semicolon_is_punct_for_non_mspy() {
        let mut sess = Session::new(common_dict(), None);
        sess.set_shuangpin(Some(ShuangpinScheme::Zrm));
        sess.input("h", false).unwrap();
        let comp = sess.input(";", false).unwrap();
        assert!(comp.committed.ends_with('；'), "{:?}", comp.committed);
        assert!(comp.dp_pending.is_empty() && comp.input.is_empty());
        // 微软双拼的 ';' 仍是键码（l; → ling）。
        let mut mspy = Session::new(common_dict(), None);
        mspy.set_shuangpin(Some(ShuangpinScheme::Mspy));
        mspy.input("l", false).unwrap();
        let comp = mspy.input(";", false).unwrap();
        assert_eq!(comp.input, "ling");
    }

    /// 续接第二层：末音节打到一半时 3 音节以上的衍生词也要出（中国人/北京大学）。
    /// 旧实现对衍生层也要求「以 frag 开头」，第二层实际永远匹配不到。
    #[test]
    fn test_continuation_reaches_derived_syllable() {
        let dict = common_dict();
        let hits = dict.query_continuation(&["zhong"], "gu", 24);
        let words: Vec<&str> = hits.iter().map(|(i, _)| dict.entries[*i].word.as_str()).collect();
        assert!(words.contains(&"中国"), "{words:?}");
        assert!(words.contains(&"中国人"), "衍生层必须可达: {words:?}");
        let hits = dict.query_continuation(&["bei", "jing"], "d", 24);
        let words: Vec<&str> = hits.iter().map(|(i, _)| dict.entries[*i].word.as_str()).collect();
        assert!(words.contains(&"北京大学"), "{words:?}");
    }

    /// 带显式分隔符的错拼（ni'hap）也要触发纠错：生成器此前在含 `'` 的串上做编辑，
    /// 产物全被 clean-split 判否，零纠错候选。
    #[test]
    fn test_typo_correction_with_separator() {
        let dict = common_dict();
        for (input, want) in [("ni'hap", "你好"), ("zhong'gup", "中国")] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_typo_position(&comp.candidates, input, want);
        }
    }

    /// 半打词的中间态（dao'fe，正在打 dao'feng）不能被纠错劫持：中段还有孤立声母
    /// 碎片时不去分隔符生成修正串，否则 daofe 的邻键替换会造出 道德/倒戈/导热 顶掉
    /// 真正的前缀候选 刀锋。
    #[test]
    fn test_mid_typing_with_separator_not_hijacked_by_typo() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("dao'fe", false).unwrap();
        assert!(
            comp.candidates.iter().all(|c| !c.typo_fix),
            "半打词不应产生纠错候选: {:?}",
            comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect::<Vec<_>>()
        );
        assert!(
            comp.candidates.iter().any(|c| c.text == "刀锋"),
            "{:?}",
            comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect::<Vec<_>>()
        );
    }
    /// 多敲一个字母恰好拼成孤立元音音节时（xiaaban → xia|a|ban），整串能干净切分
    /// 而不走纠错，首选被拼成 下啊办。现在只补一条连击折叠修正走纠错管线（固定第 3 位）。
    #[test]
    fn test_double_tap_with_isolated_vowel_gets_collapse_fix() {
        let dict = common_dict();
        for (input, want) in [
            ("xieexie", "谢谢"),
            ("xiaaban", "下班"),
            ("geeren", "个人"),
            ("jiaage", "价格"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_typo_position(&comp.candidates, input, want);
        }
    }

    /// 反向约束：干净切分的正常输入不受连击折叠影响——`xiane` 首选仍是「限额」，
    /// 不出现任何纠错候选；非元音位置的重复（qinnai → 亲乃）没有足够手误信号，
    /// 保持原样。
    #[test]
    fn test_clean_split_not_hijacked_by_collapse() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("xiane", false).unwrap();
        assert_eq!(comp.candidates[0].text, "限额", "{:?}", comp.candidates);
        assert!(
            comp.candidates.iter().all(|c| !c.typo_fix),
            "正常干净切分不应产生纠错候选: {:?}",
            comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect::<Vec<_>>()
        );

        // `qinnai`（亲爱 漏打分隔符）现在走边界修正窄口，不再被当成「亲乃」这类假词；
        // 常规首选是单字「亲」（逐字拼 亲+爱 的正常入口），纠错项「亲爱」紧随其后。
        // 这与本测试的核心不变量一致：干净切分的正常输入（xiane）不产生任何纠错候选。
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("qinnai", false).unwrap();
        assert_ne!(
            comp.candidates[0].text, "亲乃",
            "不应把假词「亲乃」当首选: {:?}",
            comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect::<Vec<_>>()
        );
        assert!(
            comp.candidates.iter().take(6).any(|c| c.text == "亲爱" && c.typo_fix),
            "漏打分隔符的「亲爱」应在纠错候选中: {:?}",
            comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect::<Vec<_>>()
        );
    }

    /// 繁体模式下错拼提升/拼合噪声丢弃与用户词库去重（issue #147 举一反三）。
    #[test]
    fn test_traditional_typo_and_userdict_dedup() {
        let dict = common_dict();
        let user = Arc::new(UserDict::new::<&str>(None));
        user.bump_word("畫蛇添足", Some("hua'she'tian'zu"), None);
        let mut sess = Session::new(Arc::clone(&dict), Some(user));
        sess.set_traditional(true);

        let comp = sess.input("zhezhogn", false).unwrap();
        assert_eq!(comp.candidates[0].text, "這種", "繁体 zhezhogn 应首选「這種」: {comp:?}");

        sess.reset();
        let comp = sess.input("hua'she'tian'zu", false).unwrap();
        let count = comp
            .candidates
            .iter()
            .filter(|c| c.text == "畫蛇添足")
            .count();
        assert_eq!(count, 1, "用户词与转繁词条不得重复展示: {:?}", comp.candidates);
        assert!(comp.candidates[0].from_user);
    }
    /// 整句组合的段尾不再套「右重心」偏置：句尾单字虚词（了/吧）的路径必须可达，
    /// 且自然分段（一起+吃饭）压住单字堆（一+启齿+反霸）。
    #[test]
    fn test_sentence_composition_prefers_natural_tail() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("womenyiqichifanba", false).unwrap();
        assert_eq!(comp.candidates[0].text, "我们一起吃饭吧", "{:?}", comp.candidates);
        assert!(
            !comp.candidates.iter().take(2).any(|c| c.text.contains("启齿") || c.text.contains("反霸")),
            "自然分段必须压住单字堆: {:?}",
            comp.candidates.iter().take(4).map(|c| c.text.as_str()).collect::<Vec<_>>()
        );

        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("wochifanle", false).unwrap();
        assert_eq!(comp.candidates[0].text, "我吃饭了", "{:?}", comp.candidates);
    }
    /// 候选优先级：完整消费输入的候选（含词段拼接）排在「只吃下一部分输入」的词之前。
    /// changshuru 下「常数」(chang'shu) 只覆盖两个音节，不能压住吃完三个音节的「长输入」。
    #[test]
    fn test_full_consumption_ranks_before_partial_word() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("changshuru", false).unwrap();
        let texts: Vec<&str> = comp.candidates.iter().map(|c| c.text.as_str()).collect();
        let full = texts.iter().position(|t| *t == "长输入").expect("应出「长输入」");
        let partial = texts.iter().position(|t| *t == "常数").expect("应出「常数」");
        assert!(
            full < partial,
            "完整消费输入的组合应先于只吃下一部分的词: {texts:?}"
        );
        assert!(full < PAGE_SIZE, "必须在首页可达: {texts:?}");
    }
    /// 连击折叠与相邻互换同为单点编辑，置信度必须同级：wojintiianqugongsi 下
    /// 互换串 ti↔it 与折叠串 ii→i 修出的是同一个串，但此前折叠 +30、互换 +50，
    /// 互换标签的 DP 产物「我机你天区公司」以 332 压过折叠串的「我今天去公司」318。
    #[test]
    fn test_collapse_and_transpose_bonus_parity() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("wojintiianqugongsi", false).unwrap();
        assert_eq!(
            comp.candidates[0].text, "我今天去公司",
            "折叠串的组合候选不得被互换串的 DP 产物压住: {:?}",
            comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect::<Vec<_>>()
        );
        assert!(comp.candidates[0].typo_fix, "应为纠错候选");
    }

    /// 漏打分隔符的边界修正窄口：qinnai（亲爱 qin'ai）被切成 qin|nai，折叠后的
    /// qinai 恰好以重复字母为音节边界；词频判据（折叠整词 ≥ 原整词 × 2）挡住
    /// 天然含 XX 连写的真实词，零误翻转。
    #[test]
    fn test_collapse_boundary_fix_gets_syllable_word() {
        let dict = common_dict();
        for (input, want) in [
            ("qinnai", "亲爱"),
            ("cunnan", "存案"),
            ("chennai", "尘埃"),
            ("fanggan", "方案"),
            ("cannan", "惨案"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert!(
                comp.candidates.iter().take(6).any(|c| c.text == want),
                "{input}: 首页应含「{want}」: {:?}",
                comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect::<Vec<_>>()
            );
        }
    }

    /// 反向约束：拼音天然含 XX 连写的高频真实词首选必须不变（误伤红线）。
    #[test]
    fn test_natural_xx_words_keep_top_choice() {
        let dict = common_dict();
        for (input, want) in [
            ("diannao", "电脑"),
            ("yinggai", "应该"),
            ("xianggang", "香港"),
            ("liangge", "两个"),
            ("nenggou", "能够"),
            ("zhengge", "整个"),
            ("kunnan", "困难"),
            ("guanggao", "广告"),
            ("ganggang", "刚刚"),
            ("yunnan", "云南"),
            ("fengge", "风格"),
        ] {
            let mut sess = Session::new(Arc::clone(&dict), None);
            let comp = sess.input(input, false).unwrap();
            assert_eq!(
                comp.candidates[0].text, want,
                "{input}: 天然含 XX 连写的真实词首选不得被折叠规则改变: {:?}",
                comp.candidates.iter().take(4).map(|c| c.text.as_str()).collect::<Vec<_>>()
            );
        }
    }

    /// 多敲长串（tamennlaile → 他们来了）：整词命中「他们」只吃 2/4 音节，
    /// 不得挡掉吃满 4 音节的组合「他们来了」；折叠串需压过替换串的「他们那离了」。
    #[test]
    fn test_long_dup_gets_full_sentence_phrase() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("tamennlaile", false).unwrap();
        let texts: Vec<&str> = comp
            .candidates
            .iter()
            .take(6)
            .map(|c| c.text.as_str())
            .collect();
        assert!(
            texts.contains(&"他们来了"),
            "首页应含「他们来了」: {texts:?}"
        );
        assert!(
            comp.candidates
                .iter()
                .take(6)
                .any(|c| c.text == "他们来了" && c.typo_fix),
            "应为纠错候选"
        );
    }

    /// 反向约束：折叠加权不得过头——`chagnshuru`（gn→ng 归位）的首选语义不变，
    /// 「长输入」仍须在首页（此前 +80 时被误删串 `chanshuru` 的「产输入」挤掉）。
    #[test]
    fn test_transposition_fix_keeps_sentence_phrase() {
        let dict = common_dict();
        let mut sess = Session::new(Arc::clone(&dict), None);
        let comp = sess.input("chagnshuru", false).unwrap();
        let texts: Vec<&str> = comp.candidates.iter().take(6).map(|c| c.text.as_str()).collect();
        assert!(texts.contains(&"长输入"), "首页应含「长输入」: {texts:?}");
    }
}
