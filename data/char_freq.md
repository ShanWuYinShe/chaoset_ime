# 单字字频表（data/char_freq.csv / data/char_freq_hanlp.csv）

内置词库的单字词频不再使用 Jun Da 字频（原作者仅允许研究/教学、商业使用需
书面许可）。但单字候选还有一个更重要的统计问题：**一个字在词里常见，不代表
它被单独输入时也常见**。`社/然/工/脑/经/民/党/科/技/政/军/银/司` 这类字在
「社会/自然/工作/电脑/经济/人民/党/科学/技术/政府/军队/银行/公司」里高频，
单独打 `she/gong/nao/jing/min/...` 时却通常不是用户首选。

本表因此分成两个维度：**单字单独使用频率**（standalone）和**成词频率**
（inword），并对成词倾向过强的字降权；不是简单的「词频相加」。

## 文件

| 文件 | 用于 | standalone 源 | 数据许可 |
|---|---|---|---|
| `data/char_freq.csv` | 方案 A（`-freq wf`，默认） | wordfreq 中文单字 zipf | CC BY-SA 4.0 + Unicode License |
| `data/char_freq_hanlp.csv` | 方案 B（`-freq hanlp`） | HanLP 单字词条频次 | Apache-2.0 + Unicode License |

两份表格式相同：`frequency_rank,character`；生成器 `scripts/gen_char_freq.py`。
另有 `data/char_freq_overrides.tsv` 做少量最终校准（见下）。

## 方法

1. **基线**：从 `data/dict_common.tsv` 取单字集合（8,121 字）。
2. **standalone**：
   - 方案 A：wordfreq `zipf_frequency(char, 'zh')`，即该字作为单字 token 的频率；
   - 方案 B：HanLP 词典中单字词条的频次（`len(word)==1`）。
3. **inword**：同一词频源中所有 `len(word)>1` 且含该字的词的频次权重之和。
4. **成词倾向**：`boundness = log10(inword) - standalone`；越接近 0 越偏成词。
5. **得分**：
   ```text
   score = standalone - 2.0 * max(0, boundness + 7.0)
   ```
   对人工确认的强成词字再减 `1.2`：
   `社 然 工 脑 经 民 党 科 技 济 政 军 银 司 业 产`。
6. **兜底**：没有任何单字词频数据的字，用 Unihan `kHanyuPinlu` 的总频次放到表尾；
   不参与高优先排序。
7. **排序**：得分降序，同分按 Unicode 码点升序，得到 1..8121 的 rank。

## 单字候选前后对比（最终表）

```
she:  社 设 射 社 摄 蛇 ...        →  设 射 摄 蛇 折 舍（社退出首页）
gong: 工 公 共 功 供 攻 ...        →  共 供 公 宫 功 攻（工退出首页）
nao:  脑 闹 挠 恼 瑙 ...          →  闹 挠 瑙 淖 脑 恼
jing: 经 睛 精 静 京 惊 ...        →  京 竟 精 境 净 经
zi:   子 自 资 字 ...             →  自 字 子 资 兹 仔
ke:   可 科 刻 客 课 ...          →  可 克 剋 课 客 颗（科退出首页）
min:  民 敏 闽 闵 ...             →  闽 敏 闵 民 旻 泯
guo:  国 过 果 郭 ...             →  国 过 果 郭 锅 裹（「国」由 override 保留）
yi:   一 以 意 已 ...             →  一 以 已 亦 亿 义（「一」由 override 保留）
```

`data/char_freq_overrides.tsv` 只保留 12 个最终校准值：

- `一 92 / 国 62 / 生 58 / 大 68`：这些单字仍常用，避免统计降权过头；
- `了 55 / 长 40 / 还 35 / 话 44 / 很 48 / 呢 30 / 常 45 / 化 46`：修组合、
  纠错、部分输入路径上的量化边界（`tamennlaile`、`chagn`、`hau` 等回归）。

这些 override 是最终 1..99 词频，不改变多字词。新增条目必须附单字候选对比数据。

## 质量检查

固定口径扫描（1132 词 / 5,397 次输入）与改前一致：full 100%/79.06%、
tail1 91.07%/36.52%、tail2 92.53%/32.18%、initials 31.89%/13.34%、
mixed 91.87%/31.80%。单字候选抽查见上；多字词库逐条不变。

## 许可与署名

- **wordfreq**：Robyn Speer / Luminoso，数据 CC BY-SA 4.0；方案 A 表是衍生数据，
  按 CC BY-SA 4.0 分发并署名。见 <https://github.com/rspeer/wordfreq>。
- **HanLP**：Apache-2.0；方案 B 表是衍生数据，按 Apache-2.0 分发并署名。
  见 <https://github.com/hankcs/HanLP>。
- **Unihan**：`© 2026 Unicode®, Inc.`，Unicode License；仅作兜底。
  见 <https://www.unicode.org/license.txt>。
- 完整词库的许可与打包要求见 `data/NOTICE.md`。

## 再生成

需要 Python 3 + `wordfreq`（方案 A）或 HanLP CoreNatureDictionary（方案 B），
以及 Unihan `Unihan_Readings.txt`。本次生成使用 wordfreq 3.1.1、Unicode 18.0.0、
HanLP 1.x CoreNatureDictionary。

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

方案 B 重标定时把 `-charfreq` 换成 `data/char_freq_hanlp.csv`。生成结果逐字节
确定（同一 wordfreq/HanLP/Unihan 版本与同一基线）。
