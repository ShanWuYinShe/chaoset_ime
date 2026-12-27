//! Chaoset IME 纯 Rust 高性能、零 GC 输入法引擎核心库。

pub mod dict;
pub mod dict_binary;
pub mod fuzzy;
pub mod punct;
pub mod s2t;
pub mod session;
pub mod shuangpin;
pub mod syllable;
pub mod typo;
pub mod userdict;

/// 单次拼音搜索最多访问的节点/候选边数。
///
/// 这是确定性的工作量上限，不是 wall-clock timeout：同一条输入在同一份
/// 词库上消耗的步数固定，不受机器负载影响。正常输入远低于该值；只有刻意
/// 构造的歧义切分树或异常大的外部词典才可能触及，触顶后保留已经找到的
/// 候选并立即返回。
pub(crate) const MAX_SEARCH_STEPS: usize = 65_536;

#[derive(Debug)]
pub(crate) struct SearchBudget {
    remaining: usize,
}

impl SearchBudget {
    pub(crate) const fn new(max_steps: usize) -> Self {
        Self {
            remaining: max_steps,
        }
    }

    /// 消耗一步；预算耗尽时返回 false。调用方必须在 false 时停止展开。
    pub(crate) fn tick(&mut self) -> bool {
        if self.remaining == 0 {
            return false;
        }
        self.remaining -= 1;
        true
    }

    pub(crate) const fn is_exhausted(&self) -> bool {
        self.remaining == 0
    }

    #[cfg(test)]
    pub(crate) const fn remaining(&self) -> usize {
        self.remaining
    }
}

pub use dict::{Dictionary, WordEntry};
pub use session::{Candidate, Composition, Session, PAGE_SIZE};
pub use shuangpin::ShuangpinScheme;
pub use syllable::is_syllable;
pub use userdict::{UserDict, UserStats};

#[cfg(test)]
mod tests {
    use super::SearchBudget;

    #[test]
    fn search_budget_stops_at_exact_step_limit() {
        let mut budget = SearchBudget::new(2);
        assert!(budget.tick());
        assert!(budget.tick());
        assert!(!budget.tick());
        assert!(budget.is_exhausted());
        assert_eq!(budget.remaining(), 0);
    }
}
