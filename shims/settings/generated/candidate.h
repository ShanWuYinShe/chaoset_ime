// This file is auto-generated from ui/candidate.slint
#pragma once
#include <slint.h>
#include <cstdint>
#include <array>
#include <limits>
#include <memory>
#include <optional>

static_assert(1 == SLINT_VERSION_MAJOR && 19 == SLINT_VERSION_MINOR && 0 == SLINT_VERSION_PATCH, "This file was generated with Slint compiler version 1.19.0, but the Slint library used is " SLINT_VERSION_STRING ". The version numbers must match exactly.");
class CandidateWindow;

class SharedGlobals;

class CandidateItem_root_1;

class CandidateControls_root_1;

class CandidateItem_root_1_text_7 {
    public:
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    const class SharedGlobals* globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    vtable::VWeakMapped<::slint::private_api::ItemTreeVTable, class CandidateItem_root_1 const> parent;
    ::slint::cbindgen_private::SimpleText field_text_7 = {};
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateItem_root_1 const *parent) -> void;
    auto user_init () -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    private:
    static auto visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t;
    static auto get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef;
    static auto get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange;
    static auto get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void;
    static auto get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void;
    static auto embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool;
    static auto subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t;
    static auto item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto item_array () -> const ::slint::private_api::ItemArray;
    static auto layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo;
    static auto ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool;
    static auto item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect;
    static auto accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole;
    static auto accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void;
    static auto supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t;
    static auto element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void;
    static auto slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void;
    public:
    static const ::slint::private_api::ItemTreeVTable static_vtable;
    static auto create (class CandidateItem_root_1 const * parent) -> ::slint::ComponentHandle<CandidateItem_root_1_text_7>;
    ~CandidateItem_root_1_text_7 ();
    auto init () -> void;
    auto layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    auto flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    friend class vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateItem_root_1_text_7>;
};

class CandidateItem_root_1 {
    public:
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    const class SharedGlobals* globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    ::slint::private_api::Property<::slint::SharedVector<float>> field_root_1_empty_3_layout_cache;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_3_layoutinfo_h;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_3_layoutinfo_v;
    ::slint::private_api::Property<bool> field_root_1_first;
    ::slint::private_api::Property<::slint::SharedString> field_root_1_index;
    ::slint::private_api::Property<bool> field_root_1_learned;
    ::slint::private_api::Property<float> field_root_1_preferred_width;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_rectangle_4_layoutinfo_h;
    ::slint::private_api::Property<bool> field_root_1_selected;
    ::slint::private_api::Property<::slint::SharedString> field_root_1_text;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_text_5_implicit_layoutinfo_h;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_text_5_implicit_layoutinfo_v;
    ::slint::private_api::Property<float> field_root_1_width;
    ::slint::private_api::Property<float> field_root_1_x;
    ::slint::private_api::Property<float> field_root_1_y;
    ::slint::cbindgen_private::BasicBorderRectangle field_root_1 = {};
    ::slint::cbindgen_private::Clip field_root_clip_2 = {};
    ::slint::cbindgen_private::BasicBorderRectangle field_rectangle_4 = {};
    ::slint::cbindgen_private::SimpleText field_text_5 = {};
    ::slint::cbindgen_private::SimpleText field_text_6 = {};
    ::slint::private_api::Conditional<class CandidateItem_root_1_text_7> repeater_0;
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child) -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    auto visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t;
    auto subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange;
    auto subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void;
};

class CandidateControls_root_1_rectangle_5 {
    public:
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    const class SharedGlobals* globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    vtable::VWeakMapped<::slint::private_api::ItemTreeVTable, class CandidateControls_root_1 const> parent;
    ::slint::private_api::Property<::slint::SharedVector<float>> field_rectangle_5_empty_6_layout_cache;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_rectangle_5_empty_6_layoutinfo_h;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_rectangle_5_empty_6_layoutinfo_v;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_rectangle_5_image_11_implicit_layoutinfo_v;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_rectangle_5_image_8_implicit_layoutinfo_v;
    ::slint::cbindgen_private::Empty field_rectangle_5 = {};
    ::slint::cbindgen_private::TouchArea field_toucharea_7 = {};
    ::slint::cbindgen_private::ImageItem field_image_8 = {};
    ::slint::cbindgen_private::SimpleText field_text_9 = {};
    ::slint::cbindgen_private::TouchArea field_toucharea_10 = {};
    ::slint::cbindgen_private::ImageItem field_image_11 = {};
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateControls_root_1 const *parent) -> void;
    auto user_init () -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    private:
    static auto visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t;
    static auto get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef;
    static auto get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange;
    static auto get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void;
    static auto get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void;
    static auto embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool;
    static auto subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t;
    static auto item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto item_array () -> const ::slint::private_api::ItemArray;
    static auto layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo;
    static auto ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool;
    static auto item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect;
    static auto accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole;
    static auto accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void;
    static auto supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t;
    static auto element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void;
    static auto slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void;
    public:
    static const ::slint::private_api::ItemTreeVTable static_vtable;
    static auto create (class CandidateControls_root_1 const * parent) -> ::slint::ComponentHandle<CandidateControls_root_1_rectangle_5>;
    ~CandidateControls_root_1_rectangle_5 ();
    auto init () -> void;
    auto layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    auto flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    friend class vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateControls_root_1_rectangle_5>;
};

class CandidateControls_root_1 {
    public:
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    const class SharedGlobals* globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    ::slint::private_api::Property<float> field_root_1_height;
    ::slint::private_api::Property<bool> field_root_1_loading;
    ::slint::private_api::Property<int> field_root_1_page;
    ::slint::private_api::Property<int> field_root_1_page_count;
    ::slint::private_api::Property<float> field_root_1_x;
    ::slint::private_api::Property<float> field_root_1_y;
    ::slint::private_api::Callback<void()> field_root_1_page_down_clicked;
    ::slint::private_api::Callback<void()> field_root_1_page_up_clicked;
    ::slint::private_api::Callback<void()> field_root_1_settings_clicked;
    ::slint::cbindgen_private::Empty field_root_1 = {};
    ::slint::cbindgen_private::Rectangle field_rectangle_2 = {};
    ::slint::cbindgen_private::TouchArea field_toucharea_3 = {};
    ::slint::cbindgen_private::ImageItem field_image_4 = {};
    ::slint::private_api::Conditional<class CandidateControls_root_1_rectangle_5> repeater_0;
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child) -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    auto visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t;
    auto subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange;
    auto subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void;
};

