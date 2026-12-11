# 指定桌面入口分站词库（2026-12-11）

按用户给定桌面 URL 二次取样；3 个子代理各自产出词库并自检，主 agent 只验收。

| 文件 | 平台/入口 | 自检接受 | 样本 |
|---|---|---|---|
| `weibo_lexicon.tsv` | 微博桌面 `newlogin?...openLoginLayer=0` | 20 | 301 条 feed/49 屏、20 详情、100 评论 |
| `tieba_lexicon.tsv` | 贴吧桌面 `tieba.baidu.com` + 热议榜回退 | 7 | 首页触发安全验证；榜单 60 条、20 详情、100 评论/相关贴 |
| `xhs_lexicon.tsv` | rednote 桌面 `/zh` | 13 | 302 标题/44 屏、20 详情、100 评论；登录弹窗 39 次均点关闭 |

列：`term pinyin weight type source evidence_count`；`#` 开头为说明。

边界：公开页面、未登录、未绕验证；微博/rednote 的登录弹层按用户要求点 X/关闭后继续；贴吧首页安全验证未绕过。原文/用户名未提交。

主 agent 验收：40 条中并入 32 条（微博 12/20、贴吧 7/7、rednote 13/13），明细见 `acceptance.md`。