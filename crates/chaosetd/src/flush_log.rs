//! 后台 flush 的落盘失败日志节流。
//!
//! 用户词典每 2s 后台落盘一次（main.rs 的刷盘线程）。磁盘满/目录只读时它
//! 会持续失败：错误不能吞（否则用户词典静默停更、无从排障），但每 2s 一条
//! 会刷爆日志。本模块只做节流策略，不碰 I/O，便于单测。

use std::time::{Duration, Instant};

/// 同一错误的重复提醒间隔。
const FLUSH_LOG_INTERVAL: Duration = Duration::from_secs(60);

/// 节流器：首次失败立即记，同一错误 [`FLUSH_LOG_INTERVAL`] 内静默，换了错误
/// 立即记；失败后首次成功记一条「已恢复」。[`FlushLog::report`] 返回要写出的
/// 日志行（None = 本次静默），调用方自己 eprintln。
#[derive(Default)]
pub(crate) struct FlushLog {
    failure: Option<(String, Instant)>,
}

impl FlushLog {
    pub(crate) fn report(
        &mut self,
        result: &std::io::Result<bool>,
        now: Instant,
    ) -> Option<String> {
        match result {
            Ok(_) => self
                .failure
                .take()
                .map(|(e, _)| format!("用户词典落盘已恢复（此前失败: {e}）")),
            Err(e) => {
                let text = e.to_string();
                let due = self.failure.as_ref().map_or(true, |(prev, at)| {
                    prev != &text || now.duration_since(*at) >= FLUSH_LOG_INTERVAL
                });
                if !due {
                    return None;
                }
                let msg = format!("用户词典落盘失败（内存已更新，每 2s 重试）: {e}");
                self.failure = Some((text, now));
                Some(msg)
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// 同一错误 60s 内只记一条、换错误立即记、超时后再提醒；失败后恢复记一条
    /// 「已恢复」，没有失败过的成功静默。
    #[test]
    fn throttles_repeated_failure_and_reports_recovery() {
        let err = |text: &str| Err(std::io::Error::other(text.to_string()));
        let t0 = Instant::now();
        let mut log = FlushLog::default();

        assert!(log.report(&Ok(true), t0).is_none(), "没有失败过的成功不记");
        assert!(log
            .report(&err("disk full"), t0)
            .expect("首次失败必须记录")
            .contains("disk full"));
        assert!(
            log.report(&err("disk full"), t0 + Duration::from_secs(2))
                .is_none(),
            "同一错误 60s 内静默"
        );
        let t1 = t0 + Duration::from_secs(4);
        assert!(log
            .report(&err("read-only"), t1)
            .expect("换了错误立即记录")
            .contains("read-only"));
        assert!(log
            .report(&err("read-only"), t1 + FLUSH_LOG_INTERVAL)
            .expect("同一错误超过 60s 再次提醒")
            .contains("read-only"));
        assert!(log
            .report(&Ok(true), t1 + FLUSH_LOG_INTERVAL)
            .expect("失败后恢复必须记录")
            .contains("已恢复"));
        assert!(log.report(&Ok(false), t1).is_none(), "恢复后的成功不再记");
    }
}
