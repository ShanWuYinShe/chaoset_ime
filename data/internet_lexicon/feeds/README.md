# 子代理分站词库（2026-12-10）

本轮由 3 个子代理分别负责微博/百度贴吧/rednote（小红书公开站）的公开瀑布流取样、分词、查重和拼音自检；主 agent 只做最终验收。

| 文件 | 平台 | 接受词 | 样本 |
|---|---|---|---|
| `weibo_lexicon.tsv` | 微博 `m.weibo.cn` 访客公开 feed | 4 | 15 条有正文帖子；滚动 1 次触发登录跳转即停 |
| `tieba_lexicon.tsv` | 百度贴吧热议榜/公开单帖 | 8 | 30 条话题 + 8 个详情页；首页安全验证未绕过 |
| `xhs_lexicon.tsv` | rednote `www.rednote.com` 公开站 | 28 | 50 条标题 + 9 篇详情 + 64 条可见评论 |

分站文件是子代理自检后的完整词库，列：`term pinyin weight type source evidence_count`；`#` 开头为说明。

边界：只读公开页面，未登录、未扫码、未绕验证码/反爬；不提交平台原文/用户名；样本为有界取样，不是全站/2G 级语料。

## 子代理自检

- 只收 2-6 字纯汉字，有样本证据，去重，拼音音节数=字数，逐音节通过 409 音节表。
- 词表内去重，并与 `data/dict_common.tsv`、`data/internet_lexicon/chaoset_internet.tsv` 去重。
- 微博 `accepted=4 rejected=13 bad_pinyin=0 duplicates=0`；贴吧 `8/40/0/0`；rednote `28/47/0/0`。
- 主 agent 验收后，只把 21 条并入总候选；验收明细见 `acceptance.md`。