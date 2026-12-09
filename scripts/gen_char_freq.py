#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成内置词库的单字字频表（data/char_freq*.csv）。

数据维护脚本，不参与运行时/CI 构建。输入：
  - 基线词库 data/dict_common.tsv（只取其中的单字集合，保证覆盖）
  - Unihan_Readings.txt（Unicode License；取 kHanyuPinlu 每个读音的频次）
  - 方案 A 额外需要 Python 包 wordfreq（数据 CC BY-SA 4.0）；
    方案 B 额外需要 HanLP CoreNatureDictionary.txt（Apache-2.0）。

输出 CSV 两列 frequency_rank,character，供 chaoset-dictgen -charfreq / -reweight 使用。
"""

import argparse
import csv
import math
import re
import sys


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
    """返回字 -> kHanyuPinlu 总频次。读音形如 bu(555)/bù(23305)。"""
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
    agg = {}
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
            for ch in word:
                agg[ch] = agg.get(ch, 0) + n
    return agg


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
        for ch in word:
            agg[ch] = agg.get(ch, 0) + weight
    return agg, lambda ch: zipf_frequency(ch, "zh")


def fit_two(xs1, xs2, ys):
    n = len(ys)
    mx1 = sum(xs1) / n
    mx2 = sum(xs2) / n
    my = sum(ys) / n
    s11 = sum((x - mx1) ** 2 for x in xs1)
    s22 = sum((x - mx2) ** 2 for x in xs2)
    s12 = sum((x - mx1) * (y - mx2) for x, y in zip(xs1, xs2))
    s1y = sum((x - mx1) * (y - my) for x, y in zip(xs1, ys))
    s2y = sum((x - mx2) * (y - my) for x, y in zip(xs2, ys))
    det = s11 * s22 - s12 * s12
    if abs(det) < 1e-12:
        raise SystemExit("回归矩阵奇异，无法拟合")
    b1 = (s1y * s22 - s2y * s12) / det
    b2 = (s2y * s11 - s1y * s12) / det
    return my - b1 * mx1 - b2 * mx2, b1, b2


def fit_one(xs, ys):
    n = len(ys)
    mx = sum(xs) / n
    my = sum(ys) / n
    denom = sum((x - mx) ** 2 for x in xs)
    if denom <= 0:
        raise SystemExit("回归自变量无方差，无法拟合")
    b = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / denom
    return my - b * mx, b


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
        pairs = [(zipf(c), math.log(agg.get(c, 0) + 1e-12), math.log(unihan[c]))
                 for c in base if c in unihan and agg.get(c, 0) > 0]
        a, b1, b2 = fit_two([p[0] for p in pairs], [p[1] for p in pairs], [p[2] for p in pairs])

        def score(c):
            if c in unihan:
                return math.log(unihan[c])
            z = zipf(c)
            v = agg.get(c, 0)
            if z <= 0 and v <= 0:
                return -1e18
            return a + b1 * z + b2 * math.log(v + 1e-12)
    else:
        if not args.hanlp:
            raise SystemExit("--predictor hanlp 需要 --hanlp"
                             )
        agg = hanlp_aggregate(args.hanlp)
        pairs = [(math.log(agg[c]), math.log(unihan[c]))
                 for c in base if c in unihan and agg.get(c, 0) > 0]
        a, b = fit_one([p[0] for p in pairs], [p[1] for p in pairs])

        def score(c):
            if c in unihan:
                return math.log(unihan[c])
            v = agg.get(c, 0)
            return -1e18 if v <= 0 else a + b * math.log(v)

    ranked = sorted(base, key=lambda c: (-score(c), ord(c)))
    with open(args.out, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["frequency_rank", "character"])
        for i, ch in enumerate(ranked, 1):
            w.writerow([i, ch])

    covered = sum(1 for c in base if c in unihan)
    print("predictor=%s base=%d unihan=%d predicted=%d fit_n=%d" %
          (args.predictor, len(base), covered, len(base) - covered, len(pairs)),
          file=sys.stderr)
    if args.predictor == "wordfreq":
        print("fit: a=%.6f b_zipf=%.6f b_logagg=%.6f" % (a, b1, b2), file=sys.stderr)
    else:
        print("fit: a=%.6f b_loghanlp=%.6f" % (a, b), file=sys.stderr)
    print("wrote %s (%d rows)" % (args.out, len(ranked)), file=sys.stderr)


if __name__ == "__main__":
    main()