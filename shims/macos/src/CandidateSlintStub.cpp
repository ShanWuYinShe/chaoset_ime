// CandidateSlintStub.cpp：x86_64 macOS 无官方 Slint-cpp 运行时的空实现。
// 让 x86_64 Swift 壳与 arm64 版保持同一份源码链接通过；x86_64 下候选窗
// 不显示 Slint 矢量层，仅 arm64 提供完整 Slint 候选窗视觉。
extern "C" {
void *chaoset_slint_create(void) { return nullptr; }
void chaoset_slint_destroy(void *ptr) { (void)ptr; }
void chaoset_slint_set_callbacks(void (*)(int), void (*)(), void (*)(), void (*)(), void (*)(), void (*)(int)) {}
void chaoset_slint_update(void *, const char *const *, const unsigned char *, int, int, int, int, int, int, float *, float *) {}
void chaoset_slint_render(void *, float, float) {}
void chaoset_slint_hide(void *) {}
}
