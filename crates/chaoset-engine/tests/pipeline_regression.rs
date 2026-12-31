//! 五阶段流水线（预处理 → 分词 → 匹配 → 排序）与完全消耗优先的端到端双向回归。

use std::sync::Arc;

use chaoset_engine::{Dictionary, Session};

fn load_dict() -> Arc<Dictionary> {
    let path = concat!(env!("CARGO_MANIFEST_DIR"), "/../../data/dict_common.tsv");
    let mut dict = Dictionary::new();
    dict.load_tsv(path).expect("加载内置词库失败");
    Arc::new(dict)
}

fn top_words(sess: &mut Session, input: &str, n: usize) -> Vec<String> {
    sess.reset();
    let mut comp = sess.input(input, false).expect("input 失败");
    let mut out: Vec<String> = comp.candidates.iter().map(|c| c.text.clone()).collect();
    while comp.page + 1 < comp.page_count && out.len() < n {
        comp = sess.next_page();
        out.extend(comp.candidates.iter().map(|c| c.text.clone()));
    }
    out.truncate(n);
    out
}

#[test]
fn fuzzy_never_outranks_exact_pinyin_and_has_no_ln_or_fh() {
    let dict = load_dict();
    for fuzzy in [true, false] {
        let mut s = Session::new(Arc::clone(&dict), None);
        s.set_fuzzy(fuzzy);
        let top = top_words(&mut s, "li", 6);
        assert_eq!(
            top[0], "里",
            "fuzzy={fuzzy}: li 首选应是「里」而不是「你」: {top:?}"
        );
        assert!(
            !top[..4].iter().any(|w| w == "你"),
            "li 前 4 不应混入 n 音「你」: {top:?}"
        );

        let top = top_words(&mut s, "hang", 6);
        assert!(
            top.iter().take(3).any(|w| w == "航" || w == "杭"),
            "hang 前三应有 hang 词: {top:?}"
        );
        assert!(
            !top[..4].iter().any(|w| w == "反" || w == "放" || w == "方"),
            "hang 不得混入 f 音: {top:?}"
        );

        let top = top_words(&mut s, "shiji", 6);
        assert!(
            !top.contains(&"司机".to_string()),
            "前 6 不应混入 si 音「司机」: {top:?}"
        );
        let top_all = top_words(&mut s, "shiji", 40);
        if let Some(siji_pos) = top_all.iter().position(|w| w == "司机") {
            assert!(
                top_all[..siji_pos]
                    .iter()
                    .any(|w| w == "世纪" || w == "实际" || w == "时机"),
                "模糊音词「司机」前面应有原串精确词: {top_all:?}"
            );
        }
    }
}

#[test]
fn full_consumption_either_longer_word_or_equal_length_takes_precedence() {
    let dict = load_dict();
    let mut s = Session::new(Arc::clone(&dict), None);

    // 情况 2：候选拼音与输入一样长（等长全消耗）→ shiji 先给 shi'ji 的词，不给 shi'jie。
    let top = top_words(&mut s, "shiji", 6);
    for w in ["世纪", "实际", "时机"] {
        assert!(top.contains(&w.to_string()), "shiji 首页应有 {w}: {top:?}");
    }
    assert_ne!(
        top[0], "世界",
        "等长全消耗优先于延长/未全消耗「世界」: {top:?}"
    );

    // 情况 1：输入拼音完全消耗，但候选词拼音更长（延长全消耗）→ 排在未吃完的词前面。
    let top = top_words(&mut s, "yixiaz", 6);
    assert_eq!(
        top[0], "一下子",
        "yixiaz 应由吃掉全部字母的「一下子」领跑: {top:?}"
    );
    let top = top_words(&mut s, "jint", 6);
    assert_eq!(top[0], "今天", "jint 延长全消耗应是「今天」: {top:?}");

    // womend：吃完所有字母的「我们的」第一，部分消耗的「我们」仍在紧邻位置可达。
    let top = top_words(&mut s, "womend", 6);
    assert_eq!(top[0], "我们的", "{top:?}");
    assert_eq!(top[1], "我们", "{top:?}");
}

#[test]
fn typo_correction_fixes_real_typos_without_colliding_with_fuzzy_or_normal_input() {
    let dict = load_dict();
    let mut s = Session::new(Arc::clone(&dict), None);
    s.set_fuzzy(true);

    // 手误主路径：纠错目标词优先。
    for (input, want) in [
        ("zhogn", "中"),
        ("zhonguo", "中国"),
        ("niihao", "你好"),
        ("nihap", "你好"),
        ("qinnai", "亲爱"),
    ] {
        let top = top_words(&mut s, input, 6);
        assert_eq!(
            top[0], want,
            "{input}: 纠错首选应为「{want}」，实际 {top:?}"
        );
        assert!(
            !top[..2].iter().any(|w| w == "立法" || w == "理发"),
            "{input}: 不得混入跨通道模糊纠错词「立法」: {top:?}"
        );
    }

    // 反向：合法拼音、简拼、尾字母打字中间态不被纠错抢占。
    for (input, want) in [
        ("nihao", "你好"),
        ("zg", "中国"),
        ("zhongg", "中国"),
        ("chifanl", "吃饭"),
        ("jineng", "技能"),
        ("henan", "河南"),
        ("diannao", "电脑"),
        ("yinggai", "应该"),
    ] {
        let top = top_words(&mut s, input, 3);
        assert_eq!(
            top[0], want,
            "正常输入 {input} 首选应为「{want}」，实际 {top:?}"
        );
    }

    // nihao 首页不出现拼接候选「你号」。
    let top = top_words(&mut s, "nihao", 6);
    assert_eq!(top[0], "你好");
    assert!(
        !top.contains(&"你号".to_string()),
        "nihao 首页不得混入拼接候选「你号」: {top:?}"
    );
}