class CandidateTheme {
    public:
    ::slint::private_api::Property<float> field_arrow_slot_h;
    ::slint::private_api::Property<::slint::Color> field_chevron;
    ::slint::private_api::Property<float> field_chevron_box_w;
    ::slint::private_api::Property<::slint::Color> field_chip_bg;
    ::slint::private_api::Property<::slint::Color> field_chip_border;
    ::slint::private_api::Property<::slint::Color> field_chip_digit;
    ::slint::private_api::Property<float> field_chip_pad_x;
    ::slint::private_api::Property<float> field_chip_pad_y;
    ::slint::private_api::Property<float> field_chip_radius;
    ::slint::private_api::Property<::slint::Color> field_divider;
    ::slint::private_api::Property<float> field_divider_h;
    ::slint::private_api::Property<float> field_first_pad_left;
    ::slint::private_api::Property<float> field_font_size;
    ::slint::private_api::Property<float> field_gear_box_w;
    ::slint::private_api::Property<::slint::Color> field_highlight_bg;
    ::slint::private_api::Property<::slint::Color> field_highlight_chip_bg;
    ::slint::private_api::Property<::slint::Color> field_highlight_text;
    ::slint::private_api::Property<float> field_index_font_size;
    ::slint::private_api::Property<bool> field_is_dark;
    ::slint::private_api::Property<float> field_item_gap;
    ::slint::private_api::Property<float> field_item_pad_x;
    ::slint::private_api::Property<float> field_line_spacing;
    ::slint::private_api::Property<int> field_max_rows;
    ::slint::private_api::Property<float> field_max_width;
    ::slint::private_api::Property<float> field_padding;
    ::slint::private_api::Property<::slint::Color> field_page_color;
    ::slint::private_api::Property<float> field_page_slot_h;
    ::slint::private_api::Property<::slint::Color> field_panel_bg;
    ::slint::private_api::Property<::slint::Color> field_panel_border;
    ::slint::private_api::Property<float> field_panel_radius;
    ::slint::private_api::Property<float> field_pill_margin;
    ::slint::private_api::Property<::slint::Color> field_text;
    ::slint::private_api::Property<float> field_text_h;
    ::slint::private_api::Property<::slint::Color> field_user_mark;
    CandidateTheme (const class SharedGlobals *globals);
    private:
    auto init () -> void;
    const class SharedGlobals* globals;
    public:
    auto get_arrow_slot_h () const -> float;
    private:
    auto set_arrow_slot_h (const float &) const = SLINT_DELETED_FUNCTION("property 'arrow-slot-h' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chevron () const -> ::slint::Color;
    private:
    auto set_chevron (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'chevron' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chevron_box_w () const -> float;
    private:
    auto set_chevron_box_w (const float &) const = SLINT_DELETED_FUNCTION("property 'chevron-box-w' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chip_bg () const -> ::slint::Color;
    private:
    auto set_chip_bg (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'chip-bg' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chip_border () const -> ::slint::Color;
    private:
    auto set_chip_border (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'chip-border' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chip_digit () const -> ::slint::Color;
    private:
    auto set_chip_digit (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'chip-digit' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chip_pad_x () const -> float;
    private:
    auto set_chip_pad_x (const float &) const = SLINT_DELETED_FUNCTION("property 'chip-pad-x' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chip_pad_y () const -> float;
    private:
    auto set_chip_pad_y (const float &) const = SLINT_DELETED_FUNCTION("property 'chip-pad-y' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_chip_radius () const -> float;
    private:
    auto set_chip_radius (const float &) const = SLINT_DELETED_FUNCTION("property 'chip-radius' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_divider () const -> ::slint::Color;
    private:
    auto set_divider (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'divider' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_divider_h () const -> float;
    private:
    auto set_divider_h (const float &) const = SLINT_DELETED_FUNCTION("property 'divider-h' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_first_pad_left () const -> float;
    private:
    auto set_first_pad_left (const float &) const = SLINT_DELETED_FUNCTION("property 'first-pad-left' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_font_size () const -> float;
    private:
    auto set_font_size (const float &) const = SLINT_DELETED_FUNCTION("property 'font-size' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_gear_box_w () const -> float;
    private:
    auto set_gear_box_w (const float &) const = SLINT_DELETED_FUNCTION("property 'gear-box-w' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_highlight_bg () const -> ::slint::Color;
    private:
    auto set_highlight_bg (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'highlight-bg' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_highlight_chip_bg () const -> ::slint::Color;
    private:
    auto set_highlight_chip_bg (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'highlight-chip-bg' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_highlight_text () const -> ::slint::Color;
    private:
    auto set_highlight_text (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'highlight-text' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_index_font_size () const -> float;
    private:
    auto set_index_font_size (const float &) const = SLINT_DELETED_FUNCTION("property 'index-font-size' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_is_dark () const -> bool;
    auto set_is_dark (const bool &value) const -> void;
    auto get_item_gap () const -> float;
    private:
    auto set_item_gap (const float &) const = SLINT_DELETED_FUNCTION("property 'item-gap' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_item_pad_x () const -> float;
    private:
    auto set_item_pad_x (const float &) const = SLINT_DELETED_FUNCTION("property 'item-pad-x' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_line_spacing () const -> float;
    private:
    auto set_line_spacing (const float &) const = SLINT_DELETED_FUNCTION("property 'line-spacing' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_max_rows () const -> int;
    private:
    auto set_max_rows (const int &) const = SLINT_DELETED_FUNCTION("property 'max-rows' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_max_width () const -> float;
    private:
    auto set_max_width (const float &) const = SLINT_DELETED_FUNCTION("property 'max-width' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_padding () const -> float;
    private:
    auto set_padding (const float &) const = SLINT_DELETED_FUNCTION("property 'padding' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_page_color () const -> ::slint::Color;
    private:
    auto set_page_color (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'page-color' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_page_slot_h () const -> float;
    private:
    auto set_page_slot_h (const float &) const = SLINT_DELETED_FUNCTION("property 'page-slot-h' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_panel_bg () const -> ::slint::Color;
    private:
    auto set_panel_bg (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'panel-bg' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_panel_border () const -> ::slint::Color;
    private:
    auto set_panel_border (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'panel-border' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_panel_radius () const -> float;
    private:
    auto set_panel_radius (const float &) const = SLINT_DELETED_FUNCTION("property 'panel-radius' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_pill_margin () const -> float;
    private:
    auto set_pill_margin (const float &) const = SLINT_DELETED_FUNCTION("property 'pill-margin' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_text () const -> ::slint::Color;
    private:
    auto set_text (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'text' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_text_h () const -> float;
    private:
    auto set_text_h (const float &) const = SLINT_DELETED_FUNCTION("property 'text-h' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_user_mark () const -> ::slint::Color;
    private:
    auto set_user_mark (const ::slint::Color &) const = SLINT_DELETED_FUNCTION("property 'user-mark' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    friend class SharedGlobals;
};

class SharedGlobals : public std::enable_shared_from_this<SharedGlobals> {
    public:
    std::optional<::slint::Window> m_window;
    ::slint::cbindgen_private::ItemTreeWeak root_weak;
    auto window () const -> ::slint::Window&{
        auto self = const_cast<SharedGlobals *>(this);
        if (!self->m_window.has_value()) {
           auto &window = self->m_window.emplace(::slint::private_api::WindowAdapterRc());
           window.window_handle().set_component(self->root_weak);
        }
        return *self->m_window;
    }
    std::shared_ptr<CandidateTheme> global_CandidateTheme = std::make_shared<CandidateTheme>(this);
    SharedGlobals (){
    }
    auto init_globals () -> void{
        global_CandidateTheme->init();
    }
    SharedGlobals (const SharedGlobals& source, const ::slint::private_api::WindowAdapterRc& adapter) : root_weak(source.root_weak), global_CandidateTheme(source.global_CandidateTheme){
        m_window.emplace(adapter);
    }
};

class CandidateWindow_root_1_toucharea_9 {
    public:
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    const class SharedGlobals* globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    vtable::VWeakMapped<::slint::private_api::ItemTreeVTable, class CandidateWindow const> parent;
    ::slint::private_api::Property<::slint::SharedString> field_model_data;
    ::slint::private_api::Property<int> field_model_index;
    CandidateItem_root_1 field_candidateitem_10;
    ::slint::cbindgen_private::TouchArea field_toucharea_9 = {};
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateWindow const *parent) -> void;
    auto user_init () -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    auto visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t;
    auto subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange;
    auto subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void;
    private:
    static auto visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t;
    static auto get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef;
    static auto get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange;
    static auto get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void;
    static auto get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void;
    static auto embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool;
    static auto subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t;
    static auto item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto item_array () -> const ::slint::private_api::ItemArray;
    static auto layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo;
    static auto ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool;
    static auto item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect;
    static auto accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole;
    static auto accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void;
    static auto supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t;
    static auto element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void;
    static auto slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void;
    public:
    static const ::slint::private_api::ItemTreeVTable static_vtable;
    static auto create (class CandidateWindow const * parent) -> ::slint::ComponentHandle<CandidateWindow_root_1_toucharea_9>;
    ~CandidateWindow_root_1_toucharea_9 ();
    auto update_data ([[maybe_unused]] int i, [[maybe_unused]] const ::slint::SharedString &data) const -> void;
    auto init () -> void;
    auto layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    auto flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    friend class vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow_root_1_toucharea_9>;
};

class CandidateWindow_root_1_text_17 {
    public:
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    const class SharedGlobals* globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    vtable::VWeakMapped<::slint::private_api::ItemTreeVTable, class CandidateWindow const> parent;
    ::slint::cbindgen_private::SimpleText field_text_17 = {};
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateWindow const *parent) -> void;
    auto user_init () -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    private:
    static auto visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t;
    static auto get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef;
    static auto get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange;
    static auto get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void;
    static auto get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void;
    static auto embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool;
    static auto subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t;
    static auto item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto item_array () -> const ::slint::private_api::ItemArray;
    static auto layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo;
    static auto ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool;
    static auto item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect;
    static auto accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole;
    static auto accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void;
    static auto supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t;
    static auto element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void;
    static auto slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void;
    public:
    static const ::slint::private_api::ItemTreeVTable static_vtable;
    static auto create (class CandidateWindow const * parent) -> ::slint::ComponentHandle<CandidateWindow_root_1_text_17>;
    ~CandidateWindow_root_1_text_17 ();
    auto init () -> void;
    auto layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    auto flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    friend class vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow_root_1_text_17>;
};

class CandidateWindow_root_1_toucharea_19 {
    public:
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    const class SharedGlobals* globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    vtable::VWeakMapped<::slint::private_api::ItemTreeVTable, class CandidateWindow const> parent;
    ::slint::private_api::Property<::slint::SharedString> field_model_data;
    ::slint::private_api::Property<int> field_model_index;
    CandidateItem_root_1 field_candidateitem_20;
    ::slint::cbindgen_private::TouchArea field_toucharea_19 = {};
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateWindow const *parent) -> void;
    auto user_init () -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    auto visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t;
    auto subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange;
    auto subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void;
    private:
    static auto visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t;
    static auto get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef;
    static auto get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange;
    static auto get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void;
    static auto get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void;
    static auto embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool;
    static auto subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t;
    static auto item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto item_array () -> const ::slint::private_api::ItemArray;
    static auto layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo;
    static auto ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool;
    static auto item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect;
    static auto accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole;
    static auto accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void;
    static auto supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t;
    static auto element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void;
    static auto slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void;
    public:
    static const ::slint::private_api::ItemTreeVTable static_vtable;
    static auto create (class CandidateWindow const * parent) -> ::slint::ComponentHandle<CandidateWindow_root_1_toucharea_19>;
    ~CandidateWindow_root_1_toucharea_19 ();
    auto update_data ([[maybe_unused]] int i, [[maybe_unused]] const ::slint::SharedString &data) const -> void;
    auto init () -> void;
    auto layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo;
    auto flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    auto flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo;
    friend class vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow_root_1_toucharea_19>;
};

class CandidateWindow {
    public:
    template<typename T> auto global () const -> const T&;
    ::slint::cbindgen_private::ItemTreeWeak self_weak;
    private:
    std::shared_ptr<const SharedGlobals> globals;
    uint32_t tree_index_of_first_child;
    uint32_t tree_index;
    ::slint::private_api::Property<std::shared_ptr<::slint::Model<::slint::SharedString>>> field_root_1_candidates;
    ::slint::private_api::Property<float> field_root_1_content_natural_14_height;
    ::slint::private_api::Property<float> field_root_1_content_natural_14_preferred_height;
    ::slint::private_api::Property<float> field_root_1_content_natural_14_preferred_width;
    ::slint::private_api::Property<float> field_root_1_content_natural_14_width;
    ::slint::private_api::Property<float> field_root_1_content_natural_14_x;
    ::slint::private_api::Property<float> field_root_1_content_natural_14_y;
    ::slint::private_api::Property<bool> field_root_1_dark;
    ::slint::private_api::Property<::slint::SharedVector<float>> field_root_1_empty_15_layout_cache;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_15_layoutinfo_h;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_15_layoutinfo_v;
    ::slint::private_api::Property<::slint::SharedVector<float>> field_root_1_empty_16_layout_cache;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_16_layoutinfo_h;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_16_layoutinfo_v;
    ::slint::private_api::Property<::slint::SharedVector<float>> field_root_1_empty_5_layout_cache;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_5_layoutinfo_h;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_5_layoutinfo_v;
    ::slint::private_api::Property<::slint::SharedVector<float>> field_root_1_empty_6_layout_cache;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_6_layoutinfo_h;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_empty_6_layoutinfo_v;
    ::slint::private_api::Property<float> field_root_1_fixed_height;
    ::slint::private_api::Property<float> field_root_1_fixed_width;
    ::slint::private_api::Property<std::shared_ptr<::slint::Model<bool>>> field_root_1_learned;
    ::slint::private_api::Property<bool> field_root_1_loading;
    ::slint::private_api::Property<int> field_root_1_page;
    ::slint::private_api::Property<int> field_root_1_page_count;
    ::slint::private_api::Property<float> field_root_1_panel_height;
    ::slint::private_api::Property<float> field_root_1_panel_width;
    ::slint::private_api::Property<std::shared_ptr<::slint::Model<::slint::SharedString>>> field_root_1_rectangle_4_candidates;
    ::slint::private_api::Property<::slint::cbindgen_private::LayoutInfo> field_root_1_rectangle_4_layoutinfo_v;
    ::slint::private_api::Property<std::shared_ptr<::slint::Model<bool>>> field_root_1_rectangle_4_learned;
    ::slint::private_api::Property<float> field_root_1_rectangle_4_preferred_height;
    ::slint::private_api::Property<float> field_root_1_rectangle_4_width;
    ::slint::private_api::Property<float> field_root_1_rectangle_4_y;
    ::slint::private_api::Property<int> field_root_1_selected_index;
    ::slint::private_api::Callback<void()> field_root_1_content_natural_14_page_down_clicked;
    ::slint::private_api::Callback<void()> field_root_1_content_natural_14_page_up_clicked;
    ::slint::private_api::Callback<void(int)> field_root_1_content_natural_14_select_candidate;
    ::slint::private_api::Callback<void()> field_root_1_content_natural_14_settings_clicked;
    ::slint::private_api::Callback<void(int)> field_root_1_delete_candidate;
    ::slint::private_api::Property<uint8_t> callback_tracker_root_1_delete_candidate;
    ::slint::private_api::Callback<void()> field_root_1_dismiss;
    ::slint::private_api::Property<uint8_t> callback_tracker_root_1_dismiss;
    ::slint::private_api::Callback<void()> field_root_1_page_down_clicked;
    ::slint::private_api::Property<uint8_t> callback_tracker_root_1_page_down_clicked;
    ::slint::private_api::Callback<void()> field_root_1_page_up_clicked;
    ::slint::private_api::Property<uint8_t> callback_tracker_root_1_page_up_clicked;
    ::slint::private_api::Callback<void()> field_root_1_rectangle_4_page_down_clicked;
    ::slint::private_api::Callback<void()> field_root_1_rectangle_4_page_up_clicked;
    ::slint::private_api::Callback<void(int)> field_root_1_rectangle_4_select_candidate;
    ::slint::private_api::Callback<void()> field_root_1_rectangle_4_settings_clicked;
    ::slint::private_api::Callback<void(int)> field_root_1_select_candidate;
    ::slint::private_api::Property<uint8_t> callback_tracker_root_1_select_candidate;
    ::slint::private_api::Callback<void()> field_root_1_settings_clicked;
    ::slint::private_api::Property<uint8_t> callback_tracker_root_1_settings_clicked;
    CandidateControls_root_1 field_candidatecontrols_12;
    CandidateControls_root_1 field_candidatecontrols_22;
    ::slint::cbindgen_private::WindowItem field_root_1 = {};
    ::slint::cbindgen_private::TouchArea field_toucharea_2 = {};
    ::slint::cbindgen_private::BoxShadow field__shadow_3 = {};
    ::slint::cbindgen_private::BasicBorderRectangle field_rectangle_4 = {};
    ::slint::cbindgen_private::Empty field_empty_6 = {};
    ::slint::cbindgen_private::BoxShadow field_content_natural_shadow_13 = {};
    ::slint::cbindgen_private::BasicBorderRectangle field_content_natural_14 = {};
    ::slint::cbindgen_private::Empty field_empty_16 = {};
    ::slint::private_api::Repeater<class CandidateWindow_root_1_toucharea_9, ::slint::SharedString> repeater_0;
    ::slint::private_api::Conditional<class CandidateWindow_root_1_text_17> repeater_1;
    ::slint::private_api::Repeater<class CandidateWindow_root_1_toucharea_19, ::slint::SharedString> repeater_2;
    auto init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child) -> void;
    auto user_init () -> void;
    auto layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo;
    auto item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect;
    auto accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole;
    auto accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>;
    auto accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void;
    auto supported_accessibility_actions (uint32_t index) const -> uint32_t;
    auto ensure_instantiated () const -> bool;
    auto visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t;
    auto subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange;
    auto subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void;
    static auto visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t;
    static auto get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef;
    static auto get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange;
    static auto get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void;
    static auto get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void;
    static auto embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool;
    static auto subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t;
    static auto item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>;
    static auto item_array () -> const ::slint::private_api::ItemArray;
    static auto layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo;
    static auto ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool;
    static auto item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect;
    static auto accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole;
    static auto accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void;
    static auto supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t;
    static auto element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool;
    static auto window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void;
    static auto slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void;
    public:
    static const ::slint::private_api::ItemTreeVTable static_vtable;
    static auto create () -> ::slint::ComponentHandle<CandidateWindow>;
    ~CandidateWindow ();
    auto get_candidates () const -> std::shared_ptr<::slint::Model<::slint::SharedString>>;
    auto set_candidates (const std::shared_ptr<::slint::Model<::slint::SharedString>> &value) const -> void;
    auto get_dark () const -> bool;
    auto set_dark (const bool &value) const -> void;
    auto invoke_delete_candidate (int arg_0) const -> void;
    template<std::invocable<int> Functor> auto on_delete_candidate (Functor && callback_handler) const;
    auto invoke_dismiss () const -> void;
    template<std::invocable<> Functor> auto on_dismiss (Functor && callback_handler) const;
    auto get_learned () const -> std::shared_ptr<::slint::Model<bool>>;
    auto set_learned (const std::shared_ptr<::slint::Model<bool>> &value) const -> void;
    auto get_loading () const -> bool;
    auto set_loading (const bool &value) const -> void;
    auto get_natural_height () const -> float;
    private:
    auto set_natural_height (const float &) const = SLINT_DELETED_FUNCTION("property 'natural-height' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_natural_width () const -> float;
    private:
    auto set_natural_width (const float &) const = SLINT_DELETED_FUNCTION("property 'natural-width' is declared as 'out' (read-only). Declare it as 'in' or 'in-out' to enable the setter");
    public:
    auto get_page () const -> int;
    auto set_page (const int &value) const -> void;
    auto get_page_count () const -> int;
    auto set_page_count (const int &value) const -> void;
    auto invoke_page_down_clicked () const -> void;
    template<std::invocable<> Functor> auto on_page_down_clicked (Functor && callback_handler) const;
    auto invoke_page_up_clicked () const -> void;
    template<std::invocable<> Functor> auto on_page_up_clicked (Functor && callback_handler) const;
    auto get_panel_height () const -> float;
    auto set_panel_height (const float &value) const -> void;
    auto get_panel_width () const -> float;
    auto set_panel_width (const float &value) const -> void;
    auto invoke_select_candidate (int arg_0) const -> void;
    template<std::invocable<int> Functor> auto on_select_candidate (Functor && callback_handler) const;
    auto get_selected_index () const -> int;
    auto set_selected_index (const int &value) const -> void;
    auto invoke_settings_clicked () const -> void;
    template<std::invocable<> Functor> auto on_settings_clicked (Functor && callback_handler) const;
    auto show () -> void;
    auto hide () -> void;
    auto window () const -> ::slint::Window&;
    auto run () -> void;
    friend class CandidateTheme;
    friend class vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow>;
    friend class CandidateWindow_root_1_toucharea_9;
    friend class CandidateWindow_root_1_text_17;
    friend class CandidateWindow_root_1_toucharea_19;
    friend class ::slint::private_api::WindowAdapterRc;
    friend class CandidateWindow_root_1_toucharea_9;
    friend class CandidateWindow_root_1_text_17;
    friend class CandidateWindow_root_1_toucharea_19;
};

const uint8_t slint_embedded_resource_0[444] = { 0x3c
,0x73,0x76,0x67,0x20,0x78,0x6d,0x6c,0x6e,0x73,0x3d,0x22,0x68,0x74,0x74,0x70,0x3a
,0x2f,0x2f,0x77,0x77,0x77,0x2e,0x77,0x33,0x2e,0x6f,0x72,0x67,0x2f,0x32,0x30,0x30
,0x30,0x2f,0x73,0x76,0x67,0x22,0x20,0x77,0x69,0x64,0x74,0x68,0x3d,0x22,0x31,0x36
,0x22,0x20,0x68,0x65,0x69,0x67,0x68,0x74,0x3d,0x22,0x31,0x36,0x22,0x20,0x76,0x69
,0x65,0x77,0x42,0x6f,0x78,0x3d,0x22,0x30,0x20,0x30,0x20,0x31,0x36,0x20,0x31,0x36
,0x22,0x3e,0xa,0x20,0x20,0x3c,0x21,0x2d,0x2d,0x20,0xe8,0xae,0xbe,0xe7,0xbd,0xae
,0xe6,0xbb,0x91,0xe6,0x9d,0x86,0xe5,0x9b,0xbe,0xe6,0xa0,0x87,0xef,0xbc,0x88,0xe4
,0xb8,0x8e,0xe5,0x80,0x99,0xe9,0x80,0x89,0xe7,0xaa,0x97,0x20,0x6d,0x61,0x63,0x4f
,0x53,0x2f,0x57,0x69,0x6e,0x64,0x6f,0x77,0x73,0x20,0xe6,0x89,0x8b,0xe7,0xbb,0x98
,0xe5,0x8f,0x8c,0xe6,0xbb,0x91,0xe6,0x9d,0x86,0xe5,0x90,0x8c,0xe5,0xbd,0xa2,0xef
,0xbc,0x9b,0xe6,0x96,0x87,0xe4,0xbb,0xb6,0xe5,0x90,0x8d,0x20,0x67,0x65,0x61,0x72
,0x2e,0x73,0x76,0x67,0x20,0xe4,0xb8,0xba,0xe5,0x8e,0x86,0xe5,0x8f,0xb2,0xe6,0xb2
,0xbf,0xe7,0x94,0xa8,0xef,0xbc,0x89,0x20,0x2d,0x2d,0x3e,0xa,0x20,0x20,0x3c,0x67
,0x20,0x66,0x69,0x6c,0x6c,0x3d,0x22,0x6e,0x6f,0x6e,0x65,0x22,0x20,0x73,0x74,0x72
,0x6f,0x6b,0x65,0x3d,0x22,0x23,0x46,0x46,0x46,0x46,0x46,0x46,0x22,0x20,0x73,0x74
,0x72,0x6f,0x6b,0x65,0x2d,0x77,0x69,0x64,0x74,0x68,0x3d,0x22,0x31,0x2e,0x36,0x22
,0x20,0x73,0x74,0x72,0x6f,0x6b,0x65,0x2d,0x6c,0x69,0x6e,0x65,0x63,0x61,0x70,0x3d
,0x22,0x72,0x6f,0x75,0x6e,0x64,0x22,0x3e,0xa,0x20,0x20,0x20,0x20,0x3c,0x70,0x61
,0x74,0x68,0x20,0x64,0x3d,0x22,0x4d,0x32,0x20,0x35,0x68,0x35,0x2e,0x33,0x4d,0x31
,0x31,0x2e,0x37,0x20,0x35,0x48,0x31,0x34,0x22,0x2f,0x3e,0xa,0x20,0x20,0x20,0x20
,0x3c,0x63,0x69,0x72,0x63,0x6c,0x65,0x20,0x63,0x78,0x3d,0x22,0x39,0x2e,0x35,0x22
,0x20,0x63,0x79,0x3d,0x22,0x35,0x22,0x20,0x72,0x3d,0x22,0x32,0x2e,0x32,0x22,0x2f
,0x3e,0xa,0x20,0x20,0x20,0x20,0x3c,0x70,0x61,0x74,0x68,0x20,0x64,0x3d,0x22,0x4d
,0x32,0x20,0x31,0x31,0x68,0x32,0x2e,0x33,0x4d,0x38,0x2e,0x37,0x20,0x31,0x31,0x48
,0x31,0x34,0x22,0x2f,0x3e,0xa,0x20,0x20,0x20,0x20,0x3c,0x63,0x69,0x72,0x63,0x6c
,0x65,0x20,0x63,0x78,0x3d,0x22,0x36,0x2e,0x35,0x22,0x20,0x63,0x79,0x3d,0x22,0x31
,0x31,0x22,0x20,0x72,0x3d,0x22,0x32,0x2e,0x32,0x22,0x2f,0x3e,0xa,0x20,0x20,0x3c
,0x2f,0x67,0x3e,0xa,0x3c,0x2f,0x73,0x76,0x67,0x3e,0xa};

const uint8_t slint_embedded_resource_1[221] = { 0x3c
,0x73,0x76,0x67,0x20,0x78,0x6d,0x6c,0x6e,0x73,0x3d,0x22,0x68,0x74,0x74,0x70,0x3a
,0x2f,0x2f,0x77,0x77,0x77,0x2e,0x77,0x33,0x2e,0x6f,0x72,0x67,0x2f,0x32,0x30,0x30
,0x30,0x2f,0x73,0x76,0x67,0x22,0x20,0x77,0x69,0x64,0x74,0x68,0x3d,0x22,0x31,0x36
,0x22,0x20,0x68,0x65,0x69,0x67,0x68,0x74,0x3d,0x22,0x31,0x36,0x22,0x20,0x76,0x69
,0x65,0x77,0x42,0x6f,0x78,0x3d,0x22,0x30,0x20,0x30,0x20,0x31,0x36,0x20,0x31,0x36
,0x22,0x3e,0xa,0x20,0x20,0x3c,0x70,0x61,0x74,0x68,0x20,0x66,0x69,0x6c,0x6c,0x3d
,0x22,0x6e,0x6f,0x6e,0x65,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b,0x65,0x3d,0x22,0x23
,0x46,0x46,0x46,0x46,0x46,0x46,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b,0x65,0x2d,0x77
,0x69,0x64,0x74,0x68,0x3d,0x22,0x31,0x2e,0x39,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b
,0x65,0x2d,0x6c,0x69,0x6e,0x65,0x63,0x61,0x70,0x3d,0x22,0x72,0x6f,0x75,0x6e,0x64
,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b,0x65,0x2d,0x6c,0x69,0x6e,0x65,0x6a,0x6f,0x69
,0x6e,0x3d,0x22,0x72,0x6f,0x75,0x6e,0x64,0x22,0x20,0x64,0x3d,0x22,0x6d,0x34,0x2e
,0x32,0x20,0x39,0x2e,0x36,0x20,0x33,0x2e,0x38,0x2d,0x34,0x20,0x33,0x2e,0x38,0x20
,0x34,0x22,0x2f,0x3e,0xa,0x3c,0x2f,0x73,0x76,0x67,0x3e,0xa};

const uint8_t slint_embedded_resource_2[221] = { 0x3c
,0x73,0x76,0x67,0x20,0x78,0x6d,0x6c,0x6e,0x73,0x3d,0x22,0x68,0x74,0x74,0x70,0x3a
,0x2f,0x2f,0x77,0x77,0x77,0x2e,0x77,0x33,0x2e,0x6f,0x72,0x67,0x2f,0x32,0x30,0x30
,0x30,0x2f,0x73,0x76,0x67,0x22,0x20,0x77,0x69,0x64,0x74,0x68,0x3d,0x22,0x31,0x36
,0x22,0x20,0x68,0x65,0x69,0x67,0x68,0x74,0x3d,0x22,0x31,0x36,0x22,0x20,0x76,0x69
,0x65,0x77,0x42,0x6f,0x78,0x3d,0x22,0x30,0x20,0x30,0x20,0x31,0x36,0x20,0x31,0x36
,0x22,0x3e,0xa,0x20,0x20,0x3c,0x70,0x61,0x74,0x68,0x20,0x66,0x69,0x6c,0x6c,0x3d
,0x22,0x6e,0x6f,0x6e,0x65,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b,0x65,0x3d,0x22,0x23
,0x46,0x46,0x46,0x46,0x46,0x46,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b,0x65,0x2d,0x77
,0x69,0x64,0x74,0x68,0x3d,0x22,0x31,0x2e,0x39,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b
,0x65,0x2d,0x6c,0x69,0x6e,0x65,0x63,0x61,0x70,0x3d,0x22,0x72,0x6f,0x75,0x6e,0x64
,0x22,0x20,0x73,0x74,0x72,0x6f,0x6b,0x65,0x2d,0x6c,0x69,0x6e,0x65,0x6a,0x6f,0x69
,0x6e,0x3d,0x22,0x72,0x6f,0x75,0x6e,0x64,0x22,0x20,0x64,0x3d,0x22,0x6d,0x34,0x2e
,0x32,0x20,0x36,0x2e,0x34,0x20,0x33,0x2e,0x38,0x20,0x34,0x20,0x33,0x2e,0x38,0x2d
,0x34,0x22,0x2f,0x3e,0xa,0x3c,0x2f,0x73,0x76,0x67,0x3e,0xa};

inline const ::slint::private_api::ItemTreeVTable CandidateItem_root_1_text_7::static_vtable = { visit_children, get_item_ref, get_subtree_range, get_subtree, get_item_tree, parent_node, embed_component, subtree_index, layout_info, ensure_instantiated, item_geometry, accessible_role, accessible_string_property, accessibility_action, supported_accessibility_actions, element_infos, element_testable_properties, element_testable_property_value, window_adapter, slint_context, ::slint::private_api::drop_in_place<CandidateItem_root_1_text_7>, ::slint::private_api::dealloc };

inline auto CandidateItem_root_1_text_7::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateItem_root_1 const *parent) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    self->globals = globals;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    self->parent = vtable::VRcMapped<::slint::private_api::ItemTreeVTable, const CandidateItem_root_1>(parent->self_weak.lock().value(), parent);
    self->field_text_7.color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_selected.get(); })) ? ::slint::Color::from_argb_encoded(+4.294967295e9) : (self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.2813894e9) : ::slint::Color::from_argb_encoded(+4.280584765e9))));
                        });
    self->field_text_7.font_size.set(20);
    self->field_text_7.font_weight.set(::slint::private_api::saturating_float_to_int(700));
    self->field_text_7.height.set(22.666666666666664);
    self->field_text_7.text.set(::slint::SharedString(u8"*"));
    self->field_text_7.vertical_alignment.set(::slint::cbindgen_private::TextVerticalAlignment::Center);
    self->field_text_7.width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_3_layout_cache.get(), 5, 0, 2); }));
                        });
    self->field_text_7.font_size.set_constant();
    self->field_text_7.font_weight.set_constant();
    self->field_text_7.height.set_constant();
    self->field_text_7.horizontal_alignment.set_constant();
    self->field_text_7.max_lines.set_constant();
    self->field_text_7.text.set_constant();
    self->field_text_7.vertical_alignment.set_constant();
}

inline auto CandidateItem_root_1_text_7::user_init () -> void{
    [[maybe_unused]] auto self = this;
}

inline auto CandidateItem_root_1_text_7::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_7), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index) : ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_7), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index);
}

inline auto CandidateItem_root_1_text_7::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(22.666666666666664), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_3_layout_cache.get(), 5, 0, 2); }))), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_3_layout_cache.get(), 4, 0, 2); }))), float(2.6666666666666665)));
    }
    return {};
}

inline auto CandidateItem_root_1_text_7::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::cbindgen_private::AccessibleRole::Text;
    }
    return {};
}

