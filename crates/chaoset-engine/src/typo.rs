//! 错拼修正的「按已有词切分」分词 DP（对齐 Go typo_dp.go）。
//!
//! 用户输入长拼音时经常打错一两个字母（chagnshuru → changshuru、
//! tuzhogng → tuzhong）；正确拼写时也可能整串在词库里没有单条词条，但能切成
//! 已有词（changshuru → 长输入、tuzhong → 图中）。这里对音节序列做 DP，把
//! 整串切成「已存在的词」序列：
//!   - 错拼修正路径：作为纠错组合候选（typo_fix 标记，选中即整串消费）；
//!   - 正常输入路径：作为低层组合候选（`RANK_COMPOSITION` 层，见
//!     `session.rs::add_composition_candidates`）。
//!
//! 硬边界：每一段都必须在词典里真实存在，不造词；整词本身存在的组合
//! （如「你好」= 你+好 恰好是词条）直接跳过，避免把整词候选加上分段、改变
//! 学习语义。

use crate::dict::Dictionary;
use crate::syllable::Token;
use crate::{SearchBudget, MAX_SEARCH_STEPS};

// ── DP 常量（Go typo_dp.go 逐值移植）────────────────────────────
/// 多字词每多一个音节的奖励：鼓励把长段当作一个已有的多字词，而不是拆成
/// 更碎的组合。刻意小于「一个普通词的词量级」——纠错组合候选只能与其他
/// 候选同层竞争，不能靠奖励虚高把正常候选挤掉。
const TYPO_DP_WORD_BONUS: i32 = 40;
/// 每多一个切分段的小惩罚：同等词频下分得越少越可信。
const TYPO_DP_SEGMENT_PENALTY: i32 = 25;
/// 单字分段的额外惩罚：单字拼接的置信度低于成词。
const TYPO_DP_SINGLE_PENALTY: i32 = 15;
/// 「末段是多字词」的奖励：中文词组通常是右重心的。
const TYPO_DP_TAIL_WORD_BONUS: i32 = 40;
/// 对应地惩罚以单字收尾的切分。
const TYPO_DP_TAIL_SINGLE_PENALTY: i32 = 20;
/// 限制参与 DP 的音节数：错拼场景输入不会太长，超长串组合数爆炸且价值低。
const TYPO_DP_MAX_SYLLABLES: usize = 12;
/// 每个位置保留的最优路径数（按累计得分截断）。截断带滞回：位置路径数超过
/// `MAX_STATES * 4` 才排序截回 `MAX_STATES`，避免每个 (i, j) 都整段重排。
const TYPO_DP_MAX_STATES: usize = 24;
/// 一个词最多占用的音节数。
const TYPO_DP_MAX_SPAN: usize = 6;

/// DP 中的一个「词段」：词典里精确存在的一条词。
#[derive(Debug, Clone)]
pub struct PhraseSpan {
    pub word: String,
    pub syllables: Vec<String>,
    pub freq: i32,
}

/// DP 的部分切分结果。
#[derive(Debug, Clone, Default)]
struct PhrasePath {
    words: Vec<String>,
    syllables: Vec<String>,
    score: i32,
}

/// 把完整音节序列切成已有词序列，返回组合候选（Go composedPhraseEntries）。
/// tokens 必须是纯完整音节；任一段不是完整音节时返回空（不造词）。
///
/// `sentence_mode`（整句组合路径）不套用段尾偏置（尾段多字词 +40 / 尾段单字 −20）：
/// 那组常量服务纠错路径的「中文词组右重心」假设；整句的末段恰恰常是单字虚词
///（吧/了/吗），带偏置会系统性拒绝自然句尾——womenyiqichifanba 会因尾段「吧」被
///「我们一启齿反霸」压住。其余常量（成词奖励/分段惩罚/单字惩罚）两条路径共用。
pub fn composed_phrase_entries(
    dict: &Dictionary,
    tokens: &[Token],
    max_results: usize,
    sentence_mode: bool,
) -> Vec<PhraseSpan> {
    let mut budget = SearchBudget::new(MAX_SEARCH_STEPS);
    composed_phrase_entries_budgeted(dict, tokens, max_results, sentence_mode, &mut budget)
}

