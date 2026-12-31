//! 拼音匹配流水线：预处理（纠错策略与输入形态）与排序分层（完全消耗优先）。
//!
//! 五阶段职责边界：
//!   1. 预处理（`analyze_preprocess`）：规范化视图、判定原串是否可信、决定纠错是
//!      主路径（PrimaryFix：反序/错串/连击折叠）、打字中间态补充（TailOrMidInitial）
//!      还是不启用（None）。
//!   2. 分词（`syllable::tokenize_pinyin_budgeted` / `partial_tail_splits`）：
//!      对原串与纠错目标分别切分音节。
//!   3. 匹配召回（`session.rs`）：按通道查库并给候选打不可混淆的来源标记
//!      （`Candidate::fuzzy_only` 标记纯模糊音变体命中、`Candidate::typo_fix` 标记纠错命中）。
//!   4. 排序分层（本模块 `sort_ranked`）：按「等长全消耗 / 延长全消耗 / 简拼全消耗」
//!      严格优先于未完全消耗词的原则分层；同一层内再按来源（用户 > 内置）与 rank/得分排序。
//!   5. 后处理（`session.rs`）：词典词组封顶、单字分页交织与预编辑。

use super::{Candidate, ComposeShape};
use crate::syllable::{self, Token};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) enum TypoPolicy {
    None,
    TailOrMidInitial,
    PrimaryFix,
    /// 连击折叠修正（qinnai → qinai）：紧随首组原串全消耗词（最多 2 个）之后。
    CollapseFix,
}

pub(crate) struct PreprocessPlan {
    pub typo_policy: TypoPolicy,
}

pub(crate) fn analyze_preprocess(
    _input_plain: &str,
    shape: &ComposeShape,
    collapse_fix: Option<&str>,
    has_near_full_fix: bool,
) -> PreprocessPlan {
    let primary = shape.mistake_input
        || shape.typo_suspicious
        || (has_near_full_fix && shape.tail_suspicious);
    let typo_policy = if primary {
        TypoPolicy::PrimaryFix
    } else if collapse_fix.is_some() {
        TypoPolicy::CollapseFix
    } else if shape.tail_suspicious || shape.mid_suspicious {
        TypoPolicy::TailOrMidInitial
    } else {
        TypoPolicy::None
    };
    PreprocessPlan { typo_policy }
}

/// 完全消耗的三种判定结果（排序与单测共用的唯一实现）：
///   3 = 等长全消耗：候选音节字母序列与输入字母序列完全一致（shiji → shi'ji、
///       henan 下 he'nan 与 hen'an 字母序列相同均算等长全消耗）。
///   2 = 延长全消耗：候选音节把输入对应块吃完且末音节延长（zhonggu → zhong'guo、
///       yixiaz → yi'xia'zi、womend → wo'men'de），且不多跨音节块。
///   1 = 简拼/混拼全消耗：声母/碎片与候选音节一一对应（zg → zhong'guo）。
///   0 = 未完全消耗。
fn kind_for_blocks(blocks: &[String], cand_syllables: &str, best_pat: &[Token]) -> Option<u8> {
    if blocks.is_empty() || blocks.len() != best_pat.len() {
        return None;
    }
    let sylls: Vec<&str> = cand_syllables.split('\'').collect();
    if sylls.len() != blocks.len() || sylls.iter().any(|s| s.is_empty()) {
        return None;
    }
    let n = sylls.len();
    let mut all_exact = true;
    let mut has_mid_init = false;
    for i in 0..n {
        let canon = syllable::canonical_syllable(sylls[i]);
        let blk_canon = syllable::canonical_syllable(&blocks[i]);
        if i + 1 < n {
            let exact_eq =
                canon.as_ref() == blocks[i].as_str() || canon.as_ref() == blk_canon.as_ref();
            let init_prefix = !best_pat[i].is_exact
                && sylls[i].starts_with(&blocks[i])
                && blocks[i].len() < sylls[i].len();
            if !exact_eq && !init_prefix {
                return None;
            }
            if init_prefix {
                has_mid_init = true;
                all_exact = false;
            }
        } else {
            if canon.as_ref() == blk_canon.as_ref() || sylls[i] == blocks[i] {
            } else if sylls[i].starts_with(&blocks[i]) {
                all_exact = false;
            } else {
                return None;
            }
        }
    }
    Some(if has_mid_init {
        1
    } else if all_exact {
        3
    } else {
        2
    })
}

