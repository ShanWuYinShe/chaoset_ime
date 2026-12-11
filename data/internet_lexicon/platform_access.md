# 平台公开访问方法（2026-12-10 实测）

本文件记录 4 个子代理对微博/百度贴吧/小红书/公开数据集的合法访问路径实测。
硬边界：只访问公开页面/公开文档；不登录、不扫码、不填验证码、不绕登录墙/安全验证/反爬；不使用他人 cookie/token；不批量抓取；不保存原帖全文/用户名。

## 推荐顺序

1. **微博**：`m.weibo.cn` 访客 feed、移动版 `detail/status` 详情、移动版站内搜索；免登录、稳定度最好。
2. **百度贴吧**：`hottopic/browse/topicList?res_type=1` 热议榜单（30 条标题/简介/讨论量，每小时更新）+ 百度公开搜索结果标题/摘要。帖子正文页在 headless 下会触发安全验证，不绕过。
3. **小红书**：`explore` 与 `explore/<id>` 只能被动读到**标题层**，正文/评论不可读；登录墙存在，不操作。
4. **公开数据集**：`mOSCAR`（CC BY 4.0）、`ChineseWebText2.0`（Apache-2.0）、`CMRC2018`（CC BY-SA 4.0）、`LCCC`（MIT）；经 `hf-mirror.com` 访问，按分片抽样，不整包下载。

## 微博

| 方法 | URL | 结果 | 登录/验证 | 可读内容 |
|---|---|---|---|---|
| 访客 feed | https://m.weibo.cn/ | 可读；经 visitor 自动跳转落地 | 无 | 推荐帖正文、热搜 |
| 移动详情 | https://m.weibo.cn/detail/<id>、https://m.weibo.cn/status/<id> | 可读 | 无 | 正文、转发/评论/赞数、部分评论 |
| 桌面详情 | https://weibo.com/detail/<id>、https://weibo.com/2/detail/<id> | 可读（规范地址跳转） | 无 | 正文、时间/来源 |
| 移动搜索 | https://m.weibo.cn/search?containerid=100103type%3D1%26q%3D<词> | 可读 | 无 | 结果帖/热搜/话题 |
| 桌面搜索 | https://weibo.com/search/weibo?q=<词> | 需登录，已停止 | 登录 | 未取 |
| 官方 API/RSSHub | open.weibo.com / rsshub.app | 文档可读，调用需应用/OAuth 或实例 cookie | 需用户授权 | 未执行 |
| Wayback/Common Crawl | archive.org / index.commoncrawl.org | 本机不可达或 No Captures | 无 | 不可靠 |

## 百度贴吧

| 方法 | URL | 结果 | 登录/验证 | 可读内容 |
|---|---|---|---|---|
| 热议榜单 | https://tieba.baidu.com/hottopic/browse/topicList?res_type=1 | 可读 30 条 | 无 | 话题标题/简介/讨论量 |
| 百度公开搜索 | https://www.baidu.com/s?wd=site%3Atieba.baidu.com%20<词> | 可读 | 无 | 结果标题/摘要片段 |
| 帖子页 | https://tieba.baidu.com/p/<id> | headless 触发安全验证，已停止 | 验证 | 未取 |
| 移动帖子页 | https://m.tieba.baidu.com/p/<id> | 本机 chrome-error | 未到达 | 无 |
| 站内搜索 | https://tieba.baidu.com/f/search/res_pc?kw=<词> | 打开失败 | 未到达 | 无 |
| RSSHub | rsshub.app/baidu/tieba/... | 超时；路由需 BAIDU_COOKIE | 需用户授权 | 未执行 |
| Wayback/Common Crawl | archive.org / index.commoncrawl.org | 超时/无收录/504 | 无 | 不可靠 |

## 小红书

| 方法 | URL | 结果 | 登录/验证 | 可读内容 |
|---|---|---|---|---|
| 探索页 | https://www.xiaohongshu.com/explore | 可读标题层，登录遮罩并存 | 登录墙（未操作） | 推荐流标题、频道 |
| rednote 公开站 | https://www.rednote.com/ | feed 可滚动；从卡片点开笔记可读标题/标签/正文/部分评论 | 登录提示（全部评论需登录） | 标题/正文/可见评论 |
| 单篇笔记 | https://www.xiaohongshu.com/explore/<id> | 可读标题层/相关推荐标题；正文未确认 | 登录墙（未操作） | 标题层 |
| discovery/item | https://www.xiaohongshu.com/discovery/item/<id> | 无 token 落「页面不见了」 | 需官方分享 token | 无 |
| 站内搜索 | https://www.xiaohongshu.com/search_result?keyword=<词> | 结果区为空 | 需登录 | 仅关键词回显 |
| 移动域 | https://m.xiaohongshu.com/ | 重定向 explore | 同 explore | 标题层 |
| 搜索引擎 | Bing/web_search `site:xiaohongshu.com` | 无小红书条目 | 无 | 不可依赖 |
| 官方开放平台 | https://open.xiaohongshu.com/ | 文档可读；调用需资质/OAuth | 需用户授权 | 接口文档 |
| 第三方 API | DataXAPI/Apify 文档 | 需 Key/付费 | 需用户授权 | 文档 |