inline auto CandidateItem_root_1_text_7::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
        case (0 << 8) | uintptr_t(::slint::cbindgen_private::AccessibleStringProperty::Label): return ::slint::SharedString(u8"*");
    }
    return {};
}

inline auto CandidateItem_root_1_text_7::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    return ;
}

inline auto CandidateItem_root_1_text_7::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    return {};
}

inline auto CandidateItem_root_1_text_7::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    return _changed;
}

inline auto CandidateItem_root_1_text_7::visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t{
    static const auto dyn_visit = [] (const void *base,  [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor, [[maybe_unused]] uint32_t dyn_index) -> uint64_t {
        [[maybe_unused]] auto self = reinterpret_cast<const CandidateItem_root_1_text_7*>(base);
        std::abort();
    };
    auto self = reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance);
    auto self_rc = self->self_weak.lock()->into_dyn();
    return ::slint::cbindgen_private::slint_visit_item_tree(&self_rc, get_item_tree(component), index, order, visitor, dyn_visit);
}

inline auto CandidateItem_root_1_text_7::get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef{
    return ::slint::private_api::get_item_ref(component, get_item_tree(component), item_array(), index);
}

inline auto CandidateItem_root_1_text_7::get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange{
        std::abort();
}

inline auto CandidateItem_root_1_text_7::get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void{
        std::abort();
}

inline auto CandidateItem_root_1_text_7::get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    return item_tree();
}

inline auto CandidateItem_root_1_text_7::parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance);
    if (auto parent = self->parent.lock()) {
        *result = { (*parent)->self_weak, (*parent)->tree_index_of_first_child + 3 };
    }
}

inline auto CandidateItem_root_1_text_7::embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool{
    return false; /* todo! */
}

inline auto CandidateItem_root_1_text_7::subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t{
    return std::numeric_limits<uintptr_t>::max();
}

inline auto CandidateItem_root_1_text_7::item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    static const ::slint::private_api::ItemTreeNode children[] {
        ::slint::private_api::make_item_node(0, 1, 0, 0, true) };
    return ::slint::private_api::make_slice(std::span(children));
}

inline auto CandidateItem_root_1_text_7::item_array () -> const ::slint::private_api::ItemArray{
    static const ::slint::private_api::ItemArrayEntry items[] {
        { SLINT_GET_ITEM_VTABLE(SimpleTextVTable),  offsetof(CandidateItem_root_1_text_7, field_text_7) } };
    return ::slint::private_api::make_slice(std::span(items));
}

inline auto CandidateItem_root_1_text_7::layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo{
    return reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->layout_info(o);
}

inline auto CandidateItem_root_1_text_7::ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool{
    return reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->ensure_instantiated();
}

inline auto CandidateItem_root_1_text_7::item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect{
    return reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->item_geometry(index);
}

inline auto CandidateItem_root_1_text_7::accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole{
    return reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->accessible_role(index);
}

inline auto CandidateItem_root_1_text_7::accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    if (auto r = reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->accessible_string_property(index, what)) { *result = *r; return true; } else { return false; }
}

inline auto CandidateItem_root_1_text_7::accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void{
    reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->accessibility_action(index, *action);
}

inline auto CandidateItem_root_1_text_7::supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t{
    return reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->supported_accessibility_actions(index);
}

inline auto CandidateItem_root_1_text_7::element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateItem_root_1_text_7::element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateItem_root_1_text_7::element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateItem_root_1_text_7::window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void{
    *reinterpret_cast<::slint::private_api::WindowAdapterRc*>(result) = reinterpret_cast<const CandidateItem_root_1_text_7*>(component.instance)->globals->window().window_handle();
}

inline auto CandidateItem_root_1_text_7::slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void{
}

inline auto CandidateItem_root_1_text_7::create (class CandidateItem_root_1 const * parent) -> ::slint::ComponentHandle<CandidateItem_root_1_text_7>{
    auto self_rc = vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateItem_root_1_text_7>::make();
    auto self = const_cast<CandidateItem_root_1_text_7 *>(&*self_rc);
    self->self_weak = vtable::VWeak(self_rc).into_dyn();
    ::slint::private_api::register_item_tree(&self_rc.into_dyn(), parent->globals->m_window);
    self->init(std::to_address(parent->globals), self->self_weak, 0, 1 , parent);
    return ::slint::ComponentHandle<CandidateItem_root_1_text_7>{ self_rc };
}

inline CandidateItem_root_1_text_7::~CandidateItem_root_1_text_7 (){
    if (auto &window = globals->m_window) window->window_handle().unregister_item_tree(this, item_array());
}

inline auto CandidateItem_root_1_text_7::init () -> void{
    user_init();
}

inline auto CandidateItem_root_1_text_7::layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo{
    [[maybe_unused]] auto self = this; return { layout_info({&static_vtable, const_cast<void *>(static_cast<const void *>(this))}, o), {}, {} };
}

inline auto CandidateItem_root_1_text_7::layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo{
    [[maybe_unused]] auto self = this; [[maybe_unused]] auto o = ::slint::cbindgen_private::Orientation::Vertical; return { (::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_7), ::slint::cbindgen_private::Orientation::Vertical, cross_width, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index)), {}, {} };
}

inline auto CandidateItem_root_1_text_7::flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    auto base = layout_item_info(o, child_index); return { base.constraint, { base.cross_axis_self_alignment, base.layout_order } };
}

inline auto CandidateItem_root_1_text_7::flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    return flexbox_layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline auto CandidateItem_root_1::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    self->globals = globals;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    self->field_root_1.background.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->field_root_1_selected.get() ? ::slint::Color::from_argb_encoded(+4.278216427e9) : ::slint::Color::from_argb_encoded(0)));
                        });
    self->field_root_1.border_radius.set(10.666666666666666);
    self->field_root_1_empty_3_layout_cache.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ std::array<int, 2> repeated_indices_array;   std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;cells_vector.push_back({ [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = self->field_root_1_rectangle_4_layoutinfo_h.get();;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(22.666666666666664, layout_info.max_percent, 22.666666666666664, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) });cells_vector.push_back({ [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_6), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 3 - 1)) });self->repeater_0.track_instance_changes();repeated_indices_array[0] = cells_vector.size();repeated_indices_array[1] = self->repeater_0.len();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_0.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Horizontal, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_0.len());
                                }::slint::cbindgen_private::Slice<int> repeated_indices = ::slint::private_api::make_slice(std::span(repeated_indices_array)); ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::solve_box_layout([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4){ ::slint::cbindgen_private::BoxLayoutData o{}; o.alignment = a_0; o.cells = a_1; o.padding = a_2; o.size = a_3; o.spacing = a_4; return o; }(::slint::cbindgen_private::LayoutAlignment::Center, cells, [&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }((self->field_root_1_first.get() ? 13.333333333333332 : 10.666666666666666), (self->field_root_1_first.get() ? 13.333333333333332 : 10.666666666666666)), self->field_root_1_width.get(), 6.6),repeated_indices); }();
                        });
    self->field_root_1_empty_3_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{    std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;cells_vector.push_back({ [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = self->field_root_1_rectangle_4_layoutinfo_h.get();;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(22.666666666666664, layout_info.max_percent, 22.666666666666664, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) });cells_vector.push_back({ [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_6), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 3 - 1)) });self->repeater_0.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_0.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Horizontal, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_0.len());
                                } ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::box_layout_info(cells,6.6,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }((self->field_root_1_first.get() ? 13.333333333333332 : 10.666666666666666), (self->field_root_1_first.get() ? 13.333333333333332 : 10.666666666666666)),::slint::cbindgen_private::LayoutAlignment::Center); }();
                        });
    self->field_root_1_empty_3_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{    std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;cells_vector.push_back({ [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(self->field_root_1_text_5_implicit_layoutinfo_v.get().max, 100, self->field_root_1_text_5_implicit_layoutinfo_v.get().min, 0, self->field_root_1_text_5_implicit_layoutinfo_v.get().preferred, self->field_root_1_text_5_implicit_layoutinfo_v.get().stretch));;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(25.333333333333332, layout_info.max_percent, 25.333333333333332, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) });cells_vector.push_back({ [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_6), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 3 - 1)) });self->repeater_0.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_0.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_0.len());
                                } ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::box_layout_info_ortho(cells,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(2.6666666666666665, 2.6666666666666665)); }();
                        });
    self->field_root_1_first.set(false);
    self->field_root_1_index.set(::slint::SharedString(u8""));
    self->field_root_1_learned.set(false);
    self->field_root_1_preferred_width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_3_layoutinfo_h.get()).preferred;
                        });
    self->field_root_1_rectangle_4_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(self->field_root_1_text_5_implicit_layoutinfo_h.get().max, 100, self->field_root_1_text_5_implicit_layoutinfo_h.get().min, 0, self->field_root_1_text_5_implicit_layoutinfo_h.get().preferred, self->field_root_1_text_5_implicit_layoutinfo_h.get().stretch));
                        });
    self->field_root_1_selected.set(false);
    self->field_root_1_text.set(::slint::SharedString(u8""));
    self->field_root_1_text_5_implicit_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_5), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 5 - 1);
                        });
    self->field_root_1_text_5_implicit_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_5), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 5 - 1);
                        });
    self->field_root_1_width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_3_layoutinfo_h.get()).preferred;
                        });
    self->field_root_clip_2.border_bottom_left_radius.set(10.666666666666666);
    self->field_root_clip_2.border_bottom_right_radius.set(10.666666666666666);
    self->field_root_clip_2.border_top_left_radius.set(10.666666666666666);
    self->field_root_clip_2.border_top_right_radius.set(10.666666666666666);
    self->field_root_clip_2.clip.set(true);
    self->field_rectangle_4.background.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->field_root_1_selected.get() ? ::slint::Color::from_argb_encoded(+4.294967295e9) : (self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.280431443e9) : ::slint::Color::from_argb_encoded(+4.294967295e9))));
                        });
    self->field_rectangle_4.border_color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.283325557e9) : ::slint::Color::from_argb_encoded(+4.291019715e9)));
                        });
    self->field_rectangle_4.border_radius.set(5.333333333333333);
    self->field_rectangle_4.border_width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (self->field_root_1_selected.get() ? 0 : 1.3333333333333333);
                        });
    self->field_text_5.color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->field_root_1_selected.get() ? ::slint::Color::from_argb_encoded(+4.278216427e9) : (self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.29411302e9) : ::slint::Color::from_argb_encoded(+4.280098079e9))));
                        });
    self->field_text_5.font_size.set(14.666666666666666);
    self->field_text_5.font_weight.set(::slint::private_api::saturating_float_to_int(600));
    self->field_text_5.height.set(25.333333333333332);
    self->field_text_5.horizontal_alignment.set(::slint::cbindgen_private::TextHorizontalAlignment::Center);
    self->field_text_5.text.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_index.get();
                        });
    self->field_text_5.vertical_alignment.set(::slint::cbindgen_private::TextVerticalAlignment::Center);
    self->field_text_5.width.set(22.666666666666664);
    self->field_text_6.color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->field_root_1_selected.get() ? ::slint::Color::from_argb_encoded(+4.294967295e9) : (self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.29411302e9) : ::slint::Color::from_argb_encoded(+4.280098079e9))));
                        });
    self->field_text_6.font_size.set(20);
    self->field_text_6.height.set(22.666666666666664);
    self->field_text_6.text.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_text.get();
                        });
    self->field_text_6.vertical_alignment.set(::slint::cbindgen_private::TextVerticalAlignment::Center);
    self->field_text_6.width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_empty_3_layout_cache.get()[3];
                        });
    self->field_root_1.border_color.set_constant();
    self->field_root_1.border_radius.set_constant();
    self->field_root_1.border_width.set_constant();
    self->field_root_clip_2.border_bottom_left_radius.set_constant();
    self->field_root_clip_2.border_bottom_right_radius.set_constant();
    self->field_root_clip_2.border_top_left_radius.set_constant();
    self->field_root_clip_2.border_top_right_radius.set_constant();
    self->field_root_clip_2.border_width.set_constant();
    self->field_root_clip_2.is_visibility_clip.set_constant();
    self->field_rectangle_4.border_radius.set_constant();
    self->field_text_5.font_size.set_constant();
    self->field_text_5.font_weight.set_constant();
    self->field_text_5.height.set_constant();
    self->field_text_5.horizontal_alignment.set_constant();
    self->field_text_5.max_lines.set_constant();
    self->field_text_5.vertical_alignment.set_constant();
    self->field_text_5.width.set_constant();
    self->field_text_6.font_size.set_constant();
    self->field_text_6.font_weight.set_constant();
    self->field_text_6.height.set_constant();
    self->field_text_6.horizontal_alignment.set_constant();
    self->field_text_6.max_lines.set_constant();
    self->field_text_6.vertical_alignment.set_constant();
    self->repeater_0.set_model_binding([self] { (void)self; return self->field_root_1_learned.get(); });
}

inline auto CandidateItem_root_1::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? [&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_3_layoutinfo_h.get());;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_3_layoutinfo_h.get()).preferred, layout_info.max_percent, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_3_layoutinfo_h.get()).preferred, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }() : [&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_3_layoutinfo_v.get());;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(28, layout_info.max_percent, 28, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }();
}

inline auto CandidateItem_root_1::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(28), float(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_3_layoutinfo_h.get()).preferred), float(self->field_root_1_x.get()), float(self->field_root_1_y.get())));
        case 1: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(28), float(self->field_root_1_preferred_width.get()), float(0), float(0)));
        case 2: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(25.333333333333332), float(22.666666666666664), float(self->field_root_1_empty_3_layout_cache.get()[0]), float(2.6666666666666665)));
        case 3: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(22.666666666666664), float(self->field_root_1_empty_3_layout_cache.get()[3]), float(self->field_root_1_empty_3_layout_cache.get()[2]), float(2.6666666666666665)));
        case 5: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(25.333333333333332), float(22.666666666666664), float(0), float(0)));
    }
    return {};
}

inline auto CandidateItem_root_1::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 3: return ::slint::cbindgen_private::AccessibleRole::Text;
        case 5: return ::slint::cbindgen_private::AccessibleRole::Text;
    }
    return {};
}

inline auto CandidateItem_root_1::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
        case (3 << 8) | uintptr_t(::slint::cbindgen_private::AccessibleStringProperty::Label): return self->field_root_1_text.get();
        case (5 << 8) | uintptr_t(::slint::cbindgen_private::AccessibleStringProperty::Label): return self->field_root_1_index.get();
    }
    return {};
}

inline auto CandidateItem_root_1::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    return ;
}

inline auto CandidateItem_root_1::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    return {};
}

inline auto CandidateItem_root_1::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    _changed |= self->repeater_0.ensure_updated(self);
    return _changed;
}

inline auto CandidateItem_root_1::visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t{
        auto self = this;
        switch(dyn_index) { 
        case 0: {
                return self->repeater_0.visit(order, visitor);
            } };
        std::abort();
}

inline auto CandidateItem_root_1::subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0: {
                self->repeater_0.track_instance_changes();
                return self->repeater_0.index_range();
            } };
        std::abort();
}

inline auto CandidateItem_root_1::subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0: {
                *result = self->repeater_0.instance_at(subtree_index);
                return;
            } };
        std::abort();
}

inline const ::slint::private_api::ItemTreeVTable CandidateControls_root_1_rectangle_5::static_vtable = { visit_children, get_item_ref, get_subtree_range, get_subtree, get_item_tree, parent_node, embed_component, subtree_index, layout_info, ensure_instantiated, item_geometry, accessible_role, accessible_string_property, accessibility_action, supported_accessibility_actions, element_infos, element_testable_properties, element_testable_property_value, window_adapter, slint_context, ::slint::private_api::drop_in_place<CandidateControls_root_1_rectangle_5>, ::slint::private_api::dealloc };

inline auto CandidateControls_root_1_rectangle_5::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateControls_root_1 const *parent) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    self->globals = globals;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    self->parent = vtable::VRcMapped<::slint::private_api::ItemTreeVTable, const CandidateControls_root_1>(parent->self_weak.lock().value(), parent);
    self->field_rectangle_5_empty_6_layout_cache.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::solve_box_layout([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4){ ::slint::cbindgen_private::BoxLayoutData o{}; o.alignment = a_0; o.cells = a_1; o.padding = a_2; o.size = a_3; o.spacing = a_4; return o; }(::slint::cbindgen_private::LayoutAlignment::Center, ::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 3>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, self->field_rectangle_5_image_8_implicit_layoutinfo_v.get().preferred, 0));;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(12, layout_info.max_percent, 12, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_9), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 2 - 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(21.333333333333332, layout_info.max_percent, 21.333333333333332, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, self->field_rectangle_5_image_11_implicit_layoutinfo_v.get().preferred, 0));;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(12, layout_info.max_percent, 12, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ) }.data(), 3), [&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0), ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_height.get(); })), 0),::slint::private_api::make_slice<int>(std::array<int, 0>{  }.data(), 0));
                        });
    self->field_rectangle_5_empty_6_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::box_layout_info_ortho(::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 3>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(ImageItemVTable), const_cast<::slint::cbindgen_private::ImageItem*>(&self->field_image_8), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 4 - 1).preferred, 0))) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_9), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 2 - 1)) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(ImageItemVTable), const_cast<::slint::cbindgen_private::ImageItem*>(&self->field_image_11), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 5 - 1).preferred, 0))) ) }.data(), 3),[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0));
                        });
    self->field_rectangle_5_empty_6_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::box_layout_info(::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 3>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, self->field_rectangle_5_image_8_implicit_layoutinfo_v.get().preferred, 0));;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(12, layout_info.max_percent, 12, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_9), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 2 - 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(21.333333333333332, layout_info.max_percent, 21.333333333333332, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, self->field_rectangle_5_image_11_implicit_layoutinfo_v.get().preferred, 0));;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(12, layout_info.max_percent, 12, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ) }.data(), 3),0,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0),::slint::cbindgen_private::LayoutAlignment::Center);
                        });
    self->field_rectangle_5_image_11_implicit_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(ImageItemVTable), const_cast<::slint::cbindgen_private::ImageItem*>(&self->field_image_11), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 5 - 1);
                        });
    self->field_rectangle_5_image_8_implicit_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(ImageItemVTable), const_cast<::slint::cbindgen_private::ImageItem*>(&self->field_image_8), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index_of_first_child + 4 - 1);
                        });
    self->field_toucharea_7.clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    ::slint::private_api::optional_then(self->parent.lock(), [&](auto&&x) { x->field_root_1_page_up_clicked.call(); });
                });
    self->field_toucharea_7.enabled.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page.get(); })) > 0);
                        });
    self->field_toucharea_7.mouse_cursor.set(::slint::cbindgen_private::MouseCursorInner(::slint::cbindgen_private::BuiltInMouseCursor::Pointer));
    self->field_image_8.colorize.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page.get(); })) > 0 ? ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.286155688e9) : ::slint::Color::from_argb_encoded(+4.286874761e9))) : ::slint::private_api::call_builtin(::slint::cbindgen_private::slint_builtin_color_with_alpha, ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.286155688e9) : ::slint::Color::from_argb_encoded(+4.286874761e9))), 0.33));
                        });
    self->field_image_8.height.set(10.666666666666666);
    self->field_image_8.source.set(::slint::private_api::load_image_from_embedded_data(slint_embedded_resource_1, "svg"));
    self->field_image_8.width.set(10.666666666666666);
    self->field_text_9.color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.287867335e9) : ::slint::Color::from_argb_encoded(+4.285295727e9)));
                        });
    self->field_text_9.font_size.set(14.666666666666666);
    self->field_text_9.font_weight.set(::slint::private_api::saturating_float_to_int(600));
    self->field_text_9.height.set(21.333333333333332);
    self->field_text_9.horizontal_alignment.set(::slint::cbindgen_private::TextHorizontalAlignment::Center);
    self->field_text_9.text.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((::slint::SharedString::from_number((::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page.get(); })) + 1)) + ::slint::SharedString(u8"/")) + ::slint::SharedString::from_number(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page_count.get(); }))));
                        });
    self->field_text_9.vertical_alignment.set(::slint::cbindgen_private::TextVerticalAlignment::Center);
    self->field_text_9.width.set(50.666666666666664);
    self->field_toucharea_10.clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    ::slint::private_api::optional_then(self->parent.lock(), [&](auto&&x) { x->field_root_1_page_down_clicked.call(); });
                });
    self->field_toucharea_10.enabled.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page.get(); })) + 1) < ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page_count.get(); })));
                        });
    self->field_toucharea_10.mouse_cursor.set(::slint::cbindgen_private::MouseCursorInner(::slint::cbindgen_private::BuiltInMouseCursor::Pointer));
    self->field_image_11.colorize.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page.get(); })) + 1) < ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_page_count.get(); })) ? ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.286155688e9) : ::slint::Color::from_argb_encoded(+4.286874761e9))) : ::slint::private_api::call_builtin(::slint::cbindgen_private::slint_builtin_color_with_alpha, ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.286155688e9) : ::slint::Color::from_argb_encoded(+4.286874761e9))), 0.33));
                        });
    self->field_image_11.height.set(10.666666666666666);
    self->field_image_11.source.set(::slint::private_api::load_image_from_embedded_data(slint_embedded_resource_2, "svg"));
    self->field_image_11.width.set(10.666666666666666);
    self->field_toucharea_7.mouse_cursor.set_constant();
    self->field_image_8.height.set_constant();
    self->field_image_8.image_fit.set_constant();
    self->field_image_8.image_rendering.set_constant();
    self->field_image_8.source.set_constant();
    self->field_image_8.width.set_constant();
    self->field_text_9.font_size.set_constant();
    self->field_text_9.font_weight.set_constant();
    self->field_text_9.height.set_constant();
    self->field_text_9.horizontal_alignment.set_constant();
    self->field_text_9.max_lines.set_constant();
    self->field_text_9.vertical_alignment.set_constant();
    self->field_text_9.width.set_constant();
    self->field_toucharea_10.mouse_cursor.set_constant();
    self->field_image_11.height.set_constant();
    self->field_image_11.image_fit.set_constant();
    self->field_image_11.image_rendering.set_constant();
    self->field_image_11.source.set_constant();
    self->field_image_11.width.set_constant();
}