pub(crate) fn full_consume_kind(
    input_plain: &str,
    syllables: &str,
    layouts: &[(Vec<String>, Vec<Token>)],
) -> u8 {
    if input_plain.is_empty() {
        return 0;
    }
    if syllables
        .split('\'')
        .map(|s| syllable::canonical_syllable(s).into_owned())
        .collect::<String>()
        == input_plain
    {
        return 3;
    }
    let mut best = 0u8;
    for (blocks, toks) in layouts {
        let has_init = toks.iter().any(|t| !t.is_exact);
        let k = if has_init {
            kind_for_blocks(blocks, syllables, toks).unwrap_or_else(|| {
                let sylls: Vec<&str> = syllables.split('\'').collect();
                if sylls.len() != toks.len() {
                    0
                } else {
                    let ok = toks.iter().zip(&sylls).all(|(t, s)| {
                        if t.is_exact {
                            syllable::canonical_syllable(&t.text).as_ref() == *s
                        } else {
                            !t.text.is_empty() && s.starts_with(&t.text)
                        }
                    });
                    if ok {
                        1
                    } else {
                        0
                    }
                }
            })
        } else {
            kind_for_blocks(blocks, syllables, toks).unwrap_or(0)
        };
        if k == 3 {
            return 3;
        }
        if k > best {
            best = k;
        }
    }
    best
}

/// 排序条目：Candidate、得分、召回层级 rank、纯模糊音命中、纠错元数据
/// （修正串长, 近邻, 是否组合, 是否反序归位修正）。
pub(crate) type RankItem = (Candidate, i32, i32, bool, Option<(usize, bool, bool, bool)>);

pub(crate) struct RankCtx {
    pub input_plain: String,
    pub block_layouts: Vec<(Vec<String>, Vec<Token>)>,
    pub shape: ComposeShape,
    pub plan: PreprocessPlan,
    pub has_full_exact_real: bool,
}

impl RankCtx {
    pub fn new(
        input_plain: String,
        patterns: &[Vec<Token>],
        alt_blocks: Vec<Vec<String>>,
        shape: ComposeShape,
        plan: PreprocessPlan,
        items: &[RankItem],
    ) -> Self {
        let best_pat = patterns
            .iter()
            .min_by_key(|p| p.len())
            .cloned()
            .unwrap_or_default();
        let mut layouts: Vec<(Vec<String>, Vec<Token>)> = Vec::new();
        layouts.push((best_pat.iter().map(|t| t.text.clone()).collect(), best_pat));
        for b in alt_blocks {
            let toks: Vec<Token> = b
                .iter()
                .map(|s| Token {
                    text: s.clone(),
                    is_exact: crate::syllable::is_syllable(s),
                })
                .collect();
            layouts.push((b, toks));
        }
        let has_full_exact_real = items.iter().any(|it| {
            let (c, _, _, is_fuzzy, _) = it;
            !c.typo_fix
                && !*is_fuzzy
                && c.tag != super::RecallTag::Composition
                && matches!(
                    full_consume_kind(&input_plain, &c.syllables, &layouts),
                    2 | 3
                )
        });
        Self {
            input_plain,
            block_layouts: layouts,
            shape,
            plan,
            has_full_exact_real,
        }
    }

    pub(crate) fn kind(&self, syllables: &str) -> u8 {
        full_consume_kind(&self.input_plain, syllables, &self.block_layouts)
    }
}