**结论**：小红书主站无登录只能拿到标题层；但公开站 `rednote.com` 的 feed 可从卡片点开笔记，读到标题/标签/正文/部分评论（全部评论仍提示登录）。直接拼 `discovery/item/<id>` 可能提示「笔记暂时无法浏览」，**必须从首页卡片点击**保留站点自动状态；不要伪造 token。

> 实测（2026-12-10）：用户提示 `https://www.rednote.com/` 可直接访问；代理已验证 feed + 卡片点击 + 部分评论可读，并把该路径补入上表。

## 公开数据集

| 数据集 | 许可 | 入口 | 用途/限制 |
|---|---|---|---|
| mOSCAR（zho_Hans/zho_Hant） | CC BY 4.0 | https://hf-mirror.com/datasets/oscar-corpus/mOSCAR | Common Crawl 派生网页文本；按 parquet 分片抽样，去人名/链接 |
| ChineseWebText 2.0 | Apache-2.0 | https://hf-mirror.com/datasets/CASIA-LM/ChineseWebText2.0 | 大规模中文网页文本；按分片抽样，自筛简体 |
| CMRC2018 | CC BY-SA 4.0 | https://hf-mirror.com/datasets/hfl/cmrc2018 | 百科段落问答；问句句式/百科词 |
| LCCC | MIT | https://github.com/thu-coai/CDial-GPT 、https://hf-mirror.com/datasets/thu-coai/lccc | 微博/贴吧/豆瓣融合对话；短轮次口语短语 |

避坑：`CC-100`/`CLUE` 许可 unknown；BelleGroup GPL-3.0；firefly 无许可；Kaggle 下载需账号；BCC 检索触发图片验证码；微博开放平台需开发者认证/商业 API 付费。以上只记录，未执行。

## 采样与合规

- 单次少量、低频、顺序访问；不并发爬取、不翻页批量抓取。
- 只取公开可见的短文本/标题/摘要；不保存原帖全文、用户名、私信、个人主页。
- 需要登录/验证码/付费/资质的路径：记录方法，等用户明确授权后由用户手动登录/申请；代理不代输账号、不绕验证。
- 词条只保留 2-6 字中文组合；权重为策展值，不代表平台频率；入内置词库前仍需人工审阅。

## 指定桌面入口二次实测（2026-12-11）

- 微博：用户给定 `https://weibo.com/newlogin?tabtype=weibo&gid=102803&openLoginLayer=0&url=https://weibo.com/`，桌面 headless 可读；滚动 49 屏/301 条、20 详情、100 评论；本轮未出现登录弹层（只有顶栏登录按钮）。
- rednote：用户给定 `https://www.rednote.com/zh`，桌面 headless 可读；44 屏/302 标题、20 详情、100 评论；扫码登录弹窗出现 39 次，均点「关闭」后继续，未登录。
- 贴吧：`https://tieba.baidu.com/` 在 headless 仍出现「百度安全验证」滑块页，未绕过；回退公开热议榜/帖子页取样 60 条、20 详情、100 评论。
- 说明：同一 URL 在普通用户浏览器与 headless/自动化环境可能表现不同；以上是本轮 agent-browser 实测，不否定用户正常浏览体验。

## 第三轮增量取样（2026-12-11）

- 微博：150 屏/409 条 feed、21 详情、198 评论；登录弹层 0 次；13 个新词。
- 贴吧：92 滚/24 次更多、198 公开帖、30 详情/450 楼、200 评论；登录框 30/30 逐帖点关闭；45 个新词。
- rednote `/zh`：89 屏/501 卡片、30 详情、178 评论；登录弹窗 0 次；113 个新词。
- 每步 1.5-2s，无并发标签；仍为有界公开取样（约 500 条/站），不是 2G 全量。