inline auto CandidateControls_root_1_rectangle_5::user_init () -> void{
    [[maybe_unused]] auto self = this;
}

inline auto CandidateControls_root_1_rectangle_5::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_rectangle_5_empty_6_layoutinfo_h.get()) : ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_rectangle_5_empty_6_layoutinfo_v.get());
}

inline auto CandidateControls_root_1_rectangle_5::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_height.get(); }))), float(50.666666666666664), float(39.99999999999999), float(0)));
        case 1: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(12), float(50.666666666666664), float(0), float(self->field_rectangle_5_empty_6_layout_cache.get()[0])));
        case 2: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(21.333333333333332), float(50.666666666666664), float(0), float(self->field_rectangle_5_empty_6_layout_cache.get()[2])));
        case 3: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(12), float(50.666666666666664), float(0), float(self->field_rectangle_5_empty_6_layout_cache.get()[4])));
        case 4: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(10.666666666666666), float(10.666666666666666), float(20), float(0.666666666666667)));
        case 5: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(10.666666666666666), float(10.666666666666666), float(20), float(0.666666666666667)));
    }
    return {};
}

inline auto CandidateControls_root_1_rectangle_5::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 2: return ::slint::cbindgen_private::AccessibleRole::Text;
        case 4: return ::slint::cbindgen_private::AccessibleRole::Image;
        case 5: return ::slint::cbindgen_private::AccessibleRole::Image;
    }
    return {};
}

inline auto CandidateControls_root_1_rectangle_5::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
        case (2 << 8) | uintptr_t(::slint::cbindgen_private::AccessibleStringProperty::Label): return self->field_text_9.text.get();
    }
    return {};
}

inline auto CandidateControls_root_1_rectangle_5::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    return ;
}

inline auto CandidateControls_root_1_rectangle_5::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    return {};
}

inline auto CandidateControls_root_1_rectangle_5::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    return _changed;
}

inline auto CandidateControls_root_1_rectangle_5::visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t{
    static const auto dyn_visit = [] (const void *base,  [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor, [[maybe_unused]] uint32_t dyn_index) -> uint64_t {
        [[maybe_unused]] auto self = reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(base);
        std::abort();
    };
    auto self = reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance);
    auto self_rc = self->self_weak.lock()->into_dyn();
    return ::slint::cbindgen_private::slint_visit_item_tree(&self_rc, get_item_tree(component), index, order, visitor, dyn_visit);
}

inline auto CandidateControls_root_1_rectangle_5::get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef{
    return ::slint::private_api::get_item_ref(component, get_item_tree(component), item_array(), index);
}

inline auto CandidateControls_root_1_rectangle_5::get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange{
        std::abort();
}

inline auto CandidateControls_root_1_rectangle_5::get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void{
        std::abort();
}

inline auto CandidateControls_root_1_rectangle_5::get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    return item_tree();
}

inline auto CandidateControls_root_1_rectangle_5::parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance);
    if (auto parent = self->parent.lock()) {
        *result = { (*parent)->self_weak, (*parent)->tree_index_of_first_child + 2 };
    }
}

inline auto CandidateControls_root_1_rectangle_5::embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool{
    return false; /* todo! */
}

inline auto CandidateControls_root_1_rectangle_5::subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t{
    return std::numeric_limits<uintptr_t>::max();
}

inline auto CandidateControls_root_1_rectangle_5::item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    static const ::slint::private_api::ItemTreeNode children[] {
        ::slint::private_api::make_item_node(3, 1, 0, 0, false), 
::slint::private_api::make_item_node(1, 4, 0, 1, false), 
::slint::private_api::make_item_node(0, 5, 0, 2, true), 
::slint::private_api::make_item_node(1, 5, 0, 3, false), 
::slint::private_api::make_item_node(0, 5, 1, 4, true), 
::slint::private_api::make_item_node(0, 6, 3, 5, true) };
    return ::slint::private_api::make_slice(std::span(children));
}

inline auto CandidateControls_root_1_rectangle_5::item_array () -> const ::slint::private_api::ItemArray{
    static const ::slint::private_api::ItemArrayEntry items[] {
        { SLINT_GET_ITEM_VTABLE(EmptyVTable),  offsetof(CandidateControls_root_1_rectangle_5, field_rectangle_5) }, 
{ SLINT_GET_ITEM_VTABLE(TouchAreaVTable),  offsetof(CandidateControls_root_1_rectangle_5, field_toucharea_7) }, 
{ SLINT_GET_ITEM_VTABLE(SimpleTextVTable),  offsetof(CandidateControls_root_1_rectangle_5, field_text_9) }, 
{ SLINT_GET_ITEM_VTABLE(TouchAreaVTable),  offsetof(CandidateControls_root_1_rectangle_5, field_toucharea_10) }, 
{ SLINT_GET_ITEM_VTABLE(ImageItemVTable),  offsetof(CandidateControls_root_1_rectangle_5, field_image_8) }, 
{ SLINT_GET_ITEM_VTABLE(ImageItemVTable),  offsetof(CandidateControls_root_1_rectangle_5, field_image_11) } };
    return ::slint::private_api::make_slice(std::span(items));
}

inline auto CandidateControls_root_1_rectangle_5::layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo{
    return reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->layout_info(o);
}

inline auto CandidateControls_root_1_rectangle_5::ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool{
    return reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->ensure_instantiated();
}

inline auto CandidateControls_root_1_rectangle_5::item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect{
    return reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->item_geometry(index);
}

inline auto CandidateControls_root_1_rectangle_5::accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole{
    return reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->accessible_role(index);
}

inline auto CandidateControls_root_1_rectangle_5::accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    if (auto r = reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->accessible_string_property(index, what)) { *result = *r; return true; } else { return false; }
}

inline auto CandidateControls_root_1_rectangle_5::accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void{
    reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->accessibility_action(index, *action);
}

inline auto CandidateControls_root_1_rectangle_5::supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t{
    return reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->supported_accessibility_actions(index);
}

inline auto CandidateControls_root_1_rectangle_5::element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateControls_root_1_rectangle_5::element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateControls_root_1_rectangle_5::element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateControls_root_1_rectangle_5::window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void{
    *reinterpret_cast<::slint::private_api::WindowAdapterRc*>(result) = reinterpret_cast<const CandidateControls_root_1_rectangle_5*>(component.instance)->globals->window().window_handle();
}

inline auto CandidateControls_root_1_rectangle_5::slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void{
}

inline auto CandidateControls_root_1_rectangle_5::create (class CandidateControls_root_1 const * parent) -> ::slint::ComponentHandle<CandidateControls_root_1_rectangle_5>{
    auto self_rc = vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateControls_root_1_rectangle_5>::make();
    auto self = const_cast<CandidateControls_root_1_rectangle_5 *>(&*self_rc);
    self->self_weak = vtable::VWeak(self_rc).into_dyn();
    ::slint::private_api::register_item_tree(&self_rc.into_dyn(), parent->globals->m_window);
    self->init(std::to_address(parent->globals), self->self_weak, 0, 1 , parent);
    return ::slint::ComponentHandle<CandidateControls_root_1_rectangle_5>{ self_rc };
}

inline CandidateControls_root_1_rectangle_5::~CandidateControls_root_1_rectangle_5 (){
    if (auto &window = globals->m_window) window->window_handle().unregister_item_tree(this, item_array());
}

inline auto CandidateControls_root_1_rectangle_5::init () -> void{
    user_init();
}

inline auto CandidateControls_root_1_rectangle_5::layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo{
    [[maybe_unused]] auto self = this; return { layout_info({&static_vtable, const_cast<void *>(static_cast<const void *>(this))}, o), {}, {} };
}

inline auto CandidateControls_root_1_rectangle_5::layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo{
    return layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline auto CandidateControls_root_1_rectangle_5::flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    auto base = layout_item_info(o, child_index); return { base.constraint, { base.cross_axis_self_alignment, base.layout_order } };
}

inline auto CandidateControls_root_1_rectangle_5::flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    return flexbox_layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline auto CandidateControls_root_1::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    self->globals = globals;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    self->field_root_1_loading.set(false);
    self->field_root_1_page.set(::slint::private_api::saturating_float_to_int(0));
    self->field_root_1_page_count.set(::slint::private_api::saturating_float_to_int(0));
    self->field_rectangle_2.background.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.281679958e9) : ::slint::Color::from_argb_encoded(+4.293783021e9)));
                        });
    self->field_toucharea_3.clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    self->field_root_1_settings_clicked.call();
                });
    self->field_toucharea_3.enabled.set(true);
    self->field_toucharea_3.mouse_cursor.set(::slint::cbindgen_private::MouseCursorInner(::slint::cbindgen_private::BuiltInMouseCursor::Pointer));
    self->field_image_4.colorize.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.287867335e9) : ::slint::Color::from_argb_encoded(+4.285295727e9)));
                        });
    self->field_image_4.height.set(18.666666666666664);
    self->field_image_4.image_fit.set(::slint::cbindgen_private::ImageFit::Contain);
    self->field_image_4.source.set(::slint::private_api::load_image_from_embedded_data(slint_embedded_resource_0, "svg"));
    self->field_image_4.width.set(18.666666666666664);
    self->field_toucharea_3.enabled.set_constant();
    self->field_toucharea_3.mouse_cursor.set_constant();
    self->field_image_4.height.set_constant();
    self->field_image_4.image_fit.set_constant();
    self->field_image_4.image_rendering.set_constant();
    self->field_image_4.source.set_constant();
    self->field_image_4.width.set_constant();
    self->repeater_0.set_model_binding([self] { (void)self; return ((! self->field_root_1_loading.get()) && (self->field_root_1_page_count.get() > 0)); });
}

inline auto CandidateControls_root_1::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? [&]{ [[maybe_unused]] auto layout_info = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(90.66666666666666, layout_info.max_percent, 90.66666666666666, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }() : [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1);
}

inline auto CandidateControls_root_1::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_height.get()), float(90.66666666666666), float(self->field_root_1_x.get()), float(self->field_root_1_y.get())));
        case 1: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(16), float(1.3333333333333333), float(39.99999999999999), float(((self->field_root_1_height.get() -(float) 16) /(float) 2))));
        case 2: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_height.get()), float(37.33333333333333), float(0), float(0)));
        case 4: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(18.666666666666664), float(18.666666666666664), float(9.333333333333332), float(((self->field_root_1_height.get() -(float) 18.666666666666664) /(float) 2))));
    }
    return {};
}

inline auto CandidateControls_root_1::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 4: return ::slint::cbindgen_private::AccessibleRole::Image;
    }
    return {};
}

inline auto CandidateControls_root_1::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
    }
    return {};
}

inline auto CandidateControls_root_1::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    return ;
}

inline auto CandidateControls_root_1::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    return {};
}

inline auto CandidateControls_root_1::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    _changed |= self->repeater_0.ensure_updated(self);
    return _changed;
}

inline auto CandidateControls_root_1::visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t{
        auto self = this;
        switch(dyn_index) { 
        case 0: {
                return self->repeater_0.visit(order, visitor);
            } };
        std::abort();
}

inline auto CandidateControls_root_1::subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0: {
                self->repeater_0.track_instance_changes();
                return self->repeater_0.index_range();
            } };
        std::abort();
}

inline auto CandidateControls_root_1::subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0: {
                *result = self->repeater_0.instance_at(subtree_index);
                return;
            } };
        std::abort();
}

inline CandidateTheme::CandidateTheme (const class SharedGlobals *globals)
 : globals(globals)
{
}

inline auto CandidateTheme::init () -> void{
    (void)this->globals;
    this->field_arrow_slot_h.set(12);
    this->field_chevron.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.286155688e9) : ::slint::Color::from_argb_encoded(+4.286874761e9));
                        });
    this->field_chevron_box_w.set(53.33333333333333);
    this->field_chip_bg.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.280431443e9) : ::slint::Color::from_argb_encoded(+4.294967295e9));
                        });
    this->field_chip_border.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.283325557e9) : ::slint::Color::from_argb_encoded(+4.291019715e9));
                        });
    this->field_chip_digit.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.29411302e9) : ::slint::Color::from_argb_encoded(+4.280098079e9));
                        });
    this->field_chip_pad_x.set(5.333333333333333);
    this->field_chip_pad_y.set(2.6666666666666665);
    this->field_chip_radius.set(5.333333333333333);
    this->field_divider.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.281679958e9) : ::slint::Color::from_argb_encoded(+4.293783021e9));
                        });
    this->field_divider_h.set(16);
    this->field_first_pad_left.set(13.333333333333332);
    this->field_font_size.set(20);
    this->field_gear_box_w.set(37.33333333333333);
    this->field_highlight_bg.set(::slint::Color::from_argb_encoded(+4.278216427e9));
    this->field_highlight_chip_bg.set(::slint::Color::from_argb_encoded(+4.294967295e9));
    this->field_highlight_text.set(::slint::Color::from_argb_encoded(+4.294967295e9));
    this->field_index_font_size.set(14.666666666666666);
    this->field_is_dark.set(false);
    this->field_item_gap.set(16);
    this->field_item_pad_x.set(10.666666666666666);
    this->field_line_spacing.set(5.333333333333333);
    this->field_max_rows.set(::slint::private_api::saturating_float_to_int(3));
    this->field_max_width.set(960);
    this->field_padding.set(10.666666666666666);
    this->field_page_color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.287867335e9) : ::slint::Color::from_argb_encoded(+4.285295727e9));
                        });
    this->field_page_slot_h.set(21.333333333333332);
    this->field_panel_bg.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.279904064e9) : ::slint::Color::from_argb_encoded(+4.294967295e9));
                        });
    this->field_panel_border.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.282008923e9) : ::slint::Color::from_argb_encoded(+4.293256677e9));
                        });
    this->field_panel_radius.set(13.333333333333332);
    this->field_pill_margin.set(2.6666666666666665);
    this->field_text.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.29411302e9) : ::slint::Color::from_argb_encoded(+4.280098079e9));
                        });
    this->field_text_h.set(28);
    this->field_user_mark.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (this->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.2813894e9) : ::slint::Color::from_argb_encoded(+4.280584765e9));
                        });
}

inline auto CandidateTheme::get_arrow_slot_h () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_arrow_slot_h.get();
}

inline auto CandidateTheme::get_chevron () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chevron.get();
}

inline auto CandidateTheme::get_chevron_box_w () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chevron_box_w.get();
}

inline auto CandidateTheme::get_chip_bg () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chip_bg.get();
}

inline auto CandidateTheme::get_chip_border () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chip_border.get();
}

inline auto CandidateTheme::get_chip_digit () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chip_digit.get();
}

inline auto CandidateTheme::get_chip_pad_x () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chip_pad_x.get();
}

inline auto CandidateTheme::get_chip_pad_y () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chip_pad_y.get();
}

inline auto CandidateTheme::get_chip_radius () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_chip_radius.get();
}

inline auto CandidateTheme::get_divider () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_divider.get();
}

inline auto CandidateTheme::get_divider_h () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_divider_h.get();
}

inline auto CandidateTheme::get_first_pad_left () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_first_pad_left.get();
}

inline auto CandidateTheme::get_font_size () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_font_size.get();
}

inline auto CandidateTheme::get_gear_box_w () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_gear_box_w.get();
}

inline auto CandidateTheme::get_highlight_bg () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_highlight_bg.get();
}

inline auto CandidateTheme::get_highlight_chip_bg () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_highlight_chip_bg.get();
}

inline auto CandidateTheme::get_highlight_text () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_highlight_text.get();
}

inline auto CandidateTheme::get_index_font_size () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_index_font_size.get();
}

inline auto CandidateTheme::get_is_dark () const -> bool{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_is_dark.get();
}

inline auto CandidateTheme::set_is_dark (const bool &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    this->field_is_dark.set(value);
}

inline auto CandidateTheme::get_item_gap () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_item_gap.get();
}

inline auto CandidateTheme::get_item_pad_x () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_item_pad_x.get();
}

inline auto CandidateTheme::get_line_spacing () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_line_spacing.get();
}

inline auto CandidateTheme::get_max_rows () const -> int{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_max_rows.get();
}

inline auto CandidateTheme::get_max_width () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_max_width.get();
}

inline auto CandidateTheme::get_padding () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_padding.get();
}

inline auto CandidateTheme::get_page_color () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_page_color.get();
}

inline auto CandidateTheme::get_page_slot_h () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_page_slot_h.get();
}

inline auto CandidateTheme::get_panel_bg () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_panel_bg.get();
}

inline auto CandidateTheme::get_panel_border () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_panel_border.get();
}

inline auto CandidateTheme::get_panel_radius () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_panel_radius.get();
}

inline auto CandidateTheme::get_pill_margin () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_pill_margin.get();
}

inline auto CandidateTheme::get_text () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_text.get();
}

inline auto CandidateTheme::get_text_h () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_text_h.get();
}

inline auto CandidateTheme::get_user_mark () const -> ::slint::Color{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return this->field_user_mark.get();
}

inline const ::slint::private_api::ItemTreeVTable CandidateWindow_root_1_toucharea_9::static_vtable = { visit_children, get_item_ref, get_subtree_range, get_subtree, get_item_tree, parent_node, embed_component, subtree_index, layout_info, ensure_instantiated, item_geometry, accessible_role, accessible_string_property, accessibility_action, supported_accessibility_actions, element_infos, element_testable_properties, element_testable_property_value, window_adapter, slint_context, ::slint::private_api::drop_in_place<CandidateWindow_root_1_toucharea_9>, ::slint::private_api::dealloc };

