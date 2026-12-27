//! 中文标点映射与双引号/单引号成对匹配。
//!
//! 产品三端在中文模式固定使用全角中文标点，英文模式由壳直接放行给宿主。
//! `half_width` 字段只为旧 IPC 客户端兼容保留：现版壳省略或传 `false`，
//! daemon 不保存该状态。
//!
//! **不做「同键连按全角⇄半角循环」**（旧实现：`.` 连按得到「。→.→。」）：
//! 该行为依赖引擎能否看到完整的按键流，而壳侧空格/回车/数字/鼠标/切窗口都不
//! 经过引擎，引擎无法判断两次同键是否真的相邻——用户在句号后按空格、回车或
//! 点了下鼠标再按句号，就会莫名输出英文标点。

pub fn punct_map(c: char) -> Option<&'static str> {
    match c {
        ',' => Some("，"),
        '.' => Some("。"),
        ';' => Some("；"),
        ':' => Some("："),
        '?' => Some("？"),
        '!' => Some("！"),
        '(' => Some("（"),
        ')' => Some("）"),
        '[' => Some("【"),
        ']' => Some("】"),
        '<' => Some("《"),
        '>' => Some("》"),
        '\\' => Some("、"),
        '~' => Some("～"),
        '^' => Some("……"),
        _ => None,
    }
}

pub fn is_punct_key(c: char) -> bool {
    punct_map(c).is_some() || c == '"' || c == '\''
}

/// 引号开闭配对状态。
///
/// 只在会话结束时清空（`Session::reset`）：用户按 `"` 打开引号、中间打了一段
/// 中文再按 `"` 收尾，必须得到「”」。此前每个字母都会 reset，导致「“你好」
/// 之后永远只会再出「“」（中文引号根本关不上）。
#[derive(Default)]
pub struct PunctState {
    pub double_quote_open: bool,
    pub single_quote_open: bool,
}

impl PunctState {
    pub fn process(&mut self, key: char, half_width: bool) -> String {
        if half_width {
            return key.to_string();
        }

        match key {
            '"' => {
                let out = if self.double_quote_open { "”" } else { "“" };
                self.double_quote_open = !self.double_quote_open;
                out.to_string()
            }
            '\'' => {
                let out = if self.single_quote_open { "’" } else { "‘" };
                self.single_quote_open = !self.single_quote_open;
                out.to_string()
            }
            other => punct_map(other).unwrap_or("").to_string(),
        }
    }

    pub fn reset(&mut self) {
        self.double_quote_open = false;
        self.single_quote_open = false;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_punct_quotes_pair_across_other_input() {
        let mut st = PunctState::default();
        assert_eq!(st.process('"', false), "“");
        assert_eq!(st.process('"', false), "”");
        assert_eq!(st.process('\'', false), "‘");
        assert_eq!(st.process('\'', false), "’");
    }

    #[test]
    fn test_punct_period_comma_never_cycle_to_ascii() {
        // 旧实现按奇偶在「。→.」间循环，导致偶发英文标点（用户反馈）。
        let mut st = PunctState::default();
        for _ in 0..4 {
            assert_eq!(st.process('.', false), "。");
            assert_eq!(st.process(',', false), "，");
        }
    }

    #[test]
    fn test_punct_half_width_passthrough() {
        let mut st = PunctState::default();
        assert_eq!(st.process('.', true), ".");
        assert_eq!(st.process(',', true), ",");
        assert_eq!(st.process('"', true), "\"");
        // 半角直出的 ASCII 引号不参与全角配对：切回全角仍是开引号。
        assert_eq!(st.process('"', false), "“");
    }

    #[test]
    fn test_punct_map_all_keys() {
        let cases = [
            (',', "，"),
            ('.', "。"),
            (';', "；"),
            (':', "："),
            ('?', "？"),
            ('!', "！"),
            ('(', "（"),
            (')', "）"),
            ('[', "【"),
            (']', "】"),
            ('<', "《"),
            ('>', "》"),
            ('\\', "、"),
            ('~', "～"),
            ('^', "……"),
        ];
        let mut st = PunctState::default();
        for (key, want) in cases {
            assert!(is_punct_key(key), "{key:?} 应属于标点键");
            assert_eq!(st.process(key, false), want, "{key:?} 的中文映射");
        }
        assert!(!is_punct_key('a'));
        assert!(!is_punct_key('@'));
    }
}
