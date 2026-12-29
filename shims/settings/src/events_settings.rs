//! 设置项事件绑定（从 events.rs 抽出，2026-11-30）：联想/模糊音/双拼/中英
//! 作用域/主题的读写。这些回调的共同契约：
//!
//! - 写失败 => 把 UI 回退到真实配置，并在状态条明确提示（绝不 `let _ =` 假装成功）；
//! - 读失败 => 状态条提示（绝不拿默认值冒充真实设置）；
//! - 冷路径（改设置才触发），允许同步跑一条 `chaosetctl` 命令 + 重启 daemon。

use crate::{bridge, update_theme, MainWindow};
use slint::ComponentHandle;

/// 写失败/操作失败提示：命令输出可能很长（会撑坏布局），压成一行并截断到 120 字符。
pub fn show_error(window: &MainWindow, prefix: &str, err: &str) {
    let one_line = err.replace('\n', " ").replace('\r', " ");
    let mut msg = format!("{}：{}", prefix, one_line);
    if msg.chars().count() > 120 {
        msg = msg.chars().take(117).collect::<String>() + "...";
    }
    window.set_status_is_error(true);
    window.set_status_text(msg.into());
}

/// 中性/成功信息（如导出成功、导入成功）：走同一全局状态横幅，不覆盖学习数据统计。
pub fn show_info(window: &MainWindow, msg: &str) {
    let one_line = msg.replace('\n', " ").replace('\r', " ");
    let mut out = one_line;
    if out.chars().count() > 120 {
        out = out.chars().take(117).collect::<String>() + "...";
    }
    window.set_status_is_error(false);
    window.set_status_text(out.into());
}

pub fn clear_error(window: &MainWindow) {
    window.set_status_text("".into());
}

pub fn wire(window: &MainWindow) {
    // 1. 联想开关（写失败回退开关并提示，绝不假装成功）
    let w_assoc = window.as_weak();
    window.on_associate_toggled(move |enabled| {
        let result = bridge::set_associate(enabled);
        if let Some(w) = w_assoc.upgrade() {
            match result {
                Ok(()) => {
                    w.set_associate_enabled(enabled);
                    clear_error(&w);
                }
                Err(err) => {
                    w.set_associate_enabled(!enabled);
                    show_error(&w, "联想开关未保存", &err);
                }
            }
        }
    });

    // 2. 模糊音开关（daemon 启动时读取，改完重启 daemon 生效）
    let w_fuzzy = window.as_weak();
    window.on_fuzzy_toggled(move |enabled| {
        let result = bridge::set_fuzzy(enabled);
        if let Some(w) = w_fuzzy.upgrade() {
            match result {
                Ok(()) => {
                    w.set_fuzzy_enabled(enabled);
                    bridge::restart_daemon();
                    clear_error(&w);
                }
                Err(err) => {
                    w.set_fuzzy_enabled(!enabled);
                    show_error(&w, "模糊音设置未保存", &err);
                }
            }
        }
    });

    // 3. 双拼方案（同样需要重启 daemon；写失败回退到真实配置）
    let w_shuangpin = window.as_weak();
    window.on_shuangpin_changed(move |scheme| {
        match bridge::set_shuangpin(scheme.as_str()) {
            Ok(()) => {
                bridge::restart_daemon();
                if let Some(w) = w_shuangpin.upgrade() {
                    w.set_shuangpin(scheme);
                    clear_error(&w);
                }
            }
            Err(err) => {
                if let Some(w) = w_shuangpin.upgrade() {
                    if let Ok(cfg) = bridge::get_config() {
                        w.set_shuangpin(cfg.shuangpin.into());
                    }
                    show_error(&w, "双拼方案未保存", &err);
                }
            }
        }
    });

    // 4. 中英状态作用域
    let w_scope = window.as_weak();
    window.on_mode_scope_changed(move |scope| {
        let result = bridge::set_mode_scope(scope.as_str());
        if let Some(w) = w_scope.upgrade() {
            match result {
                Ok(()) => {
                    w.set_mode_scope(scope);
                    clear_error(&w);
                }
                Err(err) => {
                    if let Ok(cfg) = bridge::get_config() {
                        w.set_mode_scope(cfg.mode_scope.into());
                    }
                    show_error(&w, "中英状态作用域未保存", &err);
                }
            }
        }
    });

    // 5. 主题切换
    let w_theme = window.as_weak();
    window.on_theme_changed(move |theme| {
        let result = bridge::set_theme(theme.as_str());
        if let Some(w) = w_theme.upgrade() {
            match result {
                Ok(()) => {
                    w.set_current_theme(theme.clone());
                    update_theme(&w, theme.as_str());
                    clear_error(&w);
                }
                Err(err) => {
                    if let Ok(cfg) = bridge::get_config() {
                        w.set_current_theme(cfg.theme.clone().into());
                        update_theme(&w, &cfg.theme);
                    }
                    show_error(&w, "主题未保存", &err);
                }
            }
        }
    });
}