inline auto CandidateWindow_root_1_toucharea_9::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateWindow const *parent) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    self->globals = globals;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    self->parent = vtable::VRcMapped<::slint::private_api::ItemTreeVTable, const CandidateWindow>(parent->self_weak.lock().value(), parent);
    this->field_candidateitem_10.init(globals, self_weak.into_dyn(), tree_index_of_first_child + 1 - 1, tree_index_of_first_child + 2 - 1);
    self->field_toucharea_9.clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    ::slint::private_api::optional_then(self->parent.lock(), [&](auto&&x) { x->field_root_1_rectangle_4_select_candidate.call(self->field_model_index.get()); });
                });
    self->field_toucharea_9.enabled.set(true);
    self->field_toucharea_9.mouse_cursor.set(::slint::cbindgen_private::MouseCursorInner(::slint::cbindgen_private::BuiltInMouseCursor::Pointer));
    self->field_candidateitem_10.field_root_1_first.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (std::abs(float(self->field_model_index.get() - 0)) < std::numeric_limits<float>::epsilon());
                        });
    self->field_candidateitem_10.field_root_1_index.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::SharedString::from_number((self->field_model_index.get() + 1));
                        });
    self->field_candidateitem_10.field_root_1_learned.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ [[maybe_unused]] auto tmp_root_1_rectangle_4_learned = ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_rectangle_4_learned.get(); }));;return (self->field_model_index.get() < ::slint::private_api::model_length(tmp_root_1_rectangle_4_learned) ? ::slint::private_api::access_array_index(tmp_root_1_rectangle_4_learned, self->field_model_index.get()) : false); }();
                        });
    self->field_candidateitem_10.field_root_1_selected.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (std::abs(float(self->field_model_index.get() - ::slint::private_api::saturating_float_to_int(0))) < std::numeric_limits<float>::epsilon());
                        });
    self->field_candidateitem_10.field_root_1_text.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_model_data.get();
                        });
    self->field_candidateitem_10.field_root_1_x.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_empty_5_layout_cache.get()[1]; })) -(float) ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_h.get()).preferred) /(float) 2);
                        });
    self->field_candidateitem_10.field_root_1_y.set(2.666666666666668);
    self->field_toucharea_9.enabled.set_constant();
    self->field_toucharea_9.mouse_cursor.set_constant();
    self->field_candidateitem_10.field_root_1.border_color.set_constant();
    self->field_candidateitem_10.field_root_1.border_radius.set_constant();
    self->field_candidateitem_10.field_root_1.border_width.set_constant();
    self->field_candidateitem_10.field_root_1_y.set_constant();
}

inline auto CandidateWindow_root_1_toucharea_9::user_init () -> void{
    [[maybe_unused]] auto self = this;
}

inline auto CandidateWindow_root_1_toucharea_9::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_h.get()).max, 100, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_h.get()).min, 0, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_h.get()).preferred, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_h.get()).stretch)) : [&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_v.get()).max, 100, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_v.get()).min, 0, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_v.get()).preferred, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_v.get()).stretch));;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(33.333333333333336, layout_info.max_percent, 33.333333333333336, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }();
}

inline auto CandidateWindow_root_1_toucharea_9::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(33.333333333333336), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_empty_5_layout_cache.get()[1]; }))), float(0), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_6_layout_cache.get(), 0, self->field_model_index.get(), 2); })))));
        case 1: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(28), float(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_10.field_root_1_empty_3_layoutinfo_h.get()).preferred), float(self->field_candidateitem_10.field_root_1_x.get()), float(2.666666666666668)));
    }
    if (index == 1) {
        return self->field_candidateitem_10.item_geometry(0);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_10.item_geometry(index - 1);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_9::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    if (index == 1) {
        return self->field_candidateitem_10.accessible_role(0);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_10.accessible_role(index - 1);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_9::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
    }
    if (index == 1) {
        return self->field_candidateitem_10.accessible_string_property(0, what);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_10.accessible_string_property(index - 1, what);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_9::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    if (index == 1) {
        return self->field_candidateitem_10.accessibility_action(0, action);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_10.accessibility_action(index - 1, action);
    } else return ;
}

inline auto CandidateWindow_root_1_toucharea_9::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    if (index == 1) {
        return self->field_candidateitem_10.supported_accessibility_actions(0);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_10.supported_accessibility_actions(index - 1);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_9::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    _changed |= self->field_candidateitem_10.ensure_instantiated();
    return _changed;
}

inline auto CandidateWindow_root_1_toucharea_9::visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t{
        auto self = this;
        switch(dyn_index) { 
        case 0:  {
                        return self->field_candidateitem_10.visit_dynamic_children(dyn_index - 0, order, visitor);
                    } };
        std::abort();
}

inline auto CandidateWindow_root_1_toucharea_9::subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0:  {
                        return self->field_candidateitem_10.subtree_range(dyn_index - 0);
                    } };
        std::abort();
}

inline auto CandidateWindow_root_1_toucharea_9::subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0:  {
                        self->field_candidateitem_10.subtree_component(dyn_index - 0, subtree_index, result);
                        return;
                    } };
        std::abort();
}

inline auto CandidateWindow_root_1_toucharea_9::visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t{
    static const auto dyn_visit = [] (const void *base,  [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor, [[maybe_unused]] uint32_t dyn_index) -> uint64_t {
        [[maybe_unused]] auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(base);
        return self->visit_dynamic_children(dyn_index, order, visitor);
    };
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance);
    auto self_rc = self->self_weak.lock()->into_dyn();
    return ::slint::cbindgen_private::slint_visit_item_tree(&self_rc, get_item_tree(component), index, order, visitor, dyn_visit);
}

inline auto CandidateWindow_root_1_toucharea_9::get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef{
    return ::slint::private_api::get_item_ref(component, get_item_tree(component), item_array(), index);
}

inline auto CandidateWindow_root_1_toucharea_9::get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance);
    return self->subtree_range(dyn_index);
}

inline auto CandidateWindow_root_1_toucharea_9::get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance);
    self->subtree_component(dyn_index, subtree_index, result);
}

inline auto CandidateWindow_root_1_toucharea_9::get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    return item_tree();
}

inline auto CandidateWindow_root_1_toucharea_9::parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance);
    if (auto parent = self->parent.lock()) {
        *result = { (*parent)->self_weak, (*parent)->tree_index_of_first_child + 7 };
    }
}

inline auto CandidateWindow_root_1_toucharea_9::embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool{
    return false; /* todo! */
}

inline auto CandidateWindow_root_1_toucharea_9::subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance);
    return self->field_model_index.get();
}

inline auto CandidateWindow_root_1_toucharea_9::item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    static const ::slint::private_api::ItemTreeNode children[] {
        ::slint::private_api::make_item_node(1, 1, 0, 0, false), 
::slint::private_api::make_item_node(1, 2, 0, 1, false), 
::slint::private_api::make_item_node(3, 3, 1, 2, false), 
::slint::private_api::make_item_node(1, 6, 2, 3, false), 
::slint::private_api::make_item_node(0, 7, 2, 4, true), 
::slint::private_api::make_dyn_node(0, 2), 
::slint::private_api::make_item_node(0, 7, 3, 5, true) };
    return ::slint::private_api::make_slice(std::span(children));
}

inline auto CandidateWindow_root_1_toucharea_9::item_array () -> const ::slint::private_api::ItemArray{
    static const ::slint::private_api::ItemArrayEntry items[] {
        { SLINT_GET_ITEM_VTABLE(TouchAreaVTable),  offsetof(CandidateWindow_root_1_toucharea_9, field_toucharea_9) }, 
{ SLINT_GET_ITEM_VTABLE(BasicBorderRectangleVTable), offsetof(CandidateWindow_root_1_toucharea_9, field_candidateitem_10) +  offsetof(CandidateItem_root_1, field_root_1) }, 
{ SLINT_GET_ITEM_VTABLE(ClipVTable), offsetof(CandidateWindow_root_1_toucharea_9, field_candidateitem_10) +  offsetof(CandidateItem_root_1, field_root_clip_2) }, 
{ SLINT_GET_ITEM_VTABLE(BasicBorderRectangleVTable), offsetof(CandidateWindow_root_1_toucharea_9, field_candidateitem_10) +  offsetof(CandidateItem_root_1, field_rectangle_4) }, 
{ SLINT_GET_ITEM_VTABLE(SimpleTextVTable), offsetof(CandidateWindow_root_1_toucharea_9, field_candidateitem_10) +  offsetof(CandidateItem_root_1, field_text_6) }, 
{ SLINT_GET_ITEM_VTABLE(SimpleTextVTable), offsetof(CandidateWindow_root_1_toucharea_9, field_candidateitem_10) +  offsetof(CandidateItem_root_1, field_text_5) } };
    return ::slint::private_api::make_slice(std::span(items));
}

inline auto CandidateWindow_root_1_toucharea_9::layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->layout_info(o);
}

inline auto CandidateWindow_root_1_toucharea_9::ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->ensure_instantiated();
}

inline auto CandidateWindow_root_1_toucharea_9::item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->item_geometry(index);
}

inline auto CandidateWindow_root_1_toucharea_9::accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->accessible_role(index);
}

inline auto CandidateWindow_root_1_toucharea_9::accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    if (auto r = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->accessible_string_property(index, what)) { *result = *r; return true; } else { return false; }
}

inline auto CandidateWindow_root_1_toucharea_9::accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void{
    reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->accessibility_action(index, *action);
}

inline auto CandidateWindow_root_1_toucharea_9::supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->supported_accessibility_actions(index);
}

inline auto CandidateWindow_root_1_toucharea_9::element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_toucharea_9::element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_toucharea_9::element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_toucharea_9::window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void{
    *reinterpret_cast<::slint::private_api::WindowAdapterRc*>(result) = reinterpret_cast<const CandidateWindow_root_1_toucharea_9*>(component.instance)->globals->window().window_handle();
}

inline auto CandidateWindow_root_1_toucharea_9::slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void{
}

inline auto CandidateWindow_root_1_toucharea_9::create (class CandidateWindow const * parent) -> ::slint::ComponentHandle<CandidateWindow_root_1_toucharea_9>{
    auto self_rc = vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow_root_1_toucharea_9>::make();
    auto self = const_cast<CandidateWindow_root_1_toucharea_9 *>(&*self_rc);
    self->self_weak = vtable::VWeak(self_rc).into_dyn();
    ::slint::private_api::register_item_tree(&self_rc.into_dyn(), parent->globals->m_window);
    self->init(std::to_address(parent->globals), self->self_weak, 0, 1 , parent);
    return ::slint::ComponentHandle<CandidateWindow_root_1_toucharea_9>{ self_rc };
}

inline CandidateWindow_root_1_toucharea_9::~CandidateWindow_root_1_toucharea_9 (){
    if (auto &window = globals->m_window) window->window_handle().unregister_item_tree(this, item_array());
}

inline auto CandidateWindow_root_1_toucharea_9::update_data ([[maybe_unused]] int i, [[maybe_unused]] const ::slint::SharedString &data) const -> void{
    [[maybe_unused]] auto self = this;
    self->field_model_index.set(i);
    self->field_model_data.set(data);
}

inline auto CandidateWindow_root_1_toucharea_9::init () -> void{
    user_init();
}

inline auto CandidateWindow_root_1_toucharea_9::layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo{
    [[maybe_unused]] auto self = this; return { layout_info({&static_vtable, const_cast<void *>(static_cast<const void *>(this))}, o), {}, {} };
}

inline auto CandidateWindow_root_1_toucharea_9::layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo{
    return layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline auto CandidateWindow_root_1_toucharea_9::flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    auto base = layout_item_info(o, child_index); return { base.constraint, { base.cross_axis_self_alignment, base.layout_order } };
}

inline auto CandidateWindow_root_1_toucharea_9::flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    return flexbox_layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline const ::slint::private_api::ItemTreeVTable CandidateWindow_root_1_text_17::static_vtable = { visit_children, get_item_ref, get_subtree_range, get_subtree, get_item_tree, parent_node, embed_component, subtree_index, layout_info, ensure_instantiated, item_geometry, accessible_role, accessible_string_property, accessibility_action, supported_accessibility_actions, element_infos, element_testable_properties, element_testable_property_value, window_adapter, slint_context, ::slint::private_api::drop_in_place<CandidateWindow_root_1_text_17>, ::slint::private_api::dealloc };

inline auto CandidateWindow_root_1_text_17::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateWindow const *parent) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    self->globals = globals;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    self->parent = vtable::VRcMapped<::slint::private_api::ItemTreeVTable, const CandidateWindow>(parent->self_weak.lock().value(), parent);
    self->field_text_17.color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.287867335e9) : ::slint::Color::from_argb_encoded(+4.285295727e9)));
                        });
    self->field_text_17.font_size.set(20);
    self->field_text_17.height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_16_layout_cache.get(), 1, 0, 2); }));
                        });
    self->field_text_17.text.set(::slint::SharedString(u8"..."));
    self->field_text_17.width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_empty_15_layout_cache.get()[1]; }));
                        });
    self->field_text_17.font_size.set_constant();
    self->field_text_17.font_weight.set_constant();
    self->field_text_17.horizontal_alignment.set_constant();
    self->field_text_17.max_lines.set_constant();
    self->field_text_17.text.set_constant();
    self->field_text_17.vertical_alignment.set_constant();
}

inline auto CandidateWindow_root_1_text_17::user_init () -> void{
    [[maybe_unused]] auto self = this;
}

inline auto CandidateWindow_root_1_text_17::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_17), ::slint::cbindgen_private::Orientation::Horizontal, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index) : ::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_17), ::slint::cbindgen_private::Orientation::Vertical, -1, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index);
}

inline auto CandidateWindow_root_1_text_17::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_16_layout_cache.get(), 1, 0, 2); }))), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_empty_15_layout_cache.get()[1]; }))), float(0), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_16_layout_cache.get(), 0, 0, 2); })))));
    }
    return {};
}

inline auto CandidateWindow_root_1_text_17::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::cbindgen_private::AccessibleRole::Text;
    }
    return {};
}

inline auto CandidateWindow_root_1_text_17::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
        case (0 << 8) | uintptr_t(::slint::cbindgen_private::AccessibleStringProperty::Label): return ::slint::SharedString(u8"...");
    }
    return {};
}

inline auto CandidateWindow_root_1_text_17::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    return ;
}

inline auto CandidateWindow_root_1_text_17::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    return {};
}

inline auto CandidateWindow_root_1_text_17::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    return _changed;
}

inline auto CandidateWindow_root_1_text_17::visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t{
    static const auto dyn_visit = [] (const void *base,  [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor, [[maybe_unused]] uint32_t dyn_index) -> uint64_t {
        [[maybe_unused]] auto self = reinterpret_cast<const CandidateWindow_root_1_text_17*>(base);
        std::abort();
    };
    auto self = reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance);
    auto self_rc = self->self_weak.lock()->into_dyn();
    return ::slint::cbindgen_private::slint_visit_item_tree(&self_rc, get_item_tree(component), index, order, visitor, dyn_visit);
}

inline auto CandidateWindow_root_1_text_17::get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef{
    return ::slint::private_api::get_item_ref(component, get_item_tree(component), item_array(), index);
}

inline auto CandidateWindow_root_1_text_17::get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange{
        std::abort();
}

inline auto CandidateWindow_root_1_text_17::get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void{
        std::abort();
}

inline auto CandidateWindow_root_1_text_17::get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    return item_tree();
}

inline auto CandidateWindow_root_1_text_17::parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance);
    if (auto parent = self->parent.lock()) {
        *result = { (*parent)->self_weak, (*parent)->tree_index_of_first_child + 14 };
    }
}

inline auto CandidateWindow_root_1_text_17::embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool{
    return false; /* todo! */
}

inline auto CandidateWindow_root_1_text_17::subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t{
    return std::numeric_limits<uintptr_t>::max();
}

inline auto CandidateWindow_root_1_text_17::item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    static const ::slint::private_api::ItemTreeNode children[] {
        ::slint::private_api::make_item_node(0, 1, 0, 0, true) };
    return ::slint::private_api::make_slice(std::span(children));
}

inline auto CandidateWindow_root_1_text_17::item_array () -> const ::slint::private_api::ItemArray{
    static const ::slint::private_api::ItemArrayEntry items[] {
        { SLINT_GET_ITEM_VTABLE(SimpleTextVTable),  offsetof(CandidateWindow_root_1_text_17, field_text_17) } };
    return ::slint::private_api::make_slice(std::span(items));
}

inline auto CandidateWindow_root_1_text_17::layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo{
    return reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->layout_info(o);
}

inline auto CandidateWindow_root_1_text_17::ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool{
    return reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->ensure_instantiated();
}

inline auto CandidateWindow_root_1_text_17::item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect{
    return reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->item_geometry(index);
}

inline auto CandidateWindow_root_1_text_17::accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole{
    return reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->accessible_role(index);
}

inline auto CandidateWindow_root_1_text_17::accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    if (auto r = reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->accessible_string_property(index, what)) { *result = *r; return true; } else { return false; }
}

inline auto CandidateWindow_root_1_text_17::accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void{
    reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->accessibility_action(index, *action);
}

inline auto CandidateWindow_root_1_text_17::supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t{
    return reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->supported_accessibility_actions(index);
}

inline auto CandidateWindow_root_1_text_17::element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_text_17::element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_text_17::element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_text_17::window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void{
    *reinterpret_cast<::slint::private_api::WindowAdapterRc*>(result) = reinterpret_cast<const CandidateWindow_root_1_text_17*>(component.instance)->globals->window().window_handle();
}

inline auto CandidateWindow_root_1_text_17::slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void{
}

inline auto CandidateWindow_root_1_text_17::create (class CandidateWindow const * parent) -> ::slint::ComponentHandle<CandidateWindow_root_1_text_17>{
    auto self_rc = vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow_root_1_text_17>::make();
    auto self = const_cast<CandidateWindow_root_1_text_17 *>(&*self_rc);
    self->self_weak = vtable::VWeak(self_rc).into_dyn();
    ::slint::private_api::register_item_tree(&self_rc.into_dyn(), parent->globals->m_window);
    self->init(std::to_address(parent->globals), self->self_weak, 0, 1 , parent);
    return ::slint::ComponentHandle<CandidateWindow_root_1_text_17>{ self_rc };
}

inline CandidateWindow_root_1_text_17::~CandidateWindow_root_1_text_17 (){
    if (auto &window = globals->m_window) window->window_handle().unregister_item_tree(this, item_array());
}

inline auto CandidateWindow_root_1_text_17::init () -> void{
    user_init();
}

inline auto CandidateWindow_root_1_text_17::layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo{
    [[maybe_unused]] auto self = this; return { layout_info({&static_vtable, const_cast<void *>(static_cast<const void *>(this))}, o), {}, {} };
}

inline auto CandidateWindow_root_1_text_17::layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo{
    [[maybe_unused]] auto self = this; [[maybe_unused]] auto o = ::slint::cbindgen_private::Orientation::Vertical; return { (::slint::private_api::item_layout_info(SLINT_GET_ITEM_VTABLE(SimpleTextVTable), const_cast<::slint::cbindgen_private::SimpleText*>(&self->field_text_17), ::slint::cbindgen_private::Orientation::Vertical, cross_width, &self->globals->window().window_handle(), self->self_weak.lock()->into_dyn(), self->tree_index)), {}, {} };
}

inline auto CandidateWindow_root_1_text_17::flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    auto base = layout_item_info(o, child_index); return { base.constraint, { base.cross_axis_self_alignment, base.layout_order } };
}

