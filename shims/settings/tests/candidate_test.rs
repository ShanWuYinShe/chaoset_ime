use chaoset_settings::{CandidateWindow, CandidateTheme};
use slint::Global;

fn init_test_backend() {
    let _ = std::panic::catch_unwind(|| {
        i_slint_backend_testing::init_no_event_loop();
    });
}

fn assert_color(c: slint::Color, r: u8, g: u8, b: u8, name: &str) {
    assert_eq!(
        (c.red(), c.green(), c.blue()),
        (r, g, b),
        "候选窗主题色 {} 不匹配",
        name
    );
}

/// Slint 候选窗主题 13 色逐值对齐 macOS CandidateTheme.swift / Windows theme.hpp
/// （浅/深两套静态 sRGB；Windows 把 alpha 预混合为同值有效色）。
#[test]
fn test_candidate_theme_light() {
    init_test_backend();
    let window = CandidateWindow::new().unwrap();
    let theme = CandidateTheme::get(&window);
    theme.set_is_dark(false);
    assert_color(theme.get_panel_bg(), 0xFF, 0xFF, 0xFF, "panel_bg");
    assert_color(theme.get_panel_border(), 0xE5, 0xE5, 0xE5, "panel_border");
    assert_color(theme.get_text(), 0x1D, 0x1D, 0x1F, "text");
    assert_color(theme.get_highlight_bg(), 0x00, 0x66, 0xEB, "highlight_bg");
    assert_color(theme.get_highlight_text(), 0xFF, 0xFF, 0xFF, "highlight_text");
    assert_color(theme.get_chip_bg(), 0xFF, 0xFF, 0xFF, "chip_bg");
    assert_color(theme.get_chip_border(), 0xC3, 0xC3, 0xC3, "chip_border");
    assert_color(theme.get_chip_digit(), 0x1D, 0x1D, 0x1F, "chip_digit");
    assert_color(theme.get_highlight_chip_bg(), 0xFF, 0xFF, 0xFF, "highlight_chip_bg");
    assert_color(theme.get_page_color(), 0x6C, 0x6C, 0x6F, "page_color");
    assert_color(theme.get_user_mark(), 0x24, 0x8A, 0x3D, "user_mark");
    assert_color(theme.get_divider(), 0xED, 0xED, 0xED, "divider");
    assert_color(theme.get_chevron(), 0x84, 0x84, 0x89, "chevron");
}

#[test]
fn test_candidate_theme_dark() {
    init_test_backend();
    let window = CandidateWindow::new().unwrap();
    let theme = CandidateTheme::get(&window);
    theme.set_is_dark(true);
    assert_color(theme.get_panel_bg(), 0x1A, 0x27, 0x40, "panel_bg");
    assert_color(theme.get_panel_border(), 0x3A, 0x45, 0x5B, "panel_border");
    assert_color(theme.get_text(), 0xF2, 0xF6, 0xFC, "text");
    assert_color(theme.get_highlight_bg(), 0x00, 0x66, 0xEB, "highlight_bg");
    assert_color(theme.get_highlight_text(), 0xFF, 0xFF, 0xFF, "highlight_text");
    assert_color(theme.get_chip_bg(), 0x22, 0x33, 0x53, "chip_bg");
    assert_color(theme.get_chip_border(), 0x4E, 0x5C, 0x75, "chip_border");
    assert_color(theme.get_chip_digit(), 0xF2, 0xF6, 0xFC, "chip_digit");
    assert_color(theme.get_highlight_chip_bg(), 0xFF, 0xFF, 0xFF, "highlight_chip_bg");
    assert_color(theme.get_page_color(), 0x93, 0xA9, 0xC7, "page_color");
    assert_color(theme.get_user_mark(), 0x30, 0xD1, 0x58, "user_mark");
    assert_color(theme.get_divider(), 0x35, 0x40, 0x56, "divider");
    assert_color(theme.get_chevron(), 0x79, 0x8B, 0xA8, "chevron");
}

#[test]
fn test_candidate_geometry_and_callbacks() {
    init_test_backend();
    use std::cell::RefCell;
    use std::rc::Rc;

    let window = CandidateWindow::new().unwrap();
    let theme = CandidateTheme::get(&window);
    // Slint 的 pt() 按 1pt = 1.3333px 换算为逻辑像素（96dpi 口径）；
    // 与 macOS/Windows 的 pt 基准逐项对应。
    assert!((theme.get_font_size() - 15.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_index_font_size() - 11.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_padding() - 8.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_first_pad_left() - 10.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_item_pad_x() - 8.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_item_gap() - 12.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_line_spacing() - 4.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_text_h() - 21.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_chip_pad_x() - 4.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_chip_pad_y() - 2.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_chip_radius() - 4.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_pill_margin() - 2.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_panel_radius() - 10.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_gear_box_w() - 28.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_chevron_box_w() - 40.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_max_width() - 720.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_divider_h() - 12.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_arrow_slot_h() - 9.0 * 4.0 / 3.0).abs() < 0.01);
    assert!((theme.get_page_slot_h() - 16.0 * 4.0 / 3.0).abs() < 0.01);

    assert!(window.get_natural_width() > 0.0);
    assert!(window.get_natural_height() > 0.0);
    window.set_panel_width(320.0);
    window.set_panel_height(40.0);
    assert_eq!(window.get_panel_width(), 320.0);
    assert_eq!(window.get_panel_height(), 40.0);

    let picked = Rc::new(RefCell::new(-1));
    let p2 = picked.clone();
    window.on_select_candidate(move |i| *p2.borrow_mut() = i);
    window.invoke_select_candidate(3);
    assert_eq!(*picked.borrow(), 3);

    let settings = Rc::new(RefCell::new(0));
    let s2 = settings.clone();
    window.on_settings_clicked(move || *s2.borrow_mut() += 1);
    window.invoke_settings_clicked();
    assert_eq!(*settings.borrow(), 1);

    let pager = Rc::new(RefCell::new(0));
    let g2 = pager.clone();
    window.on_page_up_clicked(move || *g2.borrow_mut() -= 1);
    let g3 = pager.clone();
    window.on_page_down_clicked(move || *g3.borrow_mut() += 1);
    window.invoke_page_up_clicked();
    window.invoke_page_down_clicked();
    window.invoke_page_down_clicked();
    assert_eq!(*pager.borrow(), 1);
}