pub(crate) fn composed_phrase_entries_budgeted(
    dict: &Dictionary,
    tokens: &[Token],
    max_results: usize,
    sentence_mode: bool,
    budget: &mut SearchBudget,
) -> Vec<PhraseSpan> {
    let n = tokens.len();
    if n < 2 || n > TYPO_DP_MAX_SYLLABLES {
        return Vec::new();
    }
    if tokens.iter().any(|t| !t.is_exact) {
        return Vec::new();
    }
    let max_results = if max_results == 0 { 4 } else { max_results };
    let syll_text: Vec<String> = tokens.iter().map(|t| t.text.clone()).collect();

    // span(i, j) 缓存：把 syll_text[i..j] 当作一个词查询
    let mut span_cache: std::collections::HashMap<(usize, usize), Vec<PhraseSpan>> =
        std::collections::HashMap::new();
    let mut span = |i: usize, j: usize, budget: &mut SearchBudget| -> Vec<PhraseSpan> {
        if let Some(got) = span_cache.get(&(i, j)) {
            return got.clone();
        }
        let limit = if j - i == 1 { 8 } else { 4 };
        let mut out: Vec<PhraseSpan> = Vec::new();
        let mut seen: std::collections::HashSet<String> = std::collections::HashSet::new();
        let sylls: Vec<&str> = syll_text[i..j].iter().map(|s| s.as_str()).collect();
        for e in dict.exact_words_budgeted(&sylls, budget) {
            if e.word.is_empty() || !seen.insert(e.word.clone()) {
                continue;
            }
            out.push(PhraseSpan {
                word: e.word.clone(),
                syllables: e.syllables.clone(),
                freq: e.freq as i32,
            });
        }
        // 词频降序、同频字典序（Go 同款稳定排序口径）
        out.sort_by(|a, b| b.freq.cmp(&a.freq).then(a.word.cmp(&b.word)));
        out.truncate(limit);
        span_cache.insert((i, j), out.clone());
        out
    };

    // states[j] = 到达位置 j 的若干最优路径
    let mut states: Vec<Vec<PhrasePath>> = vec![Vec::new(); n + 1];
    states[0] = vec![PhrasePath::default()];
    'search: for i in 0..n {
        if !budget.tick() {
            break;
        }
        if states[i].is_empty() {
            continue;
        }
        let max_j = (i + TYPO_DP_MAX_SPAN).min(n);
        // states[i] 在整个 j 循环里只读（写的是 states[j], j > i）：克隆一次提到
        // 循环外，不要每个 span 位置都深拷贝一份 Vec<PhrasePath>（长错拼串的键路径热点）。
        let base_states = states[i].clone();
        for j in (i + 1)..=max_j {
            if !budget.tick() {
                break 'search;
            }
            let spans = span(i, j, budget);
            if spans.is_empty() {
                continue;
            }
            for st in &base_states {
                for sp in &spans {
                    if !budget.tick() {
                        break 'search;
                    }
                    let mut np = PhrasePath {
                        words: st.words.clone(),
                        syllables: st.syllables.clone(),
                        score: st.score
                            + sp.freq
                            + TYPO_DP_WORD_BONUS * (sp.syllables.len() as i32 - 1),
                    };
                    np.words.push(sp.word.clone());
                    np.syllables.extend(sp.syllables.iter().cloned());
                    if sp.syllables.len() == 1 {
                        np.score -= TYPO_DP_SINGLE_PENALTY;
                    }
                    if !st.words.is_empty() {
                        np.score -= TYPO_DP_SEGMENT_PENALTY;
                    }
                    if j == n && !sentence_mode {
                        if sp.syllables.len() > 1 {
                            np.score += TYPO_DP_TAIL_WORD_BONUS;
                        } else {
                            np.score -= TYPO_DP_TAIL_SINGLE_PENALTY;
                        }
                    }
                    states[j].push(np);
                }
            }
            if states[j].len() > TYPO_DP_MAX_STATES * 4 {
                states[j].sort_by(|a, b| b.score.cmp(&a.score));
                states[j].truncate(TYPO_DP_MAX_STATES);
            }
        }
    }

    let mut filtered: Vec<PhrasePath> = Vec::new();
    let mut seen_text: std::collections::HashSet<String> = std::collections::HashSet::new();
    for p in states[n].iter() {
        if p.words.len() < 2 {
            continue; // 单段 = 整词，常规 typo 整词查询已覆盖
        }
        let word = p.words.join("");
        if !seen_text.insert(word.clone()) {
            continue;
        }
        // 整词本身在词库里存在时跳过：常规 typo 查询会以整词候选给出，
        // 绝不能在这里给它补分段（会改变上屏学习语义）。
        let syll_refs: Vec<&str> = p.syllables.iter().map(|s| s.as_str()).collect();
        if dict.contains_word_budgeted(&word, &syll_refs, budget) {
            continue;
        }
        if budget.is_exhausted() {
            break;
        }
        filtered.push(p.clone());
    }
    filtered.sort_by(|a, b| {
        b.score
            .cmp(&a.score)
            .then(a.words.len().cmp(&b.words.len()))
            .then(a.words.join("").cmp(&b.words.join("")))
    });
    filtered.truncate(max_results);
    filtered
        .into_iter()
        .map(|p| PhraseSpan {
            word: p.words.join(""),
            syllables: p.syllables.clone(),
            freq: p.score,
        })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::dict::WordEntry;

    fn test_dict() -> Dictionary {
        let mut dict = Dictionary::new();
        for (word, pinyin, freq) in [
            ("我们", "wo'men", 82u32),
            ("一起", "yi'qi", 68),
            ("吃饭", "chi'fan", 53),
            ("把", "ba", 49),
            ("吧", "ba", 41),
            ("启齿", "qi'chi", 21),
            ("反霸", "fan'ba", 20),
            ("一", "yi", 92),
        ] {
            dict.insert(WordEntry {
                word: word.to_string(),
                syllables: pinyin.split('\'').map(|s| s.to_string()).collect(),
                freq,
            });
        }
        dict.sort_nodes();
        dict
    }

    fn tokens_of(dict: &Dictionary, input: &str) -> Vec<Token> {
        dict.exact_words(&[]);
        input
            .split('\'')
            .map(|s| Token {
                text: s.to_string(),
                is_exact: true,
            })
            .collect()
    }

    /// 整句组合（sentence_mode）不套段尾偏置：尾段单字虚词「吧」的路径
    /// 必须压住「启齿+反霸」这类高词频单字堆——womenyiqichifanba 的自然切分
    /// 是 我们+一起+吃饭+吧，不是 我们+一+启齿+反霸。
    #[test]
    fn test_sentence_mode_ignores_tail_bias() {
        let dict = test_dict();
        let tokens = tokens_of(&dict, "wo'men'yi'qi'chi'fan'ba");
        let sentence = composed_phrase_entries(&dict, &tokens, 4, true);
        // 一起+吃饭 的自然分段必须压住 一+启齿+反霸 的单字堆；「把 vs 吧」是同音
        // 虚词歧义，纯词典词频分不出先后（需要语言模型），不在此断言。
        assert_eq!(sentence[0].word, "我们一起吃饭把", "{sentence:?}");
        assert!(
            !sentence.iter().take(2).any(|e| e.word.contains("启齿")),
            "自然句尾不得被单字堆压住: {sentence:?}"
        );

        // 纠错路径（sentence_mode=false）保留右重心偏置：尾段「吧」被惩罚，
        // 「启齿+反霸」类尾段成词的路径排前——两条路径口径不同是有意为之。
        let typo = composed_phrase_entries(&dict, &tokens, 4, false);
        assert_ne!(
            sentence[0].word, typo[0].word,
            "两种模式的段尾偏置应产生不同排序: sentence={sentence:?} typo={typo:?}"
        );
    }

    #[test]
    fn test_composed_phrase_search_stops_at_budget() {
        let dict = test_dict();
        let tokens = tokens_of(&dict, "wo'men'yi'qi'chi'fan'ba");
        let mut budget = SearchBudget::new(1);
        let got = composed_phrase_entries_budgeted(&dict, &tokens, 4, true, &mut budget);
        assert!(got.is_empty());
        assert!(budget.is_exhausted());
        assert_eq!(budget.remaining(), 0);
    }
}