inline auto CandidateWindow_root_1_text_17::flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    return flexbox_layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline const ::slint::private_api::ItemTreeVTable CandidateWindow_root_1_toucharea_19::static_vtable = { visit_children, get_item_ref, get_subtree_range, get_subtree, get_item_tree, parent_node, embed_component, subtree_index, layout_info, ensure_instantiated, item_geometry, accessible_role, accessible_string_property, accessibility_action, supported_accessibility_actions, element_infos, element_testable_properties, element_testable_property_value, window_adapter, slint_context, ::slint::private_api::drop_in_place<CandidateWindow_root_1_toucharea_19>, ::slint::private_api::dealloc };

inline auto CandidateWindow_root_1_toucharea_19::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child,class CandidateWindow const *parent) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    self->globals = globals;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    self->parent = vtable::VRcMapped<::slint::private_api::ItemTreeVTable, const CandidateWindow>(parent->self_weak.lock().value(), parent);
    this->field_candidateitem_20.init(globals, self_weak.into_dyn(), tree_index_of_first_child + 1 - 1, tree_index_of_first_child + 2 - 1);
    self->field_toucharea_19.clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    ::slint::private_api::optional_then(self->parent.lock(), [&](auto&&x) { x->field_root_1_content_natural_14_select_candidate.call(self->field_model_index.get()); });
                });
    self->field_toucharea_19.enabled.set(true);
    self->field_toucharea_19.mouse_cursor.set(::slint::cbindgen_private::MouseCursorInner(::slint::cbindgen_private::BuiltInMouseCursor::Pointer));
    self->field_candidateitem_20.field_root_1_first.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (std::abs(float(self->field_model_index.get() - 0)) < std::numeric_limits<float>::epsilon());
                        });
    self->field_candidateitem_20.field_root_1_index.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::SharedString::from_number((self->field_model_index.get() + 1));
                        });
    self->field_candidateitem_20.field_root_1_learned.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ [[maybe_unused]] auto tmp_root_1_content_natural_14_learned = ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_learned.get(); }));;return (self->field_model_index.get() < ::slint::private_api::model_length(tmp_root_1_content_natural_14_learned) ? ::slint::private_api::access_array_index(tmp_root_1_content_natural_14_learned, self->field_model_index.get()) : false); }();
                        });
    self->field_candidateitem_20.field_root_1_selected.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (std::abs(float(self->field_model_index.get() - ::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_selected_index.get(); })))) < std::numeric_limits<float>::epsilon());
                        });
    self->field_candidateitem_20.field_root_1_text.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_model_data.get();
                        });
    self->field_candidateitem_20.field_root_1_x.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_empty_15_layout_cache.get()[1]; })) -(float) ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_h.get()).preferred) /(float) 2);
                        });
    self->field_candidateitem_20.field_root_1_y.set(2.666666666666668);
    self->field_toucharea_19.enabled.set_constant();
    self->field_toucharea_19.mouse_cursor.set_constant();
    self->field_candidateitem_20.field_root_1.border_color.set_constant();
    self->field_candidateitem_20.field_root_1.border_radius.set_constant();
    self->field_candidateitem_20.field_root_1.border_width.set_constant();
    self->field_candidateitem_20.field_root_1_y.set_constant();
}

inline auto CandidateWindow_root_1_toucharea_19::user_init () -> void{
    [[maybe_unused]] auto self = this;
}

inline auto CandidateWindow_root_1_toucharea_19::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_h.get()).max, 100, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_h.get()).min, 0, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_h.get()).preferred, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_h.get()).stretch)) : [&]{ [[maybe_unused]] auto layout_info = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_v.get()).max, 100, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_v.get()).min, 0, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_v.get()).preferred, ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_v.get()).stretch));;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(33.333333333333336, layout_info.max_percent, 33.333333333333336, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }();
}

inline auto CandidateWindow_root_1_toucharea_19::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(33.333333333333336), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return x->field_root_1_empty_15_layout_cache.get()[1]; }))), float(0), float(::slint::private_api::optional_or_default(::slint::private_api::optional_transform(self->parent.lock(), [&](auto&&x) { return ::slint::private_api::layout_cache_access(x->field_root_1_empty_16_layout_cache.get(), 2, self->field_model_index.get(), 2); })))));
        case 1: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(28), float(([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_candidateitem_20.field_root_1_empty_3_layoutinfo_h.get()).preferred), float(self->field_candidateitem_20.field_root_1_x.get()), float(2.666666666666668)));
    }
    if (index == 1) {
        return self->field_candidateitem_20.item_geometry(0);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_20.item_geometry(index - 1);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_19::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    if (index == 1) {
        return self->field_candidateitem_20.accessible_role(0);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_20.accessible_role(index - 1);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_19::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
    }
    if (index == 1) {
        return self->field_candidateitem_20.accessible_string_property(0, what);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_20.accessible_string_property(index - 1, what);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_19::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    if (index == 1) {
        return self->field_candidateitem_20.accessibility_action(0, action);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_20.accessibility_action(index - 1, action);
    } else return ;
}

inline auto CandidateWindow_root_1_toucharea_19::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    if (index == 1) {
        return self->field_candidateitem_20.supported_accessibility_actions(0);
    } else if (index >= 2 && index < 7) {
        return self->field_candidateitem_20.supported_accessibility_actions(index - 1);
    } else return {};
}

inline auto CandidateWindow_root_1_toucharea_19::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    _changed |= self->field_candidateitem_20.ensure_instantiated();
    return _changed;
}

inline auto CandidateWindow_root_1_toucharea_19::visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t{
        auto self = this;
        switch(dyn_index) { 
        case 0:  {
                        return self->field_candidateitem_20.visit_dynamic_children(dyn_index - 0, order, visitor);
                    } };
        std::abort();
}

inline auto CandidateWindow_root_1_toucharea_19::subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0:  {
                        return self->field_candidateitem_20.subtree_range(dyn_index - 0);
                    } };
        std::abort();
}

inline auto CandidateWindow_root_1_toucharea_19::subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 0:  {
                        self->field_candidateitem_20.subtree_component(dyn_index - 0, subtree_index, result);
                        return;
                    } };
        std::abort();
}

inline auto CandidateWindow_root_1_toucharea_19::visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t{
    static const auto dyn_visit = [] (const void *base,  [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor, [[maybe_unused]] uint32_t dyn_index) -> uint64_t {
        [[maybe_unused]] auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(base);
        return self->visit_dynamic_children(dyn_index, order, visitor);
    };
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance);
    auto self_rc = self->self_weak.lock()->into_dyn();
    return ::slint::cbindgen_private::slint_visit_item_tree(&self_rc, get_item_tree(component), index, order, visitor, dyn_visit);
}

inline auto CandidateWindow_root_1_toucharea_19::get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef{
    return ::slint::private_api::get_item_ref(component, get_item_tree(component), item_array(), index);
}

inline auto CandidateWindow_root_1_toucharea_19::get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance);
    return self->subtree_range(dyn_index);
}

inline auto CandidateWindow_root_1_toucharea_19::get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance);
    self->subtree_component(dyn_index, subtree_index, result);
}

inline auto CandidateWindow_root_1_toucharea_19::get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    return item_tree();
}

inline auto CandidateWindow_root_1_toucharea_19::parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance);
    if (auto parent = self->parent.lock()) {
        *result = { (*parent)->self_weak, (*parent)->tree_index_of_first_child + 15 };
    }
}

inline auto CandidateWindow_root_1_toucharea_19::embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool{
    return false; /* todo! */
}

inline auto CandidateWindow_root_1_toucharea_19::subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t{
    auto self = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance);
    return self->field_model_index.get();
}

inline auto CandidateWindow_root_1_toucharea_19::item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    static const ::slint::private_api::ItemTreeNode children[] {
        ::slint::private_api::make_item_node(1, 1, 0, 0, false), 
::slint::private_api::make_item_node(1, 2, 0, 1, false), 
::slint::private_api::make_item_node(3, 3, 1, 2, false), 
::slint::private_api::make_item_node(1, 6, 2, 3, false), 
::slint::private_api::make_item_node(0, 7, 2, 4, true), 
::slint::private_api::make_dyn_node(0, 2), 
::slint::private_api::make_item_node(0, 7, 3, 5, true) };
    return ::slint::private_api::make_slice(std::span(children));
}

inline auto CandidateWindow_root_1_toucharea_19::item_array () -> const ::slint::private_api::ItemArray{
    static const ::slint::private_api::ItemArrayEntry items[] {
        { SLINT_GET_ITEM_VTABLE(TouchAreaVTable),  offsetof(CandidateWindow_root_1_toucharea_19, field_toucharea_19) }, 
{ SLINT_GET_ITEM_VTABLE(BasicBorderRectangleVTable), offsetof(CandidateWindow_root_1_toucharea_19, field_candidateitem_20) +  offsetof(CandidateItem_root_1, field_root_1) }, 
{ SLINT_GET_ITEM_VTABLE(ClipVTable), offsetof(CandidateWindow_root_1_toucharea_19, field_candidateitem_20) +  offsetof(CandidateItem_root_1, field_root_clip_2) }, 
{ SLINT_GET_ITEM_VTABLE(BasicBorderRectangleVTable), offsetof(CandidateWindow_root_1_toucharea_19, field_candidateitem_20) +  offsetof(CandidateItem_root_1, field_rectangle_4) }, 
{ SLINT_GET_ITEM_VTABLE(SimpleTextVTable), offsetof(CandidateWindow_root_1_toucharea_19, field_candidateitem_20) +  offsetof(CandidateItem_root_1, field_text_6) }, 
{ SLINT_GET_ITEM_VTABLE(SimpleTextVTable), offsetof(CandidateWindow_root_1_toucharea_19, field_candidateitem_20) +  offsetof(CandidateItem_root_1, field_text_5) } };
    return ::slint::private_api::make_slice(std::span(items));
}

inline auto CandidateWindow_root_1_toucharea_19::layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->layout_info(o);
}

inline auto CandidateWindow_root_1_toucharea_19::ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->ensure_instantiated();
}

inline auto CandidateWindow_root_1_toucharea_19::item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->item_geometry(index);
}

inline auto CandidateWindow_root_1_toucharea_19::accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->accessible_role(index);
}

inline auto CandidateWindow_root_1_toucharea_19::accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    if (auto r = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->accessible_string_property(index, what)) { *result = *r; return true; } else { return false; }
}

inline auto CandidateWindow_root_1_toucharea_19::accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void{
    reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->accessibility_action(index, *action);
}

inline auto CandidateWindow_root_1_toucharea_19::supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t{
    return reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->supported_accessibility_actions(index);
}

inline auto CandidateWindow_root_1_toucharea_19::element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_toucharea_19::element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_toucharea_19::element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow_root_1_toucharea_19::window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void{
    *reinterpret_cast<::slint::private_api::WindowAdapterRc*>(result) = reinterpret_cast<const CandidateWindow_root_1_toucharea_19*>(component.instance)->globals->window().window_handle();
}

inline auto CandidateWindow_root_1_toucharea_19::slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void{
}

inline auto CandidateWindow_root_1_toucharea_19::create (class CandidateWindow const * parent) -> ::slint::ComponentHandle<CandidateWindow_root_1_toucharea_19>{
    auto self_rc = vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow_root_1_toucharea_19>::make();
    auto self = const_cast<CandidateWindow_root_1_toucharea_19 *>(&*self_rc);
    self->self_weak = vtable::VWeak(self_rc).into_dyn();
    ::slint::private_api::register_item_tree(&self_rc.into_dyn(), parent->globals->m_window);
    self->init(std::to_address(parent->globals), self->self_weak, 0, 1 , parent);
    return ::slint::ComponentHandle<CandidateWindow_root_1_toucharea_19>{ self_rc };
}

inline CandidateWindow_root_1_toucharea_19::~CandidateWindow_root_1_toucharea_19 (){
    if (auto &window = globals->m_window) window->window_handle().unregister_item_tree(this, item_array());
}

inline auto CandidateWindow_root_1_toucharea_19::update_data ([[maybe_unused]] int i, [[maybe_unused]] const ::slint::SharedString &data) const -> void{
    [[maybe_unused]] auto self = this;
    self->field_model_index.set(i);
    self->field_model_data.set(data);
}

inline auto CandidateWindow_root_1_toucharea_19::init () -> void{
    user_init();
}

inline auto CandidateWindow_root_1_toucharea_19::layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::LayoutItemInfo{
    [[maybe_unused]] auto self = this; return { layout_info({&static_vtable, const_cast<void *>(static_cast<const void *>(this))}, o), {}, {} };
}

inline auto CandidateWindow_root_1_toucharea_19::layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::LayoutItemInfo{
    return layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline auto CandidateWindow_root_1_toucharea_19::flexbox_layout_item_info (::slint::cbindgen_private::Orientation o, [[maybe_unused]] std::optional<size_t> child_index) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    auto base = layout_item_info(o, child_index); return { base.constraint, { base.cross_axis_self_alignment, base.layout_order } };
}

inline auto CandidateWindow_root_1_toucharea_19::flexbox_layout_item_info_at_cross_width ([[maybe_unused]] float cross_width) const -> ::slint::cbindgen_private::FlexboxLayoutItemInfo{
    return flexbox_layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt);
}

inline const ::slint::private_api::ItemTreeVTable CandidateWindow::static_vtable = { visit_children, get_item_ref, get_subtree_range, get_subtree, get_item_tree, parent_node, embed_component, subtree_index, layout_info, ensure_instantiated, item_geometry, accessible_role, accessible_string_property, accessibility_action, supported_accessibility_actions, element_infos, element_testable_properties, element_testable_property_value, window_adapter, slint_context, ::slint::private_api::drop_in_place<CandidateWindow>, ::slint::private_api::dealloc };

template<typename T> inline auto CandidateWindow::global () const -> const T&{
    if constexpr(std::is_same_v<T, CandidateTheme>) { return *globals->global_CandidateTheme.get(); }
    else { static_assert(!sizeof(T*), "The type is not global/or exported"); }
}

