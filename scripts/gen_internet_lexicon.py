#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成「中文互联网词库」：合并现有分类词表 + 2025-2026 新增词条，
按单字/词组拆分，补齐拼音，输出可审阅/可导入的 TSV。

输入：
  data/categories/*.tsv          现有 8 类互联网词表（3 列）
  data/internet_lexicon/new_terms.tsv  2025-2026 新增候选（term/weight/source）
可选：
  --corpus <txt>                 用 jieba 分词并输出 seg_stats.tsv（不提交语料原文）

输出：
  data/internet_lexicon/chars.tsv          单字（3 列，项目格式）
  data/internet_lexicon/phrases.tsv        词组（3 列，项目格式）
  data/internet_lexicon/chaoset_internet.tsv  审阅版（词/拼音/权重/类型/来源）
  data/internet_lexicon/stats.md           词条统计
"""
import argparse
import glob
import os
import re
from collections import Counter, defaultdict
from pathlib import Path

try:
    from pypinyin import Style, lazy_pinyin
except ImportError:
    raise SystemExit('需要 pypinyin：pip install pypinyin')

ROOT = Path(__file__).resolve().parents[1]
CATEGORY_DIR = ROOT / 'data' / 'categories'
OUT_DIR = ROOT / 'data' / 'internet_lexicon'
NEW_TERMS = OUT_DIR / 'new_terms.tsv'

# 多音字/口语读法的最终校准；未列出的交给 pypinyin 词组词典。
# 明确粗俗/不适合作为通用 IME 候选的词；过滤不等同于完整内容安全审核。
BLOCKED_TERMS = {'肏', '撕逼'}

PINYIN_OVERRIDES = {
    '夯爆了': 'hang bao le',
    '谁懂': 'shui dong',
    '绷不住了': 'beng bu zhu le',
    '鼠鼠我啊': 'shu shu wo a',
    '小丑竟是我自己': 'xiao chou jing shi wo zi ji',
    '卡皮巴拉': 'ka pi ba la',
    '吉伊卡哇': 'ji yi ka wa',
    '拉布布': 'la bu bu',
    '吧唧': 'ba ji',
    '谷子': 'gu zi',
    '谷美': 'gu mei',
    '痛包': 'tong bao',
    '吃谷': 'chi gu',
    '丁达尔效应': 'ding da er xiao ying',
    '多巴胺': 'duo ba an',
    '美拉德': 'mei la de',
    '薄荷曼波': 'bo he man bo',
    '秋天的第一杯奶茶': 'qiu tian de di yi bei nai cha',
    '配得感': 'pei de gan',
    '乐': 'le',
}


def parse_category(path):
    rows = []
    src = os.path.basename(path)
    with open(path, encoding='utf-8') as f:
        for line in f:
            if line.startswith('#') or not line.strip():
                continue
            parts = line.rstrip('\n').split('\t')
            if len(parts) != 3:
                raise SystemExit(f'{path}: 需要 3 列，得到 {len(parts)}: {line!r}')
            word, pinyin, weight = parts
            if not word or not pinyin or not weight.isdigit():
                raise SystemExit(f'{path}: 非法行: {line!r}')
            rows.append((word, pinyin, int(weight), f'categories/{src}'))
    return rows


def normalize_pinyin(term):
    if term in PINYIN_OVERRIDES:
        return PINYIN_OVERRIDES[term]
    syls = lazy_pinyin(term, style=Style.NORMAL, errors='ignore')
    out = []
    for s in syls:
        s = s.replace('ü', 'v').replace('Ü', 'v').lower()
        if not re.fullmatch(r'[a-z]+', s):
            raise SystemExit(f'{term}: 拼音含非字母 {s!r}')
        out.append(s)
    if len(out) != len(term):
        raise SystemExit(f'{term}: 音节数 {len(out)} != 字数 {len(term)} ({out})')
    return ' '.join(out)


def load_new_terms():
    rows = []
    with open(NEW_TERMS, encoding='utf-8') as f:
        for line in f:
            if line.startswith('#') or not line.strip():
                continue
            parts = line.rstrip('\n').split('\t')
            if len(parts) != 3:
                raise SystemExit(f'{NEW_TERMS}: 需要 term/weight/source 三列: {line!r}')
            term, weight, source = parts
            if not weight.isdigit():
                raise SystemExit(f'{NEW_TERMS}: 非法权重: {line!r}')
            rows.append((term, normalize_pinyin(term), int(weight), source))
    return rows


def merge(existing, incoming):
    """按词合并；已有词保留原拼音，权重取大，来源合并。"""
    merged = {}
    for word, pinyin, weight, source in existing:
        merged[word] = {'pinyin': pinyin, 'weight': weight, 'sources': {source}}
    for word, pinyin, weight, source in incoming:
        item = merged.get(word)
        if item is None:
            merged[word] = {'pinyin': pinyin, 'weight': weight, 'sources': {source}}
            continue
        if item['pinyin'] != pinyin:
            print(f'注意: 已有拼音优先 {word}: {item["pinyin"]} != {pinyin!r}', flush=True)
        item['weight'] = max(item['weight'], weight)
        item['sources'].add(source)
    return merged


def write_three_col(path, rows):
    with open(path, 'w', encoding='utf-8', newline='') as f:
        for word, pinyin, weight in rows:
            f.write(f'{word}\t{pinyin}\t{weight}\n')


def segment_corpus(corpus, out_path):
    try:
        import jieba
    except ImportError:
        raise SystemExit('--corpus 需要 jieba：pip install jieba')
    text = Path(corpus).read_text(encoding='utf-8', errors='ignore')
    tokens = [t.strip() for t in jieba.cut(text) if t.strip()]
    tokens = [t for t in tokens if re.search(r'[\u4e00-\u9fff]', t)]
    counts = Counter(tokens)
    single = sum(v for k, v in counts.items() if len(k) == 1)
    phrase = sum(v for k, v in counts.items() if len(k) > 1)
    with open(out_path, 'w', encoding='utf-8', newline='') as f:
        f.write('token\tchar_len\tcount\n')
        for token, count in counts.most_common():
            f.write(f'{token}\t{len(token)}\t{count}\n')
    return len(tokens), single, phrase, len(counts)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--corpus', help='可选公开文本，跑 jieba 分词统计（不提交原文）')
    args = ap.parse_args()

    existing = []
    for path in sorted(glob.glob(str(CATEGORY_DIR / '*.tsv'))):
        existing.extend(parse_category(path))
    incoming = load_new_terms()
    existing_terms = {row[0] for row in existing}
    new_unique = sum(1 for row in incoming if row[0] not in existing_terms)
    long_new = sum(1 for row in incoming if len(row[0]) > 6 and row[0] not in existing_terms)
    duplicate_new = len(incoming) - new_unique
    merged = merge(existing, incoming)

    chars = []
    phrases = []
    full = []
    long_rows = []
    blocked_count = 0
    for word in sorted(merged, key=lambda w: (-merged[w]['weight'], w)):
        if word in BLOCKED_TERMS:
            blocked_count += 1
            continue
        item = merged[word]
        pinyin = item['pinyin']
        type_ = '单字' if len(word) == 1 else '词组'
        sources = ','.join(sorted(item['sources']))
        if len(word) > 6:
            long_rows.append((word, pinyin, item['weight'], sources))
            continue
        full.append((word, pinyin, item['weight'], type_, sources))
        if len(word) == 1:
            chars.append((word, pinyin, item['weight']))
        else:
            phrases.append((word, pinyin, item['weight']))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    write_three_col(OUT_DIR / 'chars.tsv', chars)
    write_three_col(OUT_DIR / 'phrases.tsv', phrases)
    with open(OUT_DIR / 'long_phrases.tsv', 'w', encoding='utf-8', newline='') as f:
        f.write('# 超过 IME 词条上限（6 字）的完整表达，仅供审阅；不参与 import\n')
        for row in long_rows:
            f.write(f'{row[0]}\t{row[1]}\t{row[2]}\n')
    with open(OUT_DIR / 'chaoset_internet.tsv', 'w', encoding='utf-8', newline='') as f:
        f.write('word\tpinyin\tweight\ttype\tsources\n')
        for row in full:
            f.write('\t'.join(map(str, row)) + '\n')

    seg_note = ''
    if args.corpus:
        seg_path = OUT_DIR / 'seg_stats.tsv'
        n, single, phrase, unique = segment_corpus(args.corpus, seg_path)
        seg_note = f'\n分词语料：{n} token（单字 {single} / 多字 {phrase}，唯一 {unique}），统计见 `seg_stats.tsv`。\n'

    stats = [
        '# 词库统计',
        '',
        f'- 合并后词条：{len(full)}',
        f'- 单字：{len(chars)}',
        f'- 词组：{len(phrases)}',
        f'- 新增候选：{len(incoming)}（其中与现有分类重复 {duplicate_new}，独立新增 {new_unique}）',
        f'- 现有分类：{len(existing)}',
        f'- 长句（>6 字，仅审阅）：{len(long_rows)}',
        f'- 可导入独立新增：{new_unique - long_new}',
        f'- 已过滤明显粗俗词：{blocked_count}',
        '',
        seg_note.strip(),
        '',
        '## 新增候选来源',
        '',
    ]
    source_counts = Counter(row[3] for row in incoming)
    for src, count in sorted(source_counts.items()):
        stats.append(f'- `{src}`：{count}')
    (OUT_DIR / 'stats.md').write_text('\n'.join(stats).strip() + '\n', encoding='utf-8')
    print(f'wrote {len(full)} entries: chars={len(chars)} phrases={len(phrases)}', flush=True)


if __name__ == '__main__':
    main()