pub(crate) fn candidate_tier(item: &RankItem, ctx: &RankCtx) -> u8 {
    use super::RecallTag as T;
    let (c, _, _, is_fuzzy, _meta) = item;

    if c.typo_fix || c.tag == T::Typo {
        // 只有被 promote_typo_corrections / promote_typo_compositions 真正提升过的
        // 高置信度纠错（rank 被置为 RANK_EXACT）才允许进入主排序；非近邻替换等低置信度
        // 兜底留到末尾，否则 hoa 的「后」(非近邻 a→u) 会凭词频压过换位修正得到的「好」。
        // 注意不能按 rank < RANK_TYPO_FIX 判断：未提升的纠错候选也可能被回退通道并入而
        // 降 rank（如「后」rank=5），但其纠错置信度仍然低。
        let promoted = item.2 == super::RANK_EXACT;
        return match ctx.plan.typo_policy {
            TypoPolicy::PrimaryFix => {
                if !promoted {
                    12
                } else if ctx.has_full_exact_real {
                    7
                } else {
                    0
                }
            }
            TypoPolicy::CollapseFix => 3,
            // 打字中间态的高置信度补充纠错与原串其它多字回退词组同层（tier 8）按分数竞争：
            // hello 下「合理」(54) 压过纠错「河洛」(1)；nceshici 下「测试词」(99) 压过「女厕」(15)。
            // 未获提升的低置信度兜底（非近邻替换等）不得参与这段竞争，留到末尾。
            TypoPolicy::TailOrMidInitial => {
                if promoted {
                    8
                } else {
                    12
                }
            }
            TypoPolicy::None => 10,
        };
    }

    if *is_fuzzy {
        // 模糊音补充词排在原串全消耗与原串续接/回退词之后，不占满词组封顶配额。
        return 10;
    }

    if c.from_user && c.tag == T::Continuation {
        return if ctx.plan.typo_policy == TypoPolicy::PrimaryFix && ctx.has_full_exact_real {
            5
        } else {
            1
        };
    }

    let kind = if c.tag == T::Composition {
        0
    } else {
        ctx.kind(&c.syllables)
    };

    if kind == 3 {
        return if c.from_user { 1 } else { 2 };
    }
    if kind == 2 {
        return if c.from_user {
            1
        } else if ctx.plan.typo_policy == TypoPolicy::CollapseFix {
            2
        } else {
            3
        };
    }

    if c.tag == T::Composition {
        if !ctx.has_full_exact_real && ctx.kind(&c.syllables) != 0 {
            return 4;
        }
        return 12;
    }

    if kind == 1 {
        return 5;
    }

    if c.from_user && c.tag != T::SingleBackfill {
        return 5;
    }

    match c.tag {
        T::Exact | T::Initials | T::ContinuationLead => 6,
        T::Continuation | T::Prefix => 9,
        T::Backoff => {
            if c.text.chars().count() >= 2 {
                // 严格吃到输入开头连续字母的回退词组（今天之于 jintianxingqiy）排在补充纠错之前；
                // 其它多字回退词组与补充纠错同层（tier 8）按 rank/score 竞争。
                if ctx.plan.typo_policy == TypoPolicy::TailOrMidInitial
                    && ctx.input_plain.starts_with(&c.syllables.replace('\'', ""))
                {
                    return 7;
                }
                return 8;
            }
            // 回退命中的单字排在多字词组之后（首页纯词组）。
            11
        }
        T::SingleBackfill => 11,
        T::Typo | T::Composition => 10,
    }
}

pub(crate) fn sort_ranked(mut items: Vec<RankItem>, ctx: &RankCtx) -> Vec<(Candidate, i32, i32)> {
    use std::cmp::Ordering;
    let input_segs = ctx.shape.input_segs;
    let max_input_segs = ctx.shape.max_input_segs;
    let input_has_initials = ctx.shape.input_has_initials;

    items.sort_by(|a, b| {
        let ta = candidate_tier(a, ctx);
        let tb = candidate_tier(b, ctx);
        if ta != tb {
            return ta.cmp(&tb);
        }
        if ta == 8 && a.1 != b.1 {
            // 打字中间态层（tier 8）混合两类候选：原串自身命中的多字回退词组与
            // 补充纠错（promoted typo）。整层统一以词频得分优先（同一主键才满足全序）：
            // 不能只在「一方是纠错」时改比 score，那会与同类之间的 rank 比较形成
            // a<b<c<a 的环，触发标准库 total order 检查 panic。
            return b.1.cmp(&a.1);
        }
        if max_input_segs > 0 && !input_has_initials {
            let a_n = a.0.syllables.split('\'').count() as i32;
            let b_n = b.0.syllables.split('\'').count() as i32;
            let a_over = a_n > max_input_segs || (!a.0.from_user && a_n > input_segs);
            let b_over = b_n > max_input_segs || (!b.0.from_user && b_n > input_segs);
            if a_over != b_over {
                return if a_over {
                    Ordering::Greater
                } else {
                    Ordering::Less
                };
            }
        }
        // 纠错候选同层内直接按分数排序（分数已包含折叠/互换/组合置信度加权与词频）。
        if a.0.from_user != b.0.from_user {
            return if a.0.from_user {
                Ordering::Less
            } else {
                Ordering::Greater
            };
        }
        if a.2 != b.2 {
            return a.2.cmp(&b.2);
        }
        if a.1 != b.1 {
            return b.1.cmp(&a.1);
        }
        if a.0.text.len() != b.0.text.len() {
            return a.0.text.len().cmp(&b.0.text.len());
        }
        a.0.text.cmp(&b.0.text)
    });
    items.into_iter().map(|(c, s, r, _, _)| (c, s, r)).collect()
}

#[cfg(test)]
mod tests;
