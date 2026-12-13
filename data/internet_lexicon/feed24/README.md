# 第四轮 24h 滚动取样分站词库（2026-12-12 ~ 12-13）

按用户要求 24 小时滚动、评论优先、短批次断点续跑；微博/贴吧/rednote/B 站公开页面取样，主 agent 逐轮验收。

| 文件 | 平台 | 验收条数 | 样本口径 |
|---|---|---:|---|
| `weibo_lexicon.tsv` | 微博 newlogin 桌面 | 124 | 23 轮（round1–23），评论优先，登录弹窗点 X/Escape 刷新 |
| `tieba_lexicon.tsv` | 贴吧首页/公开吧页 | 53 | 34 轮（round1–34），楼层优先，hottopic 枯竭后轮换吧页+pn |
| `xhs_lexicon.tsv` | rednote `/zh` | 477 | 65 轮，登录弹窗点关闭/刷新 |
| `bili_lexicon.tsv` | B 站公开视频评论 | 17 | 累计 4,477 视频/5,917 评论，影子 DOM 评论优先 |

列：`term pinyin weight type source evidence_count`；`#` 开头为说明。

主 agent 验收：从候选 783 条中并入 **671 条**（微博 124、贴吧 53、rednote 477、B 站 17）；拒绝专名/角色/截词/碎片/低质词，不因敏感单独过滤，明细见 `acceptance.md`。

这 671 条已并入内置词库：新增 `data/categories/11_feed24_2026.tsv`，追加到 `data/dict_hot.tsv` 第 11 段，
`data/dict_common.tsv` 由 200,160 增至 200,831 条；候选目录保留作来源与验收记录。

边界：未登录、不绕验证；只取公开可见短文本；不提交原文/用户名；样本有界，不是全量。
