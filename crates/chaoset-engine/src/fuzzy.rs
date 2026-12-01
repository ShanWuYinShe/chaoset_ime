//! 模糊音规则与音节变体生成。

use crate::syllable::is_syllable;

const FUZZY_PAIRS: &[(&str, &str)] = &[
    ("zh", "z"),
    ("z", "zh"),
    ("ch", "c"),
    ("c", "ch"),
    ("sh", "s"),
    ("s", "sh"),
    ("an", "ang"),
    ("ang", "an"),
    ("en", "eng"),
    ("eng", "en"),
    ("in", "ing"),
    ("ing", "in"),
    ("l", "n"),
    ("n", "l"),
    ("f", "h"),
    ("h", "f"),
];

/// 为单个标准音节生成所有合法模糊音变体
///
/// 声母与韵尾各替换一次的「双模糊」形态（`zan` → `zhang`：z→zh 且 an→ang）也要
/// 可达：只对原音节做一轮替换时 `zan` 的变体是 {zan, zhan, zang}，不含 zhang——
/// 模糊音用户打 zan 永远出不了「张/章」，`select_prefix` 的模糊对齐也会失败。
/// 因此边生成边消费：新变体入队后继续对它做替换（替换结果须仍是合法音节），
/// 队列跑完即停——声母与韵尾各只有一轮，深度天然封顶为 2，首条恒为原音节。
pub fn fuzzy_syllable_variants(syllable: &str) -> Vec<String> {
    let mut variants = vec![syllable.to_string()];
    let mut cursor = 0usize;
    while cursor < variants.len() {
        let current = variants[cursor].clone();
        cursor += 1;
        for &(from, to) in FUZZY_PAIRS {
            // 声母替换（只在词头匹配）
            if matches!(
                from,
                "zh" | "z" | "ch" | "c" | "sh" | "s" | "l" | "n" | "f" | "h"
            ) {
                // 防止单字母声母（如 z/c/s）误伤双字母声母（zh/ch/sh）
                if (from == "z" && current.starts_with("zh"))
                    || (from == "c" && current.starts_with("ch"))
                    || (from == "s" && current.starts_with("sh"))
                {
                    continue;
                }

                if current.starts_with(from) {
                    let replaced = format!("{}{}", to, &current[from.len()..]);
                    if is_syllable(&replaced) && !variants.contains(&replaced) {
                        variants.push(replaced);
                    }
                }
            } else {
                // 韵尾替换（防止 an/en/in 误伤后鼻音 ang/eng/ing）
                if (from == "an" && current.ends_with("ang"))
                    || (from == "en" && current.ends_with("eng"))
                    || (from == "in" && current.ends_with("ing"))
                {
                    continue;
                }

                if current.ends_with(from) {
                    let replaced = format!("{}{}", &current[..current.len() - from.len()], to);
                    if is_syllable(&replaced) && !variants.contains(&replaced) {
                        variants.push(replaced);
                    }
                }
            }
        }
    }

    variants
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_fuzzy_variants() {
        let vars = fuzzy_syllable_variants("zhang");
        assert!(vars.contains(&"zhang".to_string()));
        assert!(vars.contains(&"zang".to_string())); // zh -> z
        assert!(vars.contains(&"zhan".to_string())); // ang -> an

        let vars = fuzzy_syllable_variants("lan");
        assert!(vars.contains(&"nan".to_string())); // l -> n
        assert!(vars.contains(&"lang".to_string())); // an -> ang
    }

    /// 双模糊：声母与韵尾各替换一次也要可达（zan → zhang，sen → sheng）。
    #[test]
    fn test_fuzzy_variants_double_substitution() {
        let vars = fuzzy_syllable_variants("zan");
        assert_eq!(vars[0], "zan", "首条恒为原音节");
        assert!(vars.contains(&"zhang".to_string()), "{vars:?}");
        assert!(vars.contains(&"zhan".to_string()));
        assert!(vars.contains(&"zang".to_string()));
        let vars = fuzzy_syllable_variants("sen");
        assert!(vars.contains(&"sheng".to_string()), "{vars:?}");
        // 反向同样成立：zhang 的变体里要有 zan。
        assert!(fuzzy_syllable_variants("zhang").contains(&"zan".to_string()));
        // 产出必须全是合法音节。
        for v in fuzzy_syllable_variants("li") {
            assert!(is_syllable(&v), "{v}");
        }
    }
}
