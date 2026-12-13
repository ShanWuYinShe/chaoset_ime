# 来源、许可与边界

本词库使用公开可访问的短词条、公开页面文本统计和项目已有词表；不包含平台原文语料。

## 来源代码

| 代码 | 来源 | 用途 |
|---|---|---|
| `official2025` | [新华网：2025 年度十大网络流行语](http://www.news.cn/book/20251212/83e4aed3aff145959bf5a06243280302/c.html) | 2025 十大网络流行语词条 |
| `official2026` | [央视/光明网：2026 年十大流行语](https://5gai.cctv.com/2026/12/07/ARTImTsGBmXgYMFuKE7Awl9Z261207.shtml)、[上观新闻转载](https://newsghexport.shobserver.cn/html/toutiao/2026/12/09/4108633.html) | 2026 十大流行语词条 |
| `languageweekly2026` | [上观新闻：2026 十大网络流行语](https://www.shobserver.cn/staticsg/res/html/web/newsDetail.html?id=1228244)、[腾讯新闻转载](https://news.qq.com/rain/a/20261210A0BL3B00) | 老己/幸福者退让/纯过日子/不吃压力/奥德赛时期/烧心/夯 |
| `weibo2025` | [36 氪：2025 年度热词公布](https://m.36kr.com/p/3601887445779718) | 微博 2025 热词（赛博/谁懂/活人感等） |
| `weibo2026` | [微博详情页 1](https://weibo.com/2/detail/5360593345448972)、[2](https://weibo.com/2/detail/5361262998849493)、[3](https://weibo.com/2/detail/5364042090414232)、[4](https://weibo.com/2/detail/5374592237703785) | 公开微博正文：画地为牢文学/厉娜体/我画地为牢等；仅分词统计，不复制原文 |
| `tieba2026` | [贴吧话题「原神NB」](https://tieba.baidu.com/hottopic/browse/hottopic?topic_id=28348762&topic_name=2026%E6%96%B0%E6%99%8B%E7%83%82%E6%A2%97%E8%AF%9E%E7%94%9F:%E5%8E%9F%E7%A5%9ENB)、[魔芋爽](https://tieba.baidu.com/p/8811194546)、[F246](https://tieba.baidu.com/p/8804226881)、[谁家好人](https://tieba.baidu.com/p/8729163409) | 公开贴吧话题/帖子正文：烂梗之王/魔芋爽/谁家好人/谐音梗等 |
| `xhs2025` | [千瓜数据：2025 小红书年度新型消费潮「歹物」](https://www.qian-gua.com/Home/ArticleDetail?id=3284) | 小红书消费/生活类词条 |
| `xhs2026` | [千瓜数据：2026 小红书十大热词](https://wap.qian-gua.com/information/detail/3318)、[微博：小红书 2026 年度关键词「手搓」](https://weibo.com/2/detail/5374592237703785) | 抽象力/痛文化/主体性/活人感/反精致/AI 人格等；**不是小红书笔记原文** |
| `weibo_questions` | [微博公开详情页 1](https://m.weibo.cn/detail/5311098773574010)、[2](https://m.weibo.cn/status/5374282160933862)、[3](https://m.weibo.cn/status/5106531638971965) 等 8 个页面 | 微博公开问题取样：8 条短问句，19 条候选词 |
| `tieba_questions` | [贴吧公开帖 1](https://tieba.baidu.com/p/8892001127)、[2](https://tieba.baidu.com/p/9120325326)、[3](https://tieba.baidu.com/p/9453979718) 等 7 个页面 | 贴吧公开问题取样：7 条短问句，25 条候选词 |
| `xhs_questions` | [小红书 explore](https://www.xiaohongshu.com/explore)（登录墙） | 未登录、未读笔记正文；0 条候选 |
| `weibo_access` | [m.weibo.cn](https://m.weibo.cn/)、[detail](https://m.weibo.cn/detail/5311098773574010) 等公开路径 | 微博访问方法研究；预制热搜等 1 条新增 |
| `tieba_access` | [热议榜单](https://tieba.baidu.com/hottopic/browse/topicList?res_type=1)、[百度搜索](https://www.baidu.com/s?wd=site%3Atieba.baidu.com) | 贴吧访问方法研究；老资历/神预言等 2 条新增 |
| `xhs_access` | [小红书 explore](https://www.xiaohongshu.com/explore)（登录墙/标题层） | 小红书标题层方法研究；眼尾 1 条新增；正文未取 |
| `rednote_access` | [rednote 公开站](https://www.rednote.com/) | 小红书公开 feed/笔记/部分评论；从卡片点开，正文/评论路径见 `platform_access.md` |
| `weibo_feed` | [m.weibo.cn 公开 feed](https://m.weibo.cn/) | 微博公开瀑布流：15 条样本、4 条自检词；滚动触发登录即停 |
| `tieba_feed` | [贴吧热议榜](https://tieba.baidu.com/hottopic/browse/topicList?res_type=1) | 贴吧公开话题/单帖：30 条话题、8 个详情、8 条自检词；首页安全验证未绕过 |
| `xhs_feed` | [rednote 公开站](https://www.rednote.com/) | rednote 公开 feed：50 标题/9 详情/64 评论、28 条自检词；评论登录提示即停 |
| `weibo_feed2` | [用户指定微博桌面 URL](https://weibo.com/newlogin?tabtype=weibo&gid=102803&openLoginLayer=0&url=https://weibo.com/) | 桌面二次取样：301 feed/20 详情/100 评论，子代理 20 词 |
| `tieba_feed2` | [贴吧桌面首页](https://tieba.baidu.com/)、[热议榜](https://tieba.baidu.com/hottopic/browse/topicList?res_type=1) | 首页安全验证未绕过；公开榜单/详情 7 词 |
| `xhs_feed2` | [rednote /zh](https://www.rednote.com/zh) | 桌面二次取样：302 标题/20 详情/100 评论，13 词；登录弹窗关闭后继续 |
| `weibo_feed3` | [微博桌面入口](https://weibo.com/newlogin?tabtype=weibo&gid=102803&openLoginLayer=0&url=https://weibo.com/) | 第三轮：150 屏/409 feed/21 详情/198 评论，13 词 |
| `tieba_feed3` | [贴吧桌面首页](https://tieba.baidu.com/)、[热议榜](https://tieba.baidu.com/hottopic/browse/topicList?res_type=1) | 第三轮：198 帖/30 详情/200 评论，45 词；登录框逐帖关闭 |
| `xhs_feed3` | [rednote /zh](https://www.rednote.com/zh) | 第三轮：501 卡片/30 详情/178 评论，113 词 |
| `feed24_weibo` | [微博桌面入口](https://weibo.com/newlogin?tabtype=weibo&gid=102803&openLoginLayer=0&url=https://weibo.com/) | 24h 滚动：23 轮（round1–23）、评论优先，124 词；登录弹窗点 X/Escape 刷新 |
| `feed24_tieba` | [贴吧首页](https://tieba.baidu.com/)、公开吧页 | 24h 滚动：34 轮（round1–34）、楼层优先，53 词；hottopic 枯竭后轮换吧页+pn |
| `feed24_xhs` | [rednote /zh](https://www.rednote.com/zh) | 24h 滚动：65 轮、评论优先，477 词；登录弹窗点关闭/刷新 |
| `feed24_bili` | [B 站](https://www.bilibili.com/) 公开视频评论 | 24h 滚动：4,477 视频/5,917 评论、影子 DOM 评论优先，17 词 |
| `dataset_access` | [mOSCAR](https://hf-mirror.com/datasets/oscar-corpus/mOSCAR)、[ChineseWebText2.0](https://hf-mirror.com/datasets/CASIA-LM/ChineseWebText2.0)、[CMRC2018](https://hf-mirror.com/datasets/hfl/cmrc2018)、[LCCC](https://github.com/thu-coai/CDial-GPT) | 合法公开数据集方法；聚划算 1 条新增 |
| `media2025` | [澎湃：2025 年度流行词探析](https://m.thepaper.cn/newsDetail_forward_32380020) | 从从容容/匆匆忙忙等表达 |
| `tieba2025` | [「何意味」在中文互联网上的流变与解构](https://www.qingshuige.ink/blog/%E4%BD%95%E6%84%8F%E5%91%B3%E5%9C%A8%E4%B8%AD%E6%96%87%E4%BA%92%E8%81%94%E7%BD%91%E4%B8%8A%E7%9A%84%E6%B5%81%E5%8F%98%E4%B8%8E%E8%A7%A3%E6%9E%84/) | 何意味/贴吧抽象文化词条 |
| `model` | 模型整理 | 公开页面/报道之外的中文互联网常用词；需人工复核 |
| `categories/*` | 项目现有 8 类词表 | 保留原拼音/权重，作为基线 |

## 本轮实际访问

| 站点 | 结果 | 处理 |
|---|---|---|
| 微博 | 公开详情页可读正文 | 取公开可见短文本做 jieba 统计；原文不提交 |
| 百度贴吧 | 公开话题/帖子页可读正文；论坛列表触发百度安全验证 | 不绕验证码；只取话题/帖子页 |
| 小红书 | `explore` 要求登录/扫码 | 不登录；改用千瓜报告 + 微博官方关键词报道，标 `xhs2026` 非笔记原文 |

## 访问方法

微博/贴吧/小红书/公开数据集的实测方法与需授权项见 `platform_access.md`；本轮只把公开可读、且不在基础词库/既有候选中的 5 条收录。

## 边界

- 没有批量抓取、没有登录、没有绕验证码/反爬。
- 只把公开页面当前可见文本用于分词统计；不提交原文、不保留账号主页/私信/未公开内容。
- 公开页面可能含第三方账号名；分词统计只保留 token/次数，不保留上下文；词库不收录账号名。
- 本轮新增 `question_terms.tsv`/`question_sources.md`：子代理只取公开问题短句；小红书登录墙未取样，`xhs_questions` 0 条。
- 公开报道/平台报告是二手来源，不能保证覆盖平台全量用法；`model` 词条不是平台语料证据。
- 如果以后接入平台授权 API/用户自己的导出数据，应单独记录许可、时间窗和删除机制。

## 许可

- 词库数据：CC BY-SA 4.0（与项目内置词库一致）。
- 脚本：MIT。
- 外部文章/页面：仅引用链接与短词条；正文版权归原作者/平台，未复制进仓库。
- 现有分类词表的来源与许可见 `data/categories/README.md`、`data/NOTICE.md`。