inline auto CandidateWindow::init ([[maybe_unused]] const class SharedGlobals* globals,::slint::cbindgen_private::ItemTreeWeak enclosing_component,uint32_t tree_index,uint32_t tree_index_of_first_child) -> void{
    auto self = this;
    self->self_weak = enclosing_component;
    this->tree_index_of_first_child = tree_index_of_first_child;
    self->tree_index = tree_index;
    this->field_candidatecontrols_12.init(globals, self_weak.into_dyn(), tree_index_of_first_child + 5 - 1, tree_index_of_first_child + 9 - 1);
    this->field_candidatecontrols_22.init(globals, self_weak.into_dyn(), tree_index_of_first_child + 14 - 1, tree_index_of_first_child + 17 - 1);
    self->field_root_1.background.set(::slint::Brush(::slint::Color::from_argb_encoded(0)));
    self->field_root_1_candidates.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return std::make_shared<::slint::VectorModel<::slint::SharedString>>(std::vector<::slint::SharedString>{  });
                        });
    self->field_root_1_content_natural_14_height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ [[maybe_unused]] auto tmp_root_1_panel_height = self->field_root_1_panel_height.get();;return (tmp_root_1_panel_height > 0 ? tmp_root_1_panel_height : self->field_root_1_content_natural_14_preferred_height.get()); }();
                        });
    self->field_root_1_content_natural_14_page_down_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    (void)(self->callback_tracker_root_1_page_down_clicked.get()), self->field_root_1_page_down_clicked.call();
                });
    self->field_root_1_content_natural_14_page_up_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    (void)(self->callback_tracker_root_1_page_up_clicked.get()), self->field_root_1_page_up_clicked.call();
                });
    self->field_root_1_content_natural_14_preferred_height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_15_layoutinfo_v.get()).preferred;
                        });
    self->field_root_1_content_natural_14_preferred_width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_15_layoutinfo_h.get()).preferred;
                        });
    self->field_root_1_content_natural_14_select_candidate.set_handler(
                [this]([[maybe_unused]] int arg_0) {
                    [[maybe_unused]] auto self = this;
                    (void)(self->callback_tracker_root_1_select_candidate.get()), self->field_root_1_select_candidate.call(arg_0);
                });
    self->field_root_1_content_natural_14_settings_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    (void)(self->callback_tracker_root_1_settings_clicked.get()), self->field_root_1_settings_clicked.call();
                });
    self->field_root_1_content_natural_14_width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ [[maybe_unused]] auto tmp_root_1_panel_width = self->field_root_1_panel_width.get();;return (tmp_root_1_panel_width > 0 ? tmp_root_1_panel_width : self->field_root_1_content_natural_14_preferred_width.get()); }();
                        });
    self->field_root_1_content_natural_14_x.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((self->field_root_1_fixed_width.get() -(float) self->field_root_1_content_natural_14_width.get()) /(float) 2);
                        });
    self->field_root_1_content_natural_14_y.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((self->field_root_1_rectangle_4_preferred_height.get() -(float) self->field_root_1_content_natural_14_height.get()) /(float) 2);
                        });
    self->field_root_1_dark.set(false);
    self->field_root_1_empty_15_layout_cache.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::solve_box_layout([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4){ ::slint::cbindgen_private::BoxLayoutData o{}; o.alignment = a_0; o.cells = a_1; o.padding = a_2; o.size = a_3; o.spacing = a_4; return o; }(::slint::cbindgen_private::LayoutAlignment::Start, ::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 2>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = self->field_root_1_empty_16_layoutinfo_h.get();;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(layout_info.max, layout_info.max_percent, layout_info.min, layout_info.min_percent, layout_info.preferred, 1); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(90.66666666666666, layout_info.max_percent, 90.66666666666666, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ) }.data(), 2), [&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(10.666666666666666, 10.666666666666666), self->field_root_1_content_natural_14_width.get(), 16),::slint::private_api::make_slice<int>(std::array<int, 0>{  }.data(), 0));
                        });
    self->field_root_1_empty_15_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::box_layout_info(::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 2>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = self->field_root_1_empty_16_layoutinfo_h.get();;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(layout_info.max, layout_info.max_percent, layout_info.min, layout_info.min_percent, layout_info.preferred, 1); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(90.66666666666666, layout_info.max_percent, 90.66666666666666, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ) }.data(), 2),16,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(10.666666666666666, 10.666666666666666),::slint::cbindgen_private::LayoutAlignment::Start);
                        });
    self->field_root_1_empty_15_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::box_layout_info_ortho(::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 2>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(self->field_root_1_empty_16_layoutinfo_v.get()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1)) ) }.data(), 2),[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(10.666666666666666, 10.666666666666666));
                        });
    self->field_root_1_empty_16_layout_cache.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ std::array<int, 4> repeated_indices_array;   std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;self->repeater_1.track_instance_changes();repeated_indices_array[0] = cells_vector.size();repeated_indices_array[1] = self->repeater_1.len();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_1.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_1.len());
                                }self->repeater_2.track_instance_changes();repeated_indices_array[2] = cells_vector.size();repeated_indices_array[3] = self->repeater_2.len();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_2.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_2.len());
                                }::slint::cbindgen_private::Slice<int> repeated_indices = ::slint::private_api::make_slice(std::span(repeated_indices_array)); ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::solve_box_layout([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4){ ::slint::cbindgen_private::BoxLayoutData o{}; o.alignment = a_0; o.cells = a_1; o.padding = a_2; o.size = a_3; o.spacing = a_4; return o; }(::slint::cbindgen_private::LayoutAlignment::Center, cells, [&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0), ((self->field_root_1_content_natural_14_height.get() -(float) 10.666666666666666) -(float) 10.666666666666666), 5.333333333333333),repeated_indices); }();
                        });
    self->field_root_1_empty_16_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{    std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;self->repeater_1.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_1.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Horizontal, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_1.len());
                                }self->repeater_2.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_2.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Horizontal, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_2.len());
                                } ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::box_layout_info_ortho(cells,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0)); }();
                        });
    self->field_root_1_empty_16_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{    std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;self->repeater_1.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_1.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_1.len());
                                }self->repeater_2.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_2.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_2.len());
                                } ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::box_layout_info(cells,5.333333333333333,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0),::slint::cbindgen_private::LayoutAlignment::Center); }();
                        });
    self->field_root_1_empty_5_layout_cache.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::solve_box_layout([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4){ ::slint::cbindgen_private::BoxLayoutData o{}; o.alignment = a_0; o.cells = a_1; o.padding = a_2; o.size = a_3; o.spacing = a_4; return o; }(::slint::cbindgen_private::LayoutAlignment::Start, ::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 2>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = self->field_root_1_empty_6_layoutinfo_h.get();;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(layout_info.max, layout_info.max_percent, layout_info.min, layout_info.min_percent, layout_info.preferred, 1); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(90.66666666666666, layout_info.max_percent, 90.66666666666666, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ) }.data(), 2), [&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(10.666666666666666, 10.666666666666666), self->field_root_1_rectangle_4_width.get(), 16),::slint::private_api::make_slice<int>(std::array<int, 0>{  }.data(), 0));
                        });
    self->field_root_1_empty_5_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::box_layout_info(::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 2>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = self->field_root_1_empty_6_layoutinfo_h.get();;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(layout_info.max, layout_info.max_percent, layout_info.min, layout_info.min_percent, layout_info.preferred, 1); }()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&]{ [[maybe_unused]] auto layout_info = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(90.66666666666666, layout_info.max_percent, 90.66666666666666, layout_info.min_percent, layout_info.preferred, layout_info.stretch); }()) ) }.data(), 2),16,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(10.666666666666666, 10.666666666666666),::slint::cbindgen_private::LayoutAlignment::Start);
                        });
    self->field_root_1_empty_5_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::box_layout_info_ortho(::slint::private_api::make_slice<::slint::cbindgen_private::LayoutItemInfo>(std::array<::slint::cbindgen_private::LayoutItemInfo, 2>{ ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }(self->field_root_1_empty_6_layoutinfo_v.get()) ), ::slint::cbindgen_private::LayoutItemInfo ( [&](const auto &a_0){ ::slint::cbindgen_private::LayoutItemInfo o{}; o.constraint = a_0; return o; }([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1)) ) }.data(), 2),[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(10.666666666666666, 10.666666666666666));
                        });
    self->field_root_1_empty_6_layout_cache.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ std::array<int, 2> repeated_indices_array;   std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;self->repeater_0.track_instance_changes();repeated_indices_array[0] = cells_vector.size();repeated_indices_array[1] = self->repeater_0.len();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_0.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_0.len());
                                }::slint::cbindgen_private::Slice<int> repeated_indices = ::slint::private_api::make_slice(std::span(repeated_indices_array)); ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::solve_box_layout([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4){ ::slint::cbindgen_private::BoxLayoutData o{}; o.alignment = a_0; o.cells = a_1; o.padding = a_2; o.size = a_3; o.spacing = a_4; return o; }(::slint::cbindgen_private::LayoutAlignment::Center, cells, [&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0), ((self->field_root_1_rectangle_4_layoutinfo_v.get().preferred -(float) 10.666666666666666) -(float) 10.666666666666666), 5.333333333333333),repeated_indices); }();
                        });
    self->field_root_1_empty_6_layoutinfo_h.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{    std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;self->repeater_0.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_0.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Horizontal, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_0.len());
                                } ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::box_layout_info_ortho(cells,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0)); }();
                        });
    self->field_root_1_empty_6_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{    std::vector<::slint::cbindgen_private::LayoutItemInfo> cells_vector;self->repeater_0.track_instance_changes();{
                                    auto start_offset = cells_vector.size();
                                    self->repeater_0.for_each([&](const auto &sub_comp){ cells_vector.push_back(sub_comp->layout_item_info(::slint::cbindgen_private::Orientation::Vertical, std::nullopt)); });
                                    cells_vector.resize(start_offset + self->repeater_0.len());
                                } ::slint::cbindgen_private::Slice<::slint::cbindgen_private::LayoutItemInfo>cells = ::slint::private_api::make_slice(std::span(cells_vector)); return ::slint::private_api::box_layout_info(cells,5.333333333333333,[&](const auto &a_0, const auto &a_1){ ::slint::cbindgen_private::Padding o{}; o.begin = a_0; o.end = a_1; return o; }(0, 0),::slint::cbindgen_private::LayoutAlignment::Center); }();
                        });
    self->field_root_1_fixed_height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ [[maybe_unused]] auto tmp_root_1_panel_height = self->field_root_1_panel_height.get();;return (tmp_root_1_panel_height > 0 ? tmp_root_1_panel_height : ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 0) + self->field_root_1_rectangle_4_layoutinfo_v.get()).preferred); }();
                        });
    self->field_root_1_fixed_width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return [&]{ [[maybe_unused]] auto tmp_root_1_panel_width = self->field_root_1_panel_width.get();;return (tmp_root_1_panel_width > 0 ? tmp_root_1_panel_width : ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 0) + (([&]{ [[maybe_unused]] auto layout_info_1 = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(960, layout_info_1.max_percent, layout_info_1.min, layout_info_1.min_percent, layout_info_1.preferred, layout_info_1.stretch); }() + self->field_root_1_empty_5_layoutinfo_h.get()) + [&]{ [[maybe_unused]] auto layout_info_0 = ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_15_layoutinfo_h.get());;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(960, layout_info_0.max_percent, layout_info_0.min, layout_info_0.min_percent, layout_info_0.preferred, layout_info_0.stretch); }())).preferred); }();
                        });
    self->field_root_1.height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_fixed_height.get();
                        });
    self->field_root_1_learned.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return std::make_shared<::slint::VectorModel<bool>>(std::vector<bool>{  });
                        });
    self->field_root_1_loading.set(false);
    self->field_root_1_page.set(::slint::private_api::saturating_float_to_int(0));
    self->field_root_1_page_count.set(::slint::private_api::saturating_float_to_int(0));
    self->field_root_1_panel_height.set(0);
    self->field_root_1_panel_width.set(0);
    self->field_root_1_rectangle_4_candidates.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return std::make_shared<::slint::VectorModel<::slint::SharedString>>(std::vector<::slint::SharedString>{  });
                        });
    self->field_root_1_rectangle_4_layoutinfo_v.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return (([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_5_layoutinfo_v.get()) + ([&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 1) + self->field_root_1_empty_15_layoutinfo_v.get()));
                        });
    self->field_root_1_rectangle_4_learned.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return std::make_shared<::slint::VectorModel<bool>>(std::vector<bool>{  });
                        });
    self->field_root_1_rectangle_4_preferred_height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_rectangle_4_layoutinfo_v.get().preferred;
                        });
    self->field_root_1_rectangle_4_width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_fixed_width.get();
                        });
    self->field_root_1_rectangle_4_y.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((self->field_root_1_fixed_height.get() -(float) self->field_root_1_rectangle_4_layoutinfo_v.get().preferred) /(float) 2);
                        });
    self->field_root_1_selected_index.set(::slint::private_api::saturating_float_to_int(0));
    self->field_root_1.title.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::private_api::call_builtin(::slint::cbindgen_private::slint_builtin_default_window_title);
                        });
    self->field_root_1.width.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_fixed_width.get();
                        });
    self->field_toucharea_2.clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    (void)(self->callback_tracker_root_1_dismiss.get()), self->field_root_1_dismiss.call();
                });
    self->field_toucharea_2.enabled.set(true);
    self->field__shadow_3.background.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.279904064e9) : ::slint::Color::from_argb_encoded(+4.294967295e9)));
                        });
    self->field__shadow_3.blur.set(10.666666666666666);
    self->field__shadow_3.border_bottom_left_radius.set(13.333333333333332);
    self->field__shadow_3.border_bottom_right_radius.set(13.333333333333332);
    self->field__shadow_3.border_color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.282008923e9) : ::slint::Color::from_argb_encoded(+4.293256677e9)));
                        });
    self->field__shadow_3.border_top_left_radius.set(13.333333333333332);
    self->field__shadow_3.border_top_right_radius.set(13.333333333333332);
    self->field__shadow_3.border_width.set(1.3333333333333333);
    self->field__shadow_3.color.set(::slint::private_api::call_builtin(::slint::cbindgen_private::slint_builtin_rgb, 27, 74, 128, 0.12));
    self->field__shadow_3.offset_y.set(2.6666666666666665);
    self->field_rectangle_4.background.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.279904064e9) : ::slint::Color::from_argb_encoded(+4.294967295e9)));
                        });
    self->field_rectangle_4.border_color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.282008923e9) : ::slint::Color::from_argb_encoded(+4.293256677e9)));
                        });
    self->field_rectangle_4.border_radius.set(13.333333333333332);
    self->field_rectangle_4.border_width.set(1.3333333333333333);
    self->field_candidatecontrols_12.field_root_1_height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((self->field_root_1_rectangle_4_preferred_height.get() -(float) 10.666666666666666) -(float) 10.666666666666666);
                        });
    self->field_candidatecontrols_12.field_root_1_loading.set(false);
    self->field_candidatecontrols_12.field_root_1_page.set(::slint::private_api::saturating_float_to_int(0));
    self->field_candidatecontrols_12.field_root_1_page_count.set(::slint::private_api::saturating_float_to_int(0));
    self->field_candidatecontrols_12.field_root_1_page_down_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    self->field_root_1_rectangle_4_page_down_clicked.call();
                });
    self->field_candidatecontrols_12.field_root_1_page_up_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    self->field_root_1_rectangle_4_page_up_clicked.call();
                });
    self->field_candidatecontrols_12.field_root_1_settings_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    self->field_root_1_rectangle_4_settings_clicked.call();
                });
    self->field_candidatecontrols_12.field_root_1_x.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_empty_5_layout_cache.get()[2];
                        });
    self->field_candidatecontrols_12.field_root_1_y.set(10.666666666666666);
    self->field_content_natural_shadow_13.background.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.279904064e9) : ::slint::Color::from_argb_encoded(+4.294967295e9)));
                        });
    self->field_content_natural_shadow_13.blur.set(10.666666666666666);
    self->field_content_natural_shadow_13.border_bottom_left_radius.set(13.333333333333332);
    self->field_content_natural_shadow_13.border_bottom_right_radius.set(13.333333333333332);
    self->field_content_natural_shadow_13.border_color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.282008923e9) : ::slint::Color::from_argb_encoded(+4.293256677e9)));
                        });
    self->field_content_natural_shadow_13.border_top_left_radius.set(13.333333333333332);
    self->field_content_natural_shadow_13.border_top_right_radius.set(13.333333333333332);
    self->field_content_natural_shadow_13.border_width.set(1.3333333333333333);
    self->field_content_natural_shadow_13.color.set(::slint::private_api::call_builtin(::slint::cbindgen_private::slint_builtin_rgb, 27, 74, 128, 0.12));
    self->field_content_natural_shadow_13.offset_y.set(2.6666666666666665);
    self->field_content_natural_14.background.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.279904064e9) : ::slint::Color::from_argb_encoded(+4.294967295e9)));
                        });
    self->field_content_natural_14.border_color.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ::slint::Brush((self->globals->global_CandidateTheme->field_is_dark.get() ? ::slint::Color::from_argb_encoded(+4.282008923e9) : ::slint::Color::from_argb_encoded(+4.293256677e9)));
                        });
    self->field_content_natural_14.border_radius.set(13.333333333333332);
    self->field_content_natural_14.border_width.set(1.3333333333333333);
    self->field_candidatecontrols_22.field_root_1_height.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return ((self->field_root_1_content_natural_14_height.get() -(float) 10.666666666666666) -(float) 10.666666666666666);
                        });
    self->field_candidatecontrols_22.field_root_1_loading.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_loading.get();
                        });
    self->field_candidatecontrols_22.field_root_1_page.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_page.get();
                        });
    self->field_candidatecontrols_22.field_root_1_page_count.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_page_count.get();
                        });
    self->field_candidatecontrols_22.field_root_1_page_down_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    self->field_root_1_content_natural_14_page_down_clicked.call();
                });
    self->field_candidatecontrols_22.field_root_1_page_up_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    self->field_root_1_content_natural_14_page_up_clicked.call();
                });
    self->field_candidatecontrols_22.field_root_1_settings_clicked.set_handler(
                [this]() {
                    [[maybe_unused]] auto self = this;
                    self->field_root_1_content_natural_14_settings_clicked.call();
                });
    self->field_candidatecontrols_22.field_root_1_x.set_binding([this]() {
                            [[maybe_unused]] auto self = this;
                            return self->field_root_1_empty_15_layout_cache.get()[2];
                        });
    self->field_candidatecontrols_22.field_root_1_y.set(10.666666666666666);
    self->field_root_1.always_on_top.set_constant();
    self->field_root_1.background.set_constant();
    self->field_root_1.default_font_family.set_constant();
    self->field_root_1.default_font_size.set_constant();
    self->field_root_1.default_font_weight.set_constant();
    self->field_root_1.icon.set_constant();
    self->field_root_1.no_frame.set_constant();
    self->field_root_1.resize_border_width.set_constant();
    self->field_toucharea_2.enabled.set_constant();
    self->field_toucharea_2.mouse_cursor.set_constant();
    self->field__shadow_3.blur.set_constant();
    self->field__shadow_3.border_bottom_left_radius.set_constant();
    self->field__shadow_3.border_bottom_right_radius.set_constant();
    self->field__shadow_3.border_top_left_radius.set_constant();
    self->field__shadow_3.border_top_right_radius.set_constant();
    self->field__shadow_3.border_width.set_constant();
    self->field__shadow_3.color.set_constant();
    self->field__shadow_3.inset.set_constant();
    self->field__shadow_3.offset_x.set_constant();
    self->field__shadow_3.offset_y.set_constant();
    self->field__shadow_3.spread.set_constant();
    self->field_rectangle_4.border_radius.set_constant();
    self->field_rectangle_4.border_width.set_constant();
    self->field_candidatecontrols_12.field_root_1_loading.set_constant();
    self->field_candidatecontrols_12.field_root_1_page.set_constant();
    self->field_candidatecontrols_12.field_root_1_page_count.set_constant();
    self->field_candidatecontrols_12.field_root_1_y.set_constant();
    self->field_content_natural_shadow_13.blur.set_constant();
    self->field_content_natural_shadow_13.border_bottom_left_radius.set_constant();
    self->field_content_natural_shadow_13.border_bottom_right_radius.set_constant();
    self->field_content_natural_shadow_13.border_top_left_radius.set_constant();
    self->field_content_natural_shadow_13.border_top_right_radius.set_constant();
    self->field_content_natural_shadow_13.border_width.set_constant();
    self->field_content_natural_shadow_13.color.set_constant();
    self->field_content_natural_shadow_13.inset.set_constant();
    self->field_content_natural_shadow_13.offset_x.set_constant();
    self->field_content_natural_shadow_13.offset_y.set_constant();
    self->field_content_natural_shadow_13.spread.set_constant();
    self->field_content_natural_14.border_radius.set_constant();
    self->field_content_natural_14.border_width.set_constant();
    self->field_candidatecontrols_22.field_root_1_y.set_constant();
    self->repeater_0.set_model_binding([self] { (void)self; return self->field_root_1_rectangle_4_candidates.get(); });
    self->repeater_1.set_model_binding([self] { (void)self; return self->field_root_1_loading.get(); });
    self->repeater_2.set_model_binding([self] { (void)self; return self->field_root_1_candidates.get(); });
}

inline auto CandidateWindow::user_init () -> void{
    [[maybe_unused]] auto self = this;
}

inline auto CandidateWindow::layout_info (::slint::cbindgen_private::Orientation o) const -> ::slint::cbindgen_private::LayoutInfo{
    [[maybe_unused]] auto self = this;
    return o == ::slint::cbindgen_private::Orientation::Horizontal ? [&]{ [[maybe_unused]] auto layout_info = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 0);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(self->field_root_1_fixed_width.get(), layout_info.max_percent, self->field_root_1_fixed_width.get(), layout_info.min_percent, self->field_root_1_fixed_width.get(), layout_info.stretch); }() : [&]{ [[maybe_unused]] auto layout_info = [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(+3.4028234663852886e38, 100, 0, 0, 0, 0);;return [&](const auto &a_0, const auto &a_1, const auto &a_2, const auto &a_3, const auto &a_4, const auto &a_5){ ::slint::cbindgen_private::LayoutInfo o{}; o.max = a_0; o.max_percent = a_1; o.min = a_2; o.min_percent = a_3; o.preferred = a_4; o.stretch = a_5; return o; }(self->field_root_1_fixed_height.get(), layout_info.max_percent, self->field_root_1_fixed_height.get(), layout_info.min_percent, self->field_root_1_fixed_height.get(), layout_info.stretch); }();
}

inline auto CandidateWindow::item_geometry (uint32_t index) const -> ::slint::cbindgen_private::Rect{
    [[maybe_unused]] auto self = this;
    switch (index) {
        case 0: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_fixed_height.get()), float(self->field_root_1_fixed_width.get()), float(0), float(0)));
        case 1: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_fixed_height.get()), float(self->field_root_1_fixed_width.get()), float(0), float(0)));
        case 2: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_rectangle_4_layoutinfo_v.get().preferred), float(self->field_root_1_fixed_width.get()), float(0), float(self->field_root_1_rectangle_4_y.get())));
        case 3: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_rectangle_4_layoutinfo_v.get().preferred), float(self->field_root_1_fixed_width.get()), float(0), float(self->field_root_1_rectangle_4_y.get())));
        case 4: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(((self->field_root_1_rectangle_4_layoutinfo_v.get().preferred -(float) 10.666666666666666) -(float) 10.666666666666666)), float(self->field_root_1_empty_5_layout_cache.get()[1]), float(self->field_root_1_empty_5_layout_cache.get()[0]), float(10.666666666666666)));
        case 5: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(((self->field_root_1_rectangle_4_layoutinfo_v.get().preferred -(float) 10.666666666666666) -(float) 10.666666666666666)), float(90.66666666666666), float(self->field_root_1_empty_5_layout_cache.get()[2]), float(10.666666666666666)));
        case 6: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_content_natural_14_height.get()), float(self->field_root_1_content_natural_14_width.get()), float(self->field_root_1_content_natural_14_x.get()), float(self->field_root_1_content_natural_14_y.get())));
        case 7: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(self->field_root_1_content_natural_14_height.get()), float(self->field_root_1_content_natural_14_width.get()), float(self->field_root_1_content_natural_14_x.get()), float(self->field_root_1_content_natural_14_y.get())));
        case 13: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(((self->field_root_1_content_natural_14_height.get() -(float) 10.666666666666666) -(float) 10.666666666666666)), float(self->field_root_1_empty_15_layout_cache.get()[1]), float(self->field_root_1_empty_15_layout_cache.get()[0]), float(10.666666666666666)));
        case 14: return ::slint::private_api::convert_anonymous_rect(std::make_tuple(float(((self->field_root_1_content_natural_14_height.get() -(float) 10.666666666666666) -(float) 10.666666666666666)), float(90.66666666666666), float(self->field_root_1_empty_15_layout_cache.get()[2]), float(10.666666666666666)));
    }
    if (index == 5) {
        return self->field_candidatecontrols_12.item_geometry(0);
    } else if (index >= 9 && index < 13) {
        return self->field_candidatecontrols_12.item_geometry(index - 8);
    } else if (index == 14) {
        return self->field_candidatecontrols_22.item_geometry(0);
    } else if (index >= 17 && index < 21) {
        return self->field_candidatecontrols_22.item_geometry(index - 16);
    } else return {};
}

inline auto CandidateWindow::accessible_role (uint32_t index) const -> ::slint::cbindgen_private::AccessibleRole{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    if (index == 5) {
        return self->field_candidatecontrols_12.accessible_role(0);
    } else if (index >= 9 && index < 13) {
        return self->field_candidatecontrols_12.accessible_role(index - 8);
    } else if (index == 14) {
        return self->field_candidatecontrols_22.accessible_role(0);
    } else if (index >= 17 && index < 21) {
        return self->field_candidatecontrols_22.accessible_role(index - 16);
    } else return {};
}

