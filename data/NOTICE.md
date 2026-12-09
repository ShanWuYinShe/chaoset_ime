# 内置词库数据许可与署名（data/dict_common.tsv）

本项目**源代码**（含 `cmd/chaoset-dictgen` 等）以 **MIT** 许可发布，见仓库根 `LICENSE`。

由 `cmd/chaoset-dictgen` 生成的**内置词库** `data/dict_common.tsv` 是数据文件：
当前默认方案（`-freq wf`）下的词库数据按 **CC BY-SA 4.0** 分发，须保留以下署名；
修改后重新分发时，数据部分须继续以 CC BY-SA 4.0 提供。

## 数据来源与许可

| 来源 | 用途 | 许可 | 署名/说明 |
|---|---|---|---|
| wordfreq（Robyn Speer / Luminoso）<https://github.com/rspeer/wordfreq> | 词频（方案 A 主源） | 代码 Apache-2.0；**数据 CC BY-SA 4.0** | 署名 wordfreq / Luminoso |
| wordfreq 的语料来源（FrequencyWords / OpenSubtitles 等公开字幕/文本语料） | wordfreq 中文词频的底层语料 | 内容 CC BY-SA 4.0 | 随 wordfreq 一并署名 |
| THUOCL（清华大学自然语言处理与社会人文计算实验室）<https://github.com/THUNLP/THUOCL> | 领域词频兜底 | MIT | 署名 THUNLP |
| phrase-pinyin-data <https://github.com/mozillazg/phrase-pinyin-data> | 词语拼音 | MIT | 上游由汉典 zdic、CC-CEDICT（CC BY-SA 4.0）等合并，再分发保留说明 |
| pinyin-data <https://github.com/mozillazg/pinyin-data> | 单字读音 | MIT | 上游主要来自 Unicode Unihan（Unicode License） |
| 通用规范汉字表 | 单字字表（8105） | 国家标准文本 | — |
| HSK 3.0 词表 <https://github.com/elkmovie/hsk30> | 常用词门槛 | MIT | Pleco Inc. |
| 《现代汉语常用词表》 | 常用词门槛 | 正式发布前需确认授权来源 | 本仓库不内置原始数据文件 |
| HanLP <https://github.com/hankcs/HanLP> | 方案 B 词频 / 高频词校验 / 补拼音 | Apache-2.0 | 产品说明保留 HanLP 链接与协议 |
| Unihan `kHanyuPinlu`（Unicode 18.0.0）<https://www.unicode.org/reports/tr38/> | 无单字词频数据时的兜底 | Unicode License | © 2026 Unicode®, Inc.；见 <https://www.unicode.org/license.txt> |
| 本项目自建字频表 `data/char_freq.csv` | 方案 A 单字单独使用频率（成词降权） | **CC BY-SA 4.0**（wordfreq 衍生）+ Unicode License | 生成方法、成词降权参数与再生成命令见 `data/char_freq.md` |
| 本项目自建字频表 `data/char_freq_hanlp.csv` | 方案 B 单字单独使用频率（成词降权） | Apache-2.0（HanLP 衍生）+ Unicode License | 生成方法、成词降权参数与再生成命令见 `data/char_freq.md` |

## 方案 B（`-freq hanlp`）

词库数据来源为 HanLP CoreNatureDictionary（Apache-2.0）+ THUOCL（MIT）+ Unihan
（Unicode License）+ 自建字频表 `data/char_freq_hanlp.csv`；不包含 wordfreq 数据，
也不包含 Jun Da 字频。

## 许可正文与发行包

- 源代码 MIT：仓库根 `LICENSE`；
- 词库数据 CC BY-SA 4.0（方案 A）：`data/licenses/CC-BY-SA-4.0.txt`；
- Unihan / Unicode License：`data/licenses/UNICODE.txt`；
- 方案 B 的 HanLP 衍生数据 Apache-2.0：`data/licenses/APACHE-2.0.txt`。

三端发行包必须同时携带本 `NOTICE.md` 与上述许可正文；macOS 放在
`ChaosetIME.app/Contents/Resources/`，Windows 放在安装目录，Linux 放在
`/usr/share/chaoset/`（tar/install.sh）或 `/usr/share/doc/chaoset-ime/`（deb）/
`/usr/share/licenses/chaoset-ime/`（Arch）。修改打包脚本后由 `make check-uiparity`
的「打包安装」组机器校验。

## 说明

- 上游原始数据文件不随仓库分发，生成时按 README「内置词库与再生成」自行下载；
- 自建字频表的来源、拟合参数、许可与再生成命令见 `data/char_freq.md`；
- 词库文件头注释同步记录了来源、许可与再生成命令，以生成产物为准。

