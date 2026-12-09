# 单字字频表（data/char_freq.csv / data/char_freq_hanlp.csv）

内置词库的单字词频不再使用 Jun Da 字频（原作者仅允许研究/教学、商业使用需
书面许可）。本目录的两份表是**本项目自建**的替代数据，只覆盖
`data/dict_common.tsv` 里实际存在的 8,121 个单字，保证重标定不会静默保留旧字频。

## 文件

| 文件 | 用于 | 预测源 | 数据许可 |
|---|---|---|---|
| `data/char_freq.csv` | 方案 A（`-freq wf`，默认） | wordfreq 中文词频（CC BY-SA 4.0） | CC BY-SA 4.0 + Unicode License |
| `data/char_freq_hanlp.csv` | 方案 B（`-freq hanlp`） | HanLP CoreNatureDictionary（Apache-2.0） | Apache-2.0 + Unicode License |

两份表格式相同：`frequency_rank,character`，rank 1 最高频；生成器
`scripts/gen_char_freq.py`。另有 `data/char_freq_overrides.tsv` 做少量单字校准：
`了 55`、`长 40`、`还 35`、`话 44`、`很 48`、`呢 30`，用于避免统计值在
组合/纠错/部分输入路径上以单字项压过完整词（详见该文件头）。

## 方法

1. **基线**：从 `data/dict_common.tsv` 取单字集合（8,121 字）。
2. **客观锚点**：Unicode Unihan `kHanyuPinlu`（Unicode License）给出 2,831 个
   字的分读音频次；一个字的总频次 = 各读音频次之和，取对数作为得分。
3. **缺失字的回归预测**：其余 5,290 个字没有 kHanyuPinlu，用可再分发的词频
   源做回归预测（不复制任何受限字表）：
   - 方案 A：`log(kHanyuPinlu) = 7.026728 + 0.426764*zipf + 0.450160*log(聚合词频权重)`；
     `zipf` 是 wordfreq 单字 zipf，聚合权重是 wordfreq 中文词表里含该字的词频
     权重（`10^(zipf-9)`）之和。
   - 方案 B：`log(kHanyuPinlu) = -0.202620 + 0.663889*log(HanLP聚合词频)`；
     聚合方式相同，词频来自 HanLP CoreNatureDictionary。
4. **排序**：按得分降序，得分相同时按 Unicode 码点升序；生成 1..8121 的 rank。
5. **模型校准**：`chaoset-dictgen` 对口语助词（吗/呢/吧/啊/嘛/呀/哦/嗯/咯/呗/喽）
   保留 `oralParticleBoost`；`-reweight` 以字频表为唯一单字来源，不再让
   `dict_extra.tsv`/`dict_hot.tsv` 的单字手工权重覆盖字表（避免「薅」这类热词
   把同音常用字挤出首页）。

这是一套**可复现的统计校准**，不是让模型凭记忆排 8,000 个字：Unihan 提供
真实语料锚点，缺失字用同许可的现代词频源回归补齐；模型负责选源、拟合与
口语助词校准。本次生成使用 wordfreq 3.1.1、Unicode 18.0.0 Unihan、HanLP 1.x
CoreNatureDictionary。

## 许可与署名

- **Unihan**：`© 2026 Unicode®, Inc.`，Unicode License；`kHanyuPinlu` 来自
  Unihan 数据库。见 <https://www.unicode.org/license.txt>。
- **wordfreq**：Robyn Speer / Luminoso，数据 CC BY-SA 4.0；方案 A 表是其衍生
  数据，按 CC BY-SA 4.0 分发并署名。见 <https://github.com/rspeer/wordfreq>。
- **HanLP**：Apache-2.0；方案 B 表是其衍生数据，按 Apache-2.0 分发并署名。
  见 <https://github.com/hankcs/HanLP>。
- 完整词库的许可与打包要求见 `data/NOTICE.md`。

## 再生成

需要 Python 3 + `wordfreq`（方案 A）或 HanLP CoreNatureDictionary（方案 B），
以及 Unihan `Unihan_Readings.txt`：

```sh
# 方案 A（默认）
python3 scripts/gen_char_freq.py \
  --base data/dict_common.tsv \
  --unihan Unihan_Readings.txt \
  --predictor wordfreq \
  --out data/char_freq.csv

# 方案 B
python3 scripts/gen_char_freq.py \
  --base data/dict_common.tsv \
  --unihan Unihan_Readings.txt \
  --predictor hanlp \
  --hanlp CoreNatureDictionary.txt \
  --out data/char_freq_hanlp.csv
```

重标定现有词库（多字词与单字读音比例不变）：

```sh
go run ./cmd/chaoset-dictgen -reweight \
  -base data/dict_common.tsv -charfreq data/char_freq.csv \
  -charfreq-overrides data/char_freq_overrides.tsv \
  -o data/dict_common.tsv
```

方案 B 重标定时把 `-charfreq` 换成 `data/char_freq_hanlp.csv`。生成结果
逐字节确定（同一 wordfreq/HanLP/Unihan 版本与同一基线）。
