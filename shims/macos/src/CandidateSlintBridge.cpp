// CandidateSlintBridge.cpp：macOS Swift 壳 ↔ shims/settings/ui/candidate.slint
// 的 Slint-cpp 桥接层。
//
// 所有候选词视觉（键帽、蓝色预选胶囊、学习标记、双滑杆 SVG 齿轮、上下双箭头、
// 页码与浅/深配色）都来自共享的 candidate.slint；本文件只做数据/回调转接，
// 并采用 Slint 的软件渲染器把候选窗场景渲染成像素缓冲，交给 Swift 宿主
// 以 NSBitmapImageRep / CGImage 显示（不调用任何 AppKit 手绘代码）。
//
// 窗口层级、焦点守卫、鼠标命中与 VoiceOver 契约仍由 CandidatePanelView.swift
// 与 CandidatePanel.swift 持有。

#include <slint.h>
#include <slint-platform.h>
#include <candidate.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct ChaosetSlintCandidateHandle {
    explicit ChaosetSlintCandidateHandle(slint::ComponentHandle<CandidateWindow> w)
        : window(std::move(w)) {}
    slint::ComponentHandle<CandidateWindow> window;
    // 窗口由 Slint 自带 winit 后端创建，FemtoVG/Skia 原生 alpha 渲染
    int width = 0;
    int height = 0;
};

struct ChaosetSlintCallbacks {
    std::function<void(int)> select;
    std::function<void()> settings;
    std::function<void()> page_up;
    std::function<void()> page_down;
    std::function<void()> dismiss;
    std::function<void(int)> delete_candidate;
};

namespace {

ChaosetSlintCallbacks g_callbacks;
static int g_slint_instance_count = 0;

// 候选窗使用 Slint 自带 winit 平台后端（不覆盖平台）：
// 调用 CandidateWindow::create() 前由 slint_ensure_backend() 初始化自带后端，
// 其 WindowAdapter 使用 FemtoVG/Skia 矢量抗锯齿渲染与 SVG 支持。
void ensure_platform() {
    static bool registered = []() {
        ::slint::cbindgen_private::slint_ensure_backend();
        return true;
    }();
    (void)registered;
}

}  // namespace

extern "C" {

void *chaoset_slint_create(void) {
    ensure_platform();
    ++g_slint_instance_count;
    auto *handle = new ChaosetSlintCandidateHandle(CandidateWindow::create());
    handle->window->on_select_candidate([](int index) {
        if (g_callbacks.select) g_callbacks.select(index);
    });
    handle->window->on_settings_clicked([]() {
        if (g_callbacks.settings) g_callbacks.settings();
    });
    handle->window->on_page_up_clicked([]() {
        if (g_callbacks.page_up) g_callbacks.page_up();
    });
    handle->window->on_page_down_clicked([]() {
        if (g_callbacks.page_down) g_callbacks.page_down();
    });
    handle->window->on_dismiss([]() {
        if (g_callbacks.dismiss) g_callbacks.dismiss();
    });
    handle->window->on_delete_candidate([](int index) {
        if (g_callbacks.delete_candidate) g_callbacks.delete_candidate(index);
    });
    return handle;
}

void chaoset_slint_destroy(void *ptr) {
    delete static_cast<ChaosetSlintCandidateHandle *>(ptr);
    if (--g_slint_instance_count == 0) {
        // 保留平台直到进程退出：避免 TSF FreeLibrary 后残留 Windows 过程悬垂。
    }
}

void chaoset_slint_set_callbacks(
    void (*select)(int),
    void (*settings)(),
    void (*page_up)(),
    void (*page_down)(),
    void (*dismiss)(),
    void (*delete_candidate)(int)) {
    g_callbacks.select = select;
    g_callbacks.settings = settings;
    g_callbacks.page_up = page_up;
    g_callbacks.page_down = page_down;
    g_callbacks.dismiss = dismiss;
    g_callbacks.delete_candidate = delete_candidate;
}

// 由 Swift 侧在显示前调用：把内容属性写入 Slint 组件，读出自然尺寸（逻辑像素），
// 再让 NSPanel 按该尺寸定位；Slint 内部负责矢量绘制与 SVG 图标栅格化。
void chaoset_slint_update(void *ptr,
                          const char *const *texts, const unsigned char *learned_flags, int count,
                          int page, int page_count, int selected_index,
                          int loading, int dark,
                          float *out_natural_width, float *out_natural_height) {
    auto *handle = static_cast<ChaosetSlintCandidateHandle *>(ptr);
    if (handle == nullptr) return;
    auto &w = *handle->window;
    std::vector<slint::SharedString> items;
    std::vector<bool> learned;
    items.reserve(static_cast<std::size_t>(count > 0 ? count : 0));
    learned.reserve(static_cast<std::size_t>(count > 0 ? count : 0));
    for (int i = 0; i < count; ++i) {
        items.emplace_back(texts[i] != nullptr ? texts[i] : "");
        learned.push_back(learned_flags != nullptr && learned_flags[i] != 0);
    }
    w.global<CandidateTheme>().set_is_dark(dark != 0);
    w.set_dark(dark != 0);
    w.set_candidates(std::make_shared<slint::VectorModel<slint::SharedString>>(std::move(items)));
    w.set_learned(std::make_shared<slint::VectorModel<bool>>(std::move(learned)));
    w.set_page(page);
    w.set_page_count(page_count);
    w.set_selected_index(selected_index);
    w.set_loading(loading != 0);
    w.set_panel_width(w.get_natural_width());
    w.set_panel_height(w.get_natural_height());
    if (out_natural_width) *out_natural_width = w.get_natural_width();
    if (out_natural_height) *out_natural_height = w.get_natural_height();
}

// 由宿主在 Session 更新时调用，立即让 Slint 重绘其原生层（含 alpha 合成）。
void chaoset_slint_render(void *ptr, float x, float y) {
    auto *handle = static_cast<ChaosetSlintCandidateHandle *>(ptr);
    if (!handle) return;
    // x/y 为 macOS 屏幕坐标（左上原点，pt）；Slint 窗口同坐标系。
    handle->window->window().set_position(slint::LogicalPosition({x, y}));
    handle->window->show();
}

void chaoset_slint_hide(void *ptr) {
    auto *handle = static_cast<ChaosetSlintCandidateHandle *>(ptr);
    if (handle) handle->window->hide();
}

}  // extern "C"
