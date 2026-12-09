#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成内置词库的单字字频表（data/char_freq*.csv）。

关键点：单字候选要的是「这个字被单独使用」的频率，而不是「这个字出现在多少
词里」的频率。`社/然/工/脑/经/民/党/科/技/政/军/银/司` 这类字在词里极常见，
单独输入时却很低频；只用词频聚合会把它们顶到同音字前面。

算法：
  standalone = 单字 token 频率（A: wordfreq zipf；B: HanLP 单字词条频次）
  inword     = 含该字的词频权重之和（排除单字词条）
  boundness  = log10(inword) - standalone
  score      = standalone - 2.0 * max(0, boundness + 7.0) - bound_penalty
  bound_penalty 只对人工确认的强成词字施加；Unihan 只做无 wordfreq 数据的兜底。

输入：基线词库、Unihan_Readings.txt；方案 A 需 wordfreq 包，方案 B 需
HanLP CoreNatureDictionary.txt。输出 CSV 两列 frequency_rank,character。
"""

import argparse
import csv
import math
import re
import sys

# 人工确认的强成词字：它们在词里高频，但单独输入时通常不是用户首选。
# 只做温和降权（1.2 个 zipf 点），不删除；新增条目需附带单字候选对比数据。
BOUND_CHARS = frozenset("社然工脑经民党科技济政军银司业产")
BOUND_THRESHOLD = -7.0
BOUND_PENALTY = 2.0
BOUND_CHAR_PENALTY = 1.2


def read_base_chars(path):
    chars = set()
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            parts = line.rstrip("\n").split("\t")
            if len(parts) >= 3 and len(parts[0]) == 1:
                chars.add(parts[0])
    if not chars:
        raise SystemExit("基线词库没有单字: " + path)
    return chars


def read_unihan(path):
    """返回字 -> kHanyuPinlu 总频次（仅无 wordfreq 数据时兜底）。"""
    freq = {}
    pat = re.compile(r"[A-Za-züÜāáǎàēéěèīíǐìōóǒòūúǔùǖǘǚǜêḿm̀ńňǹ]+\((\d+)\)")
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or "kHanyuPinlu" not in line:
                continue
            parts = line.rstrip("\n").split("\t")
            if len(parts) < 3:
                continue
            ch = chr(int(parts[0][2:], 16))
            total = sum(int(n) for n in pat.findall(parts[2]))
            if total:
                freq[ch] = total
    if not freq:
        raise SystemExit("Unihan 没有解析到 kHanyuPinlu: " + path)
    return freq


def hanlp_aggregate(path):
    """返回 (单字词条频次, 含字多字词频次)。"""
    single, inword = {}, {}
    with open(path, encoding="utf-8", errors="ignore") as f:
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if len(parts) < 3:
                continue
            word, freq = parts[0], parts[2]
            if not word or not all("\u4e00" <= c <= "\u9fff" for c in word):
                continue
            try:
                n = int(freq)
            except ValueError:
                continue
            if len(word) == 1:
                ch = word
                single[ch] = single.get(ch, 0) + n
            else:
                for ch in word:
                    inword[ch] = inword.get(ch, 0) + n
    return single, inword


def wordfreq_aggregate():
    try:
        from wordfreq import top_n_list, zipf_frequency
    except ImportError:
        raise SystemExit("需要先安装 Python 包 wordfreq（方案 A 的数据源）")
    words = top_n_list("zh", 1_000_000)
    agg = {}
    for word in words:
        if not word or len(word) > 10:
            continue
        if not all("\u4e00" <= c <= "\u9fff" for c in word):
            continue
        z = zipf_frequency(word, "zh")
        if z <= 0:
            continue
        weight = 10 ** (z - 9.0)
        # 单字词条不计入 inword；它属于 standalone 维度。
        if len(word) == 1:
            continue
        for ch in word:
            agg[ch] = agg.get(ch, 0) + weight
    return agg, lambda ch: zipf_frequency(ch, "zh")


def wordfreq_score(ch, agg, zipf, unihan):
    z = zipf(ch)
    inword = agg.get(ch, 0)
    if z <= 0:
        if inword > 0:
            return -9.0 + 0.001 * math.log10(inword + 1)
        if ch in unihan:
            return -10.0 + 0.01 * math.log10(unihan[ch] + 1)
        return -1e18
    score = z
    if inword > 0:
        boundness = math.log10(inword) - z
        score -= BOUND_PENALTY * max(0.0, boundness - BOUND_THRESHOLD)
    if ch in BOUND_CHARS:
        score -= BOUND_CHAR_PENALTY
    return score


def hanlp_score(ch, single, inword):
    inword_n = inword.get(ch, 0)
    z = math.log10(single.get(ch, 0) + 1.0)
    if z <= 0 and inword_n <= 0:
        return -1e18
    if z <= 0:
        return -9.0 + 0.001 * math.log10(inword_n + 1)
    score = z
    if inword_n > 0:
        boundness = math.log10(inword_n) - z
        score -= BOUND_PENALTY * max(0.0, boundness - 3.0)
    if ch in BOUND_CHARS:
        score -= BOUND_CHAR_PENALTY
    return score


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default="data/dict_common.tsv")
    ap.add_argument("--unihan", required=True, help="Unihan_Readings.txt 路径")
    ap.add_argument("--predictor", choices=["wordfreq", "hanlp"], required=True)
    ap.add_argument("--hanlp", help="HanLP CoreNatureDictionary.txt（predictor=hanlp 必填）")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()

    base = read_base_chars(args.base)
    unihan = read_unihan(args.unihan)

    if args.predictor == "wordfreq":
        agg, zipf = wordfreq_aggregate()
        score = lambda ch: wordfreq_score(ch, agg, zipf, unihan)
    else:
        if not args.hanlp:
            raise SystemExit("--predictor hanlp 需要 --hanlp")
        single, inword = hanlp_aggregate(args.hanlp)
        score = lambda ch: hanlp_score(ch, single, inword)

    ranked = sorted(base, key=lambda c: (-score(c), ord(c)))
    with open(args.out, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["frequency_rank", "character"])
        for i, ch in enumerate(ranked, 1):
            w.writerow([i, ch])

    print("predictor=%s base=%d unihan=%d bound_chars=%d" %
          (args.predictor, len(base), sum(1 for c in base if c in unihan),
           len(base & BOUND_CHARS)), file=sys.stderr)
    print("params: threshold=%.1f penalty=%.1f bound_penalty=%.1f" %
          (BOUND_THRESHOLD, BOUND_PENALTY, BOUND_CHAR_PENALTY), file=sys.stderr)
    print("wrote %s (%d rows)" % (args.out, len(ranked)), file=sys.stderr)


if __name__ == "__main__":
    main()