inline auto CandidateWindow::accessible_string_property (uint32_t index, ::slint::cbindgen_private::AccessibleStringProperty what) const -> std::optional<::slint::SharedString>{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(what)) {
    }
    if (index == 5) {
        return self->field_candidatecontrols_12.accessible_string_property(0, what);
    } else if (index >= 9 && index < 13) {
        return self->field_candidatecontrols_12.accessible_string_property(index - 8, what);
    } else if (index == 14) {
        return self->field_candidatecontrols_22.accessible_string_property(0, what);
    } else if (index >= 17 && index < 21) {
        return self->field_candidatecontrols_22.accessible_string_property(index - 16, what);
    } else return {};
}

inline auto CandidateWindow::accessibility_action (uint32_t index, const ::slint::cbindgen_private::AccessibilityAction &action) const -> void{
    [[maybe_unused]] auto self = this;
    switch ((index << 8) | uintptr_t(action.tag)) {
    }
    if (index == 5) {
        return self->field_candidatecontrols_12.accessibility_action(0, action);
    } else if (index >= 9 && index < 13) {
        return self->field_candidatecontrols_12.accessibility_action(index - 8, action);
    } else if (index == 14) {
        return self->field_candidatecontrols_22.accessibility_action(0, action);
    } else if (index >= 17 && index < 21) {
        return self->field_candidatecontrols_22.accessibility_action(index - 16, action);
    } else return ;
}

inline auto CandidateWindow::supported_accessibility_actions (uint32_t index) const -> uint32_t{
    [[maybe_unused]] auto self = this;
    switch (index) {
    }
    if (index == 5) {
        return self->field_candidatecontrols_12.supported_accessibility_actions(0);
    } else if (index >= 9 && index < 13) {
        return self->field_candidatecontrols_12.supported_accessibility_actions(index - 8);
    } else if (index == 14) {
        return self->field_candidatecontrols_22.supported_accessibility_actions(0);
    } else if (index >= 17 && index < 21) {
        return self->field_candidatecontrols_22.supported_accessibility_actions(index - 16);
    } else return {};
}

inline auto CandidateWindow::ensure_instantiated () const -> bool{
    [[maybe_unused]] auto self = this;
    bool _changed = false;
    _changed |= self->field_candidatecontrols_12.ensure_instantiated();
    _changed |= self->field_candidatecontrols_22.ensure_instantiated();
    _changed |= self->repeater_0.ensure_updated(self);
    _changed |= self->repeater_1.ensure_updated(self);
    _changed |= self->repeater_2.ensure_updated(self);
    return _changed;
}

inline auto CandidateWindow::visit_dynamic_children (uint32_t dyn_index, [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor) const -> uint64_t{
        auto self = this;
        switch(dyn_index) { 
        case 3:  {
                        return self->field_candidatecontrols_12.visit_dynamic_children(dyn_index - 3, order, visitor);
                    }
        case 4:  {
                        return self->field_candidatecontrols_22.visit_dynamic_children(dyn_index - 4, order, visitor);
                    }
        case 0: {
                return self->repeater_0.visit(order, visitor);
            }
        case 1: {
                return self->repeater_1.visit(order, visitor);
            }
        case 2: {
                return self->repeater_2.visit(order, visitor);
            } };
        std::abort();
}

inline auto CandidateWindow::subtree_range (uintptr_t dyn_index) const -> ::slint::private_api::IndexRange{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 3:  {
                        return self->field_candidatecontrols_12.subtree_range(dyn_index - 3);
                    }
        case 4:  {
                        return self->field_candidatecontrols_22.subtree_range(dyn_index - 4);
                    }
        case 0: {
                self->repeater_0.track_instance_changes();
                return self->repeater_0.index_range();
            }
        case 1: {
                self->repeater_1.track_instance_changes();
                return self->repeater_1.index_range();
            }
        case 2: {
                self->repeater_2.track_instance_changes();
                return self->repeater_2.index_range();
            } };
        std::abort();
}

inline auto CandidateWindow::subtree_component (uintptr_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) const -> void{
    [[maybe_unused]] auto self = this;
        switch(dyn_index) { 
        case 3:  {
                        self->field_candidatecontrols_12.subtree_component(dyn_index - 3, subtree_index, result);
                        return;
                    }
        case 4:  {
                        self->field_candidatecontrols_22.subtree_component(dyn_index - 4, subtree_index, result);
                        return;
                    }
        case 0: {
                *result = self->repeater_0.instance_at(subtree_index);
                return;
            }
        case 1: {
                *result = self->repeater_1.instance_at(subtree_index);
                return;
            }
        case 2: {
                *result = self->repeater_2.instance_at(subtree_index);
                return;
            } };
        std::abort();
}

inline auto CandidateWindow::visit_children (::slint::private_api::ItemTreeRef component, intptr_t index, ::slint::private_api::TraversalOrder order, ::slint::private_api::ItemVisitorRefMut visitor) -> uint64_t{
    static const auto dyn_visit = [] (const void *base,  [[maybe_unused]] ::slint::private_api::TraversalOrder order, [[maybe_unused]] ::slint::private_api::ItemVisitorRefMut visitor, [[maybe_unused]] uint32_t dyn_index) -> uint64_t {
        [[maybe_unused]] auto self = reinterpret_cast<const CandidateWindow*>(base);
        return self->visit_dynamic_children(dyn_index, order, visitor);
    };
    auto self = reinterpret_cast<const CandidateWindow*>(component.instance);
    auto self_rc = self->self_weak.lock()->into_dyn();
    return ::slint::cbindgen_private::slint_visit_item_tree(&self_rc, get_item_tree(component), index, order, visitor, dyn_visit);
}

inline auto CandidateWindow::get_item_ref (::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::private_api::ItemRef{
    return ::slint::private_api::get_item_ref(component, get_item_tree(component), item_array(), index);
}

inline auto CandidateWindow::get_subtree_range ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index) -> ::slint::private_api::IndexRange{
    auto self = reinterpret_cast<const CandidateWindow*>(component.instance);
    return self->subtree_range(dyn_index);
}

inline auto CandidateWindow::get_subtree ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t dyn_index, [[maybe_unused]] uintptr_t subtree_index, [[maybe_unused]] ::slint::private_api::ItemTreeWeak *result) -> void{
    auto self = reinterpret_cast<const CandidateWindow*>(component.instance);
    self->subtree_component(dyn_index, subtree_index, result);
}

inline auto CandidateWindow::get_item_tree (::slint::private_api::ItemTreeRef) -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    return item_tree();
}

inline auto CandidateWindow::parent_node ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::private_api::ItemWeak *result) -> void{
}

inline auto CandidateWindow::embed_component ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] const ::slint::private_api::ItemTreeWeak *parent_component, [[maybe_unused]] const uint32_t parent_index) -> bool{
    return false; /* todo! */
}

inline auto CandidateWindow::subtree_index ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> uintptr_t{
    return std::numeric_limits<uintptr_t>::max();
}

inline auto CandidateWindow::item_tree () -> ::slint::cbindgen_private::Slice<::slint::private_api::ItemTreeNode>{
    static const ::slint::private_api::ItemTreeNode children[] {
        ::slint::private_api::make_item_node(3, 1, 0, 0, false), 
::slint::private_api::make_item_node(0, 4, 0, 1, false), 
::slint::private_api::make_item_node(0, 4, 0, 2, false), 
::slint::private_api::make_item_node(4, 4, 0, 3, false), 
::slint::private_api::make_item_node(1, 8, 3, 4, false), 
::slint::private_api::make_item_node(3, 9, 3, 5, false), 
::slint::private_api::make_item_node(0, 13, 3, 6, false), 
::slint::private_api::make_item_node(2, 13, 3, 7, false), 
::slint::private_api::make_dyn_node(0, 4), 
::slint::private_api::make_item_node(0, 12, 5, 8, false), 
::slint::private_api::make_item_node(1, 12, 5, 9, false), 
::slint::private_api::make_dyn_node(3, 5), 
::slint::private_api::make_item_node(0, 13, 10, 10, true), 
::slint::private_api::make_item_node(2, 15, 7, 11, false), 
::slint::private_api::make_item_node(3, 17, 7, 12, false), 
::slint::private_api::make_dyn_node(1, 13), 
::slint::private_api::make_dyn_node(2, 13), 
::slint::private_api::make_item_node(0, 20, 14, 13, false), 
::slint::private_api::make_item_node(1, 20, 14, 14, false), 
::slint::private_api::make_dyn_node(4, 14), 
::slint::private_api::make_item_node(0, 21, 18, 15, true) };
    return ::slint::private_api::make_slice(std::span(children));
}

inline auto CandidateWindow::item_array () -> const ::slint::private_api::ItemArray{
    static const ::slint::private_api::ItemArrayEntry items[] {
        { SLINT_GET_ITEM_VTABLE(WindowItemVTable),  offsetof(CandidateWindow, field_root_1) }, 
{ SLINT_GET_ITEM_VTABLE(TouchAreaVTable),  offsetof(CandidateWindow, field_toucharea_2) }, 
{ SLINT_GET_ITEM_VTABLE(BoxShadowVTable),  offsetof(CandidateWindow, field__shadow_3) }, 
{ SLINT_GET_ITEM_VTABLE(BasicBorderRectangleVTable),  offsetof(CandidateWindow, field_rectangle_4) }, 
{ SLINT_GET_ITEM_VTABLE(EmptyVTable),  offsetof(CandidateWindow, field_empty_6) }, 
{ SLINT_GET_ITEM_VTABLE(EmptyVTable), offsetof(CandidateWindow, field_candidatecontrols_12) +  offsetof(CandidateControls_root_1, field_root_1) }, 
{ SLINT_GET_ITEM_VTABLE(BoxShadowVTable),  offsetof(CandidateWindow, field_content_natural_shadow_13) }, 
{ SLINT_GET_ITEM_VTABLE(BasicBorderRectangleVTable),  offsetof(CandidateWindow, field_content_natural_14) }, 
{ SLINT_GET_ITEM_VTABLE(RectangleVTable), offsetof(CandidateWindow, field_candidatecontrols_12) +  offsetof(CandidateControls_root_1, field_rectangle_2) }, 
{ SLINT_GET_ITEM_VTABLE(TouchAreaVTable), offsetof(CandidateWindow, field_candidatecontrols_12) +  offsetof(CandidateControls_root_1, field_toucharea_3) }, 
{ SLINT_GET_ITEM_VTABLE(ImageItemVTable), offsetof(CandidateWindow, field_candidatecontrols_12) +  offsetof(CandidateControls_root_1, field_image_4) }, 
{ SLINT_GET_ITEM_VTABLE(EmptyVTable),  offsetof(CandidateWindow, field_empty_16) }, 
{ SLINT_GET_ITEM_VTABLE(EmptyVTable), offsetof(CandidateWindow, field_candidatecontrols_22) +  offsetof(CandidateControls_root_1, field_root_1) }, 
{ SLINT_GET_ITEM_VTABLE(RectangleVTable), offsetof(CandidateWindow, field_candidatecontrols_22) +  offsetof(CandidateControls_root_1, field_rectangle_2) }, 
{ SLINT_GET_ITEM_VTABLE(TouchAreaVTable), offsetof(CandidateWindow, field_candidatecontrols_22) +  offsetof(CandidateControls_root_1, field_toucharea_3) }, 
{ SLINT_GET_ITEM_VTABLE(ImageItemVTable), offsetof(CandidateWindow, field_candidatecontrols_22) +  offsetof(CandidateControls_root_1, field_image_4) } };
    return ::slint::private_api::make_slice(std::span(items));
}

inline auto CandidateWindow::layout_info ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, ::slint::cbindgen_private::Orientation o) -> ::slint::cbindgen_private::LayoutInfo{
    return reinterpret_cast<const CandidateWindow*>(component.instance)->layout_info(o);
}

inline auto CandidateWindow::ensure_instantiated ([[maybe_unused]] ::slint::private_api::ItemTreeRef component) -> bool{
    return reinterpret_cast<const CandidateWindow*>(component.instance)->ensure_instantiated();
}

inline auto CandidateWindow::item_geometry ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, uint32_t index) -> ::slint::cbindgen_private::LogicalRect{
    return reinterpret_cast<const CandidateWindow*>(component.instance)->item_geometry(index);
}

inline auto CandidateWindow::accessible_role ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> ::slint::cbindgen_private::AccessibleRole{
    return reinterpret_cast<const CandidateWindow*>(component.instance)->accessible_role(index);
}

inline auto CandidateWindow::accessible_string_property ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::AccessibleStringProperty what, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    if (auto r = reinterpret_cast<const CandidateWindow*>(component.instance)->accessible_string_property(index, what)) { *result = *r; return true; } else { return false; }
}

inline auto CandidateWindow::accessibility_action ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] const ::slint::cbindgen_private::AccessibilityAction *action) -> void{
    reinterpret_cast<const CandidateWindow*>(component.instance)->accessibility_action(index, *action);
}

inline auto CandidateWindow::supported_accessibility_actions ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index) -> uint32_t{
    return reinterpret_cast<const CandidateWindow*>(component.instance)->supported_accessibility_actions(index);
}

inline auto CandidateWindow::element_infos ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow::element_testable_properties ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow::element_testable_property_value ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] uint32_t index, [[maybe_unused]] ::slint::cbindgen_private::Slice<uint8_t> property_name, [[maybe_unused]] ::slint::SharedString *result) -> bool{
    return false;
}

inline auto CandidateWindow::window_adapter ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] bool do_create, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::private_api::WindowAdapterRc>* result) -> void{
    *reinterpret_cast<::slint::private_api::WindowAdapterRc*>(result) = reinterpret_cast<const CandidateWindow*>(component.instance)->globals->window().window_handle();
}

inline auto CandidateWindow::slint_context ([[maybe_unused]] ::slint::private_api::ItemTreeRef component, [[maybe_unused]] ::slint::cbindgen_private::Option<::slint::cbindgen_private::SlintContext>* result) -> void{
}

inline auto CandidateWindow::create () -> ::slint::ComponentHandle<CandidateWindow>{
    auto self_rc = vtable::VRc<::slint::private_api::ItemTreeVTable, CandidateWindow>::make();
    auto self = const_cast<CandidateWindow *>(&*self_rc);
    self->self_weak = vtable::VWeak(self_rc).into_dyn();
    ::slint::cbindgen_private::slint_ensure_backend();
    auto globals = std::make_shared<SharedGlobals>();
    self->globals = globals;
    globals->root_weak = self->self_weak;
    globals->init_globals();
    ::slint::private_api::register_item_tree(&self_rc.into_dyn(), self->globals->m_window);
    self->init(std::to_address(self->globals), self->self_weak, 0, 1 );
    auto &window = self->globals->window();
    self->user_init();
    self->globals->window();
    ::slint::cbindgen_private::slint_windowrc_ensure_tree_instantiated(reinterpret_cast<const ::slint::cbindgen_private::WindowAdapterRcOpaque*>(&window.window_handle()));
    return ::slint::ComponentHandle<CandidateWindow>{ self_rc };
}

inline CandidateWindow::~CandidateWindow (){
    if (auto &window = globals->m_window) window->window_handle().unregister_item_tree(this, item_array());
}

inline auto CandidateWindow::get_candidates () const -> std::shared_ptr<::slint::Model<::slint::SharedString>>{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_candidates.get();
}

inline auto CandidateWindow::set_candidates (const std::shared_ptr<::slint::Model<::slint::SharedString>> &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_candidates.set(value);
}

inline auto CandidateWindow::get_dark () const -> bool{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_dark.get();
}

inline auto CandidateWindow::set_dark (const bool &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_dark.set(value);
}

inline auto CandidateWindow::invoke_delete_candidate (int arg_0) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_delete_candidate.call(arg_0);
}

template<std::invocable<int> Functor> inline auto CandidateWindow::on_delete_candidate (Functor && callback_handler) const{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_delete_candidate.set_handler(std::forward<Functor>(callback_handler));
    self->callback_tracker_root_1_delete_candidate.mark_dirty();
}

inline auto CandidateWindow::invoke_dismiss () const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_dismiss.call();
}

template<std::invocable<> Functor> inline auto CandidateWindow::on_dismiss (Functor && callback_handler) const{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_dismiss.set_handler(std::forward<Functor>(callback_handler));
    self->callback_tracker_root_1_dismiss.mark_dirty();
}

inline auto CandidateWindow::get_learned () const -> std::shared_ptr<::slint::Model<bool>>{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_learned.get();
}

inline auto CandidateWindow::set_learned (const std::shared_ptr<::slint::Model<bool>> &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_learned.set(value);
}

inline auto CandidateWindow::get_loading () const -> bool{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_loading.get();
}

inline auto CandidateWindow::set_loading (const bool &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_loading.set(value);
}

inline auto CandidateWindow::get_natural_height () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_content_natural_14_preferred_height.get();
}

inline auto CandidateWindow::get_natural_width () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_content_natural_14_preferred_width.get();
}

inline auto CandidateWindow::get_page () const -> int{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_page.get();
}

inline auto CandidateWindow::set_page (const int &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_page.set(value);
}

inline auto CandidateWindow::get_page_count () const -> int{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_page_count.get();
}

inline auto CandidateWindow::set_page_count (const int &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_page_count.set(value);
}

inline auto CandidateWindow::invoke_page_down_clicked () const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_page_down_clicked.call();
}

template<std::invocable<> Functor> inline auto CandidateWindow::on_page_down_clicked (Functor && callback_handler) const{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_page_down_clicked.set_handler(std::forward<Functor>(callback_handler));
    self->callback_tracker_root_1_page_down_clicked.mark_dirty();
}

inline auto CandidateWindow::invoke_page_up_clicked () const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_page_up_clicked.call();
}

template<std::invocable<> Functor> inline auto CandidateWindow::on_page_up_clicked (Functor && callback_handler) const{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_page_up_clicked.set_handler(std::forward<Functor>(callback_handler));
    self->callback_tracker_root_1_page_up_clicked.mark_dirty();
}

inline auto CandidateWindow::get_panel_height () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_panel_height.get();
}

inline auto CandidateWindow::set_panel_height (const float &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_panel_height.set(value);
}

inline auto CandidateWindow::get_panel_width () const -> float{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_panel_width.get();
}

inline auto CandidateWindow::set_panel_width (const float &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_panel_width.set(value);
}

inline auto CandidateWindow::invoke_select_candidate (int arg_0) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_select_candidate.call(arg_0);
}

template<std::invocable<int> Functor> inline auto CandidateWindow::on_select_candidate (Functor && callback_handler) const{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_select_candidate.set_handler(std::forward<Functor>(callback_handler));
    self->callback_tracker_root_1_select_candidate.mark_dirty();
}

inline auto CandidateWindow::get_selected_index () const -> int{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_selected_index.get();
}

inline auto CandidateWindow::set_selected_index (const int &value) const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_selected_index.set(value);
}

inline auto CandidateWindow::invoke_settings_clicked () const -> void{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    return self->field_root_1_settings_clicked.call();
}

template<std::invocable<> Functor> inline auto CandidateWindow::on_settings_clicked (Functor && callback_handler) const{
    ::slint::private_api::assert_main_thread();
    [[maybe_unused]] auto self = this;
    self->field_root_1_settings_clicked.set_handler(std::forward<Functor>(callback_handler));
    self->callback_tracker_root_1_settings_clicked.mark_dirty();
}

inline auto CandidateWindow::show () -> void{
    globals->window().show();
}

inline auto CandidateWindow::hide () -> void{
    globals->window().hide();
}

inline auto CandidateWindow::window () const -> ::slint::Window&{
    return globals->window();
}

inline auto CandidateWindow::run () -> void{
    show();
    ::slint::run_event_loop();
    hide();
}
