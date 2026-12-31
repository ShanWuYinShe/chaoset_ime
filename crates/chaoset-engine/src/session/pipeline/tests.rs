use super::*;

fn layouts_for(input: &str) -> Vec<(Vec<String>, Vec<Token>)> {
    let pats = syllable::tokenize_pinyin(input);
    let best = pats.into_iter().min_by_key(|p| p.len()).unwrap_or_default();
    vec![(best.iter().map(|t| t.text.clone()).collect(), best)]
}

#[test]
fn full_consume_kinds_cover_both_cases_and_reject_partials_or_fuzzy() {
    let k = |input: &str, syl: &str| full_consume_kind(input, syl, &layouts_for(input));
    assert_eq!(k("shiji", "shi'ji"), 3);
    assert_eq!(k("henan", "he'nan"), 3);
    assert_eq!(k("henan", "hen'an"), 3);
    assert_eq!(k("hang", "hang"), 3);
    assert_eq!(k("zhonggu", "zhong'guo"), 2);
    assert_eq!(k("yixiaz", "yi'xia'zi"), 2);
    assert_eq!(k("womend", "wo'men'de"), 2);
    assert_eq!(k("jint", "jin'tian"), 2);
    assert_eq!(k("zg", "zhong'guo"), 1);
    assert_eq!(k("yixiaz", "yi'xia"), 0);
    assert_eq!(k("shiji", "si'ji"), 0);
    assert_eq!(k("hzong", "hui'zong"), 1); // 非末声母碎片属于简拼，不压纠错主路径
}

#[test]
fn tier8_mixed_typo_comparator_is_total_order() {
    use super::super::RecallTag;
    let input = "helo";
    let patterns = syllable::tokenize_pinyin(input);
    let shape = ComposeShape {
        tail_suspicious: true,
        ..Default::default()
    };
    let plan = PreprocessPlan {
        typo_policy: TypoPolicy::TailOrMidInitial,
    };
    let cand = |text: &str, syl: &str, score: i32, typo: bool, tag: RecallTag| Candidate {
        text: text.to_string(),
        syllables: syl.to_string(),
        score,
        from_user: false,
        typo_fix: typo,
        fuzzy_only: false,
        tag,
    };
    // 混合层三元素曾构成「typo 与非 typo 比 score、非 typo 之间比 rank」的循环，
    // 旧比较器违反全序导致标准库 panic：现在整层统一按 score 排序，天然全序。
    let items: Vec<RankItem> = vec![
        (
            cand("合理", "he'li", 50, true, RecallTag::Typo),
            50,
            0,
            false,
            None,
        ),
        (
            cand("河流", "he'liu", 40, false, RecallTag::Backoff),
            40,
            0,
            false,
            None,
        ),
        (
            cand("合力", "he'li", 60, false, RecallTag::Backoff),
            60,
            1,
            false,
            None,
        ),
    ];
    let ctx = RankCtx::new(
        input.to_string(),
        &patterns,
        Vec::new(),
        shape,
        plan,
        &items,
    );
    let sorted = sort_ranked(items, &ctx);
    let texts: Vec<&str> = sorted.iter().map(|(c, _, _)| c.text.as_str()).collect();
    assert_eq!(texts, vec!["合力", "合理", "河流"]);
}
