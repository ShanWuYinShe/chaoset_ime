// 预编辑分层显示属性（Windows TSF）：辅助声明，实现见 tip_display.cpp。
//
// 视觉契约见 docs/ui-parity.md「预编辑分层样式」：
//   * 剩余拼音（未确认）：品牌蓝 #0066EB 文字 + 点状下划线（TF_LS_DOT）；
//   * 已确认段：宿主默认正文色 + 品牌蓝实线下划线（TF_LS_SOLID）。
// 两段同属一条合成（confirmedPreedit_ + preedit），通过 GUID_PROP_ATTRIBUTE
// 的显示属性 atom 区分；提交/取消/外部终止前清除，避免样式残留到落盘正文。

#ifndef CHAOSET_WIN_TIP_DISPLAY_HPP_
#define CHAOSET_WIN_TIP_DISPLAY_HPP_

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <msctf.h>

#include <cstddef>

namespace chaoset::win {

// 对合成范围 [range] 设显示属性：前 confirmedUnits 个 UTF-16 码元为已确认段
// （实线下划线），其余 totalUnits - confirmedUnits 为剩余拼音（品牌蓝点状下划线）。
// 边界：confirmedUnits == 0 全拼音；confirmedUnits == totalUnits 全已确认。
void applyPreeditDisplayAttributes(ITfContext* ctx, TfEditCookie ec, ITfRange* range,
                                   std::size_t confirmedUnits, std::size_t totalUnits);

// 清除合成范围上的显示属性；ctx 可为空（经 ITfRange::GetContext 取回）。
void clearPreeditDisplayAttributes(ITfContext* ctx, TfEditCookie ec, ITfRange* range);

}  // namespace chaoset::win

#endif  // CHAOSET_WIN_TIP_DISPLAY_HPP_
