//! 用户自学习词典、动态调频、上下文 Bigram 共现与词组进化。

use std::collections::HashMap;
use std::fs::{self, File, OpenOptions};
use std::io::{self, BufWriter, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{RwLock, RwLockReadGuard, RwLockWriteGuard};
use std::time::{SystemTime, UNIX_EPOCH};

use crate::{SearchBudget, MAX_SEARCH_STEPS};

mod index;

const USER_BOOST_PER_COUNT: f64 = 500.0;
const BIGRAM_BONUS_PER_COUNT: f64 = 250.0;
const BIGRAM_MAX_COUNT: i32 = 2;

fn current_timestamp() -> i64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0)
}

fn decay(last_used: i64, now: i64) -> f64 {
    let diff_secs = now.saturating_sub(last_used);
    let days = diff_secs as f64 / 86400.0;
    if days < 1.0 {
        1.0
    } else if days < 7.0 {
        0.6
    } else if days < 30.0 {
        0.3
    } else {
        0.1
    }
}

/// Unix 秒 → UTC RFC3339（2026-09-24T12:00:00Z）。
///
/// 学习数据导出的时间列统一用 UTC（README：全量导出「按次数降序、UTC 时间，
/// 输出稳定可 diff」）。不引入 chrono/time 依赖，用 Howard Hinnant 的
/// civil_from_days 算法从 epoch 天数换算公历，负时间戳同样可表示。
pub fn format_rfc3339_utc(unix: i64) -> String {
    let (year, month, day, hour, minute, second) = utc_fields(unix);
    format!(
        "{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z",
        year, month, day, hour, minute, second
    )
}

/// Unix 秒 → UTC 文件名时间戳（YYYYMMDD-HHMMSS，损坏备份后缀用）。
fn format_stamp_utc(unix: i64) -> String {
    let (year, month, day, hour, minute, second) = utc_fields(unix);
    format!(
        "{:04}{:02}{:02}-{:02}{:02}{:02}",
        year, month, day, hour, minute, second
    )
}

fn utc_fields(unix: i64) -> (i64, u32, u32, u32, u32, u32) {
    let days = unix.div_euclid(86400);
    let secs_of_day = unix.rem_euclid(86400) as u32;
    let (year, month, day) = civil_from_days(days);
    (
        year,
        month,
        day,
        secs_of_day / 3600,
        (secs_of_day % 3600) / 60,
        secs_of_day % 60,
    )
}

/// Howard Hinnant 的 civil_from_days（proleptic Gregorian，1970-01-01 起）。
fn civil_from_days(days: i64) -> (i64, u32, u32) {
    let z = days + 719_468;
    let era = (if z >= 0 { z } else { z - 146_096 }) / 146_097;
    let doe = (z - era * 146_097) as u64; // [0, 146096]
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365; // [0, 399]
    let year = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100); // [0, 365]
    let mp = (5 * doy + 2) / 153; // [0, 11]
    let day = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let month = (if mp < 10 { mp + 3 } else { mp - 9 }) as u32;
    (if month <= 2 { year + 1 } else { year }, month, day)
}

/// 损坏用户词典的备份路径：<path>.corrupt-<UTC 时间戳>。带秒级时间戳，
/// 既避免覆盖现场，也便于按时间定位；同一秒内重复恢复会改名失败并降级为空词典。
fn corrupt_backup_path(path: &Path) -> PathBuf {
    let mut name = path.as_os_str().to_os_string();
    name.push(format!(
        ".corrupt-{}",
        format_stamp_utc(current_timestamp())
    ));
    PathBuf::from(name)
}

/// 解析用户词典 JSON；兼容旧格式，返回（数据, 是否发生迁移）。
///
/// 新格式（Rust canonical）：words/phrases/bigrams 三张表，words 以词为键、
/// 音节与整句分段在记录里。旧格式有两种，都迁移到 canonical：
///   1. 阶段 0 扁平格式：顶层就是「词\0音节」→ 记录；
///   2. Go daemon 的新格式：words/phrases 键是「词\0音节」、bigrams 键是
///      「前词\0后词」。
fn decode_user_file(data: &[u8]) -> Result<(UserFile, bool), String> {
    let value: serde_json::Value =
        serde_json::from_slice(data).map_err(|e| format!("JSON 解析失败: {e}"))?;
    let obj = value
        .as_object()
        .ok_or_else(|| "用户词典顶层不是 JSON 对象".to_string())?;
    if obj.contains_key("words") || obj.contains_key("phrases") || obj.contains_key("bigrams") {
        let mut file: UserFile =
            serde_json::from_value(value).map_err(|e| format!("格式不匹配: {e}"))?;
        let migrated = migrate_canonical_keys(&mut file);
        Ok((file, migrated))
    } else {
        let legacy: HashMap<String, UserRecord> =
            serde_json::from_value(value).map_err(|e| format!("格式不匹配: {e}"))?;
        let mut file = UserFile::default();
        for (key, mut rec) in legacy {
            let (word, sylls) = split_flat_key(&key);
            if word.is_empty() {
                continue;
            }
            if rec.sylls.is_empty() {
                rec.sylls = sylls;
            }
            merge_word_record(&mut file.words, word, rec);
        }
        Ok((file, true))
    }
}

/// 把「键=词\0空格音节」拆成（词, 空格分隔音节串）；无分隔符时整键为词。
fn split_flat_key(key: &str) -> (String, String) {
    match key.split_once('\u{0}') {
        Some((word, joined)) => (
            word.trim().to_string(),
            joined.split_whitespace().collect::<Vec<_>>().join(" "),
        ),
        None => (key.trim().to_string(), String::new()),
    }
}

/// 合并同词记录：旧格式同一词可能有多读音/多条记录，次数相加、最近使用取较新、
/// 保留非空的音节与分段——迁移不能把学习数据整条丢掉。
fn merge_word_record(map: &mut HashMap<String, UserRecord>, word: String, incoming: UserRecord) {
    match map.get_mut(&word) {
        Some(existing) => {
            existing.count = existing.count.saturating_add(incoming.count);
            if incoming.last_used > existing.last_used {
                existing.last_used = incoming.last_used;
            }
            if existing.sylls.is_empty() {
                existing.sylls = incoming.sylls;
            }
            if existing.segs.is_empty() {
                existing.segs = incoming.segs;
            }
        }
        None => {
            map.insert(word, incoming);
        }
    }
}

fn merge_phrase_record(map: &mut HashMap<String, PhraseRecord>, incoming: PhraseRecord) {
    let word = incoming.word.clone();
    match map.get_mut(&word) {
        Some(existing) => {
            existing.count = existing.count.saturating_add(incoming.count);
            if incoming.last_used > existing.last_used {
                existing.last_used = incoming.last_used;
            }
            if existing.sylls.is_empty() {
                existing.sylls = incoming.sylls;
            }
            if existing.segs.is_empty() {
                existing.segs = incoming.segs;
            }
        }
        None => {
            map.insert(word, incoming);
        }
    }
}

/// canonical 文件里也可能残留 Go daemon 写下的「词\0音节」键：逐表把键迁到
/// Rust canonical（words/phrases 以词为键、bigrams 以「前词->后词」为键）。
/// 返回是否改写过键（写过就要落盘升级）。
fn migrate_canonical_keys(file: &mut UserFile) -> bool {
    let mut migrated = false;

    let old_words = std::mem::take(&mut file.words);
    let mut words = HashMap::with_capacity(old_words.len());
    for (key, rec) in old_words {
        if key.contains('\u{0}') {
            migrated = true;
            let (word, sylls) = split_flat_key(&key);
            if word.is_empty() {
                continue;
            }
            let mut rec = rec;
            if rec.sylls.is_empty() {
                rec.sylls = sylls;
            }
            merge_word_record(&mut words, word, rec);
        } else {
            words.insert(key, rec);
        }
    }
    file.words = words;

    let old_phrases = std::mem::take(&mut file.phrases);
    let mut phrases = HashMap::with_capacity(old_phrases.len());
    for (key, mut rec) in old_phrases {
        if key.contains('\u{0}') {
            migrated = true;
            let (word, sylls) = split_flat_key(&key);
            if rec.word.is_empty() {
                rec.word = word;
            }
            if rec.sylls.is_empty() {
                rec.sylls = sylls;
            }
        }
        if rec.word.is_empty() {
            continue;
        }
        merge_phrase_record(&mut phrases, rec);
    }
    file.phrases = phrases;

    let old_bigrams = std::mem::take(&mut file.bigrams);
    let mut bigrams: HashMap<String, UserRecord> = HashMap::with_capacity(old_bigrams.len());
    for (key, rec) in old_bigrams {
        let key = match key.split_once('\u{0}') {
            Some((prev, next)) => {
                migrated = true;
                format!("{}->{}", prev, next)
            }
            None => key,
        };
        match bigrams.get_mut(&key) {
            Some(existing) => {
                existing.count = existing.count.saturating_add(rec.count);
                existing.last_used = existing.last_used.max(rec.last_used);
            }
            None => {
                bigrams.insert(key, rec);
            }
        }
    }
    file.bigrams = bigrams;

    migrated
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize, Default)]
pub struct UserRecord {
    pub count: i32,
    pub last_used: i64,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub segs: Vec<String>,
    /// 音节串（空格分隔）：联想按字前缀剥前缀时需要知道词条的音节切分。
    #[serde(default, skip_serializing_if = "String::is_empty")]
    pub sylls: String,
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize, Default)]
pub struct PhraseRecord {
    pub word: String,
    pub sylls: String,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub segs: Vec<String>,
    pub count: i32,
    pub last_used: i64,
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize, Default)]
struct UserFile {
    #[serde(default)]
    pub words: HashMap<String, UserRecord>,
    #[serde(default)]
    pub phrases: HashMap<String, PhraseRecord>,
    #[serde(default)]
    pub bigrams: HashMap<String, UserRecord>,
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize, Default)]
pub struct UserStats {
    pub words: usize,
    pub phrases: usize,
    pub bigrams: usize,
}

/// 字前缀查询命中（联想续接用）：Go 的 *Entry + Segs 口径。
/// 词条音节串解析：用户记录可能来自 Go（空格分隔）或 Rust 学习路径
/// （' 连接），两种都按统一口径切开，联想剥前缀才能按音节数对齐。
fn split_sylls(s: &str) -> Vec<String> {
    s.split(|c: char| c == '\'' || c.is_whitespace())
        .filter(|x| !x.is_empty())
        .map(String::from)
        .collect()
}

/// 音节串导出成统一空格分隔（daemon 学习路径可能存 ' 连接；导出与再导入
/// 都按空格口径，chaoset-import 也能直接吃）。
fn format_sylls(s: &str) -> String {
    split_sylls(s).join(" ")
}

pub struct WordPrefixHit {
    pub word: String,
    pub syllables: Vec<String>,
    pub freq: i32,
    pub segs: Vec<String>,
}

impl WordPrefixHit {
    /// 与 Go 同序：调频分降序 → 词字典序 → 音节串（多读音同词时确定性）。
    fn sort(v: &mut [WordPrefixHit]) {
        v.sort_by(|a, b| {
            b.freq
                .cmp(&a.freq)
                .then(a.word.cmp(&b.word))
                .then(a.syllables.join("'").cmp(&b.syllables.join("'")))
        });
    }
}

struct UserState {
    file: UserFile,
    index: index::UserIndex,
}

pub(crate) struct UserQueryCtx<'a> {
    guard: RwLockReadGuard<'a, UserState>,
    now: i64,
}

impl<'a> UserQueryCtx<'a> {
    pub(crate) fn score_with_buf(
        &self,
        word: &str,
        prev_word: Option<&str>,
        bigram_buf: &mut String,
    ) -> (u32, bool) {
        let data = &self.guard.file;
        let now = self.now;
        let mut total_bonus = 0.0;
        let mut from_user = false;

        // 1. 静态词调频 / 用户词
        if let Some(rec) = data.words.get(word) {
            let factor = decay(rec.last_used, now);
            total_bonus += (rec.count as f64) * USER_BOOST_PER_COUNT * factor;
            from_user = true;
        }

        // 3. 上下文 Bigram 共现加分
        if !data.bigrams.is_empty() {
            if let Some(prev) = prev_word {
                bigram_buf.clear();
                bigram_buf.push_str(prev);
                bigram_buf.push_str("->");
                bigram_buf.push_str(word);
                if let Some(rec) = data.bigrams.get(bigram_buf.as_str()) {
                    let factor = decay(rec.last_used, now);
                    let capped_count = rec.count.min(BIGRAM_MAX_COUNT);
                    total_bonus += (capped_count as f64) * BIGRAM_BONUS_PER_COUNT * factor;
                    from_user = true;
                }
            }
        }

        (total_bonus.round() as u32, from_user)
    }

    pub(crate) fn query_joined_pinyin(&self, input: &str, max_results: usize) -> Vec<WordPrefixHit> {
        let mut budget = SearchBudget::new(MAX_SEARCH_STEPS);
        self.query_joined_pinyin_budgeted(input, max_results, &mut budget)
    }

    pub(crate) fn query_joined_pinyin_budgeted(
        &self,
        input: &str,
        max_results: usize,
        budget: &mut SearchBudget,
    ) -> Vec<WordPrefixHit> {
        index::query_joined_pinyin(
            &self.guard.index,
            &self.guard.file,
            input,
            max_results,
            self.now,
            budget,
        )
    }

    pub(crate) fn query_tokens_exact(
        &self,
        tokens: &[(&str, bool)],
        max_results: usize,
    ) -> Vec<TokenHit> {
        let mut budget = SearchBudget::new(MAX_SEARCH_STEPS);
        self.query_tokens_exact_budgeted(tokens, max_results, &mut budget)
    }

    pub(crate) fn query_tokens_exact_budgeted(
        &self,
        tokens: &[(&str, bool)],
        max_results: usize,
        budget: &mut SearchBudget,
    ) -> Vec<TokenHit> {
        index::query_tokens_exact(
            &self.guard.index,
            &self.guard.file,
            tokens,
            max_results,
            self.now,
            budget,
        )
    }

    pub(crate) fn query_tokens(
        &self,
        tokens: &[(&str, bool)],
        max_results: usize,
    ) -> (Vec<TokenHit>, Vec<TokenHit>) {
        let mut budget = SearchBudget::new(MAX_SEARCH_STEPS);
        self.query_tokens_budgeted(tokens, max_results, &mut budget)
    }

    pub(crate) fn query_tokens_budgeted(
        &self,
        tokens: &[(&str, bool)],
        max_results: usize,
        budget: &mut SearchBudget,
    ) -> (Vec<TokenHit>, Vec<TokenHit>) {
        index::query_tokens(
            &self.guard.index,
            &self.guard.file,
            tokens,
            max_results,
            self.now,
            budget,
        )
    }

    pub(crate) fn query_continuation(
        &self,
        tokens: &[(&str, bool)],
        frag: &str,
        max_results: usize,
    ) -> Vec<(TokenHit, String)> {
        let mut budget = SearchBudget::new(MAX_SEARCH_STEPS);
        self.query_continuation_budgeted(tokens, frag, max_results, &mut budget)
    }

    pub(crate) fn query_continuation_budgeted(
        &self,
        tokens: &[(&str, bool)],
        frag: &str,
        max_results: usize,
        budget: &mut SearchBudget,
    ) -> Vec<(TokenHit, String)> {
        index::query_continuation(
            &self.guard.index,
            &self.guard.file,
            tokens,
            frag,
            max_results,
            self.now,
            budget,
        )
    }
}

pub struct UserDict {
    path: Option<PathBuf>,
    data: RwLock<UserState>,
    /// 尚未落盘的修改次数（0 = 干净）。bump/delete/clear/迁移各 +1，落盘成功后只
    /// 结算快照时已计的那些——写入期间发生的学习仍保持脏，留给下一次刷盘。
    dirty: AtomicU64,
}

impl UserDict {
    /// 用户词典文件路径（None = 内存态，不落盘）。
    pub fn path(&self) -> Option<&Path> {
        self.path.as_deref()
    }

    /// 宽松加载用户词典（daemon / CLI 本地模式的启动路径）。
    ///
    /// - 文件不存在：空词典，无警告；
    /// - 内容无法解析：改名 <path>.corrupt-<UTC 时间戳> 保留现场，以空词典继续，
    ///   并把警告文本交还调用方——学习数据是增量优化，绝不能因为它让输入法起不来；
    /// - 读取失败（权限不足、路径是目录等）：返回 Err——改名解决不了这类问题；
    /// - 旧格式（阶段 0 扁平表 / Go daemon 的「词\0音节」键）：迁移到 canonical，
    ///   迁移会标脏，下一次 save/flush 顺带把文件升级成新格式。
    pub fn open<P: AsRef<Path>>(path_opt: Option<P>) -> std::io::Result<(Self, Vec<String>)> {
        let path = path_opt.map(|p| p.as_ref().to_path_buf());
        let mut warnings = Vec::new();
        let mut file_data = UserFile::default();
        let mut dirty = 0u64;
        if let Some(ref p) = path {
            match fs::read(p) {
                Ok(bytes) => match decode_user_file(&bytes) {
                    Ok((parsed, migrated)) => {
                        file_data = parsed;
                        dirty = migrated as u64;
                    }
                    Err(err) => {
                        let backup = corrupt_backup_path(p);
                        let warning = match fs::rename(p, &backup) {
                            Ok(()) => format!(
                                "用户词典 {} 解析失败（{}），已备份为 {}；本次以空词典启动",
                                p.display(),
                                err,
                                backup.display()
                            ),
                            Err(rename_err) => format!(
                                "用户词典 {} 解析失败（{}）；备份改名也失败（{}），本次以空词典启动",
                                p.display(),
                                err,
                                rename_err
                            ),
                        };
                        warnings.push(warning);
                        file_data = UserFile::default();
                        dirty = 0;
                    }
                },
                Err(err) if err.kind() == std::io::ErrorKind::NotFound => {}
                Err(err) => {
                    return Err(std::io::Error::new(
                        err.kind(),
                        format!("读取用户词典失败: {err}"),
                    ))
                }
            }
        }
        let index = index::UserIndex::rebuild(&file_data);
        Ok((
            Self {
                path,
                data: RwLock::new(UserState {
                    file: file_data,
                    index,
                }),
                dirty: AtomicU64::new(dirty),
            },
            warnings,
        ))
    }

    /// 兼容入口（daemon 等常驻调用方）：加载失败一律降级为空词典，警告打印到
    /// stderr。需要区分「读取失败」的调用方用 UserDict::open。
    pub fn new<P: AsRef<Path>>(path_opt: Option<P>) -> Self {
        match Self::open(path_opt) {
            Ok((dict, warnings)) => {
                for warning in warnings {
                    eprintln!("警告: {warning}");
                }
                dict
            }
            Err(err) => {
                eprintln!("警告: {err}；本次以空词典启动");
                Self::in_memory()
            }
        }
    }

    /// 纯内存态（不落盘）。
    fn in_memory() -> Self {
        Self {
            path: None,
            data: RwLock::new(UserState {
                file: UserFile::default(),
                index: index::UserIndex::default(),
            }),
            dirty: AtomicU64::new(0),
        }
    }

    /// 读锁：引擎跑在常驻 daemon 里，任何线程持锁 panic 后 PoisonError 都会让此后
    /// 每次按键级联 panic、刷盘线程静默死亡、退出时主线程 panic。中毒锁里的数据仍是
    /// 结构完整的 map，直接取出继续用（与 daemon 侧 USER_DICT_SAVE_LOCK 的处理一致）。
    fn read_data(&self) -> RwLockReadGuard<'_, UserState> {
        self.data.read().unwrap_or_else(|p| p.into_inner())
    }

    fn write_data(&self) -> RwLockWriteGuard<'_, UserState> {
        self.data.write().unwrap_or_else(|p| p.into_inner())
    }

    fn mark_dirty(&self) {
        self.dirty.fetch_add(1, Ordering::SeqCst);
    }

    /// 落盘成功后结算：只扣掉 `pending`（快照时已计的修改次数），快照之后发生的
    /// 修改仍保持脏。旧实现无条件清 dirty 位，退出时最后一次落盘会丢掉写入窗口内
    /// 的学习；并发 save 也不会把计数减成负数（饱和减法）。
    fn settle_dirty(&self, pending: u64) {
        let mut seen = self.dirty.load(Ordering::SeqCst);
        loop {
            let next = seen.saturating_sub(pending);
            match self
                .dirty
                .compare_exchange_weak(seen, next, Ordering::SeqCst, Ordering::SeqCst)
            {
                Ok(_) => return,
                Err(now) => seen = now,
            }
        }
    }

    /// 在单次只读查询会话中复用同一把读锁与时间戳，供 Session::compose 批量查询。
    pub(crate) fn query_ctx(&self) -> UserQueryCtx<'_> {
        UserQueryCtx {
            guard: self.read_data(),
            now: current_timestamp(),
        }
    }

    /// 是否有尚未落盘的变更（迁移、删除与 bump 都会标脏）。
    pub fn is_dirty(&self) -> bool {
        self.dirty.load(Ordering::SeqCst) > 0
    }

    /// 计算候选词在当前上下文下的附加用户加分 (分值, 是否来自用户学习)
    pub fn score(&self, word: &str, prev_word: Option<&str>) -> (u32, bool) {
        let mut buf = String::new();
        self.query_ctx().score_with_buf(word, prev_word, &mut buf)
    }

    /// 按「拼音连写 == 输入」匹配用户学习记录（Go UserDict.QueryJoinedPinyin）：
    /// Words 调频词与 Phrases 词组进化两张表都查，同一词去重后按调频分降序。
    pub fn query_joined_pinyin(&self, input: &str, max_results: usize) -> Vec<WordPrefixHit> {
        self.query_ctx().query_joined_pinyin(input, max_results)
    }

    /// 按**词字面**前缀查词组进化记录（Go QueryPhrasesByWordPrefix）。
    pub fn query_phrases_by_word_prefix(&self, prefix: &str) -> Vec<WordPrefixHit> {
        let state = self.read_data();
        let data = &state.file;
        if prefix.is_empty() {
            return Vec::new();
        }
        let now = current_timestamp();
        let prefix_len = prefix.chars().count();
        let mut out: Vec<WordPrefixHit> = data
            .phrases
            .values()
            .filter(|rec| rec.word.chars().count() > prefix_len && rec.word.starts_with(prefix))
            .map(|rec| WordPrefixHit {
                word: rec.word.clone(),
                syllables: split_sylls(&rec.sylls),
                freq: ((rec.count as f64 * USER_BOOST_PER_COUNT) * decay(rec.last_used, now))
                    as i32,
                segs: rec.segs.clone(),
            })
            .collect();
        WordPrefixHit::sort(&mut out);
        out
    }

    /// 按**词字面**前缀查用户调频词条（Go QueryWordsByWordPrefix）：用户整句
    /// 上屏/选词的记录都在 Words 表，是「之前输入过的词」的主体——联想续接
    /// 按上屏词的字走时必须查它，否则用户打过的词不会出现在联想候选。
    pub fn query_words_by_word_prefix(&self, prefix: &str) -> Vec<WordPrefixHit> {
        let state = self.read_data();
        let data = &state.file;
        if prefix.is_empty() {
            return Vec::new();
        }
        let now = current_timestamp();
        let prefix_len = prefix.chars().count();
        let mut out: Vec<WordPrefixHit> = data
            .words
            .iter()
            .filter(|(word, _)| word.chars().count() > prefix_len && word.starts_with(prefix))
            .map(|(word, rec)| WordPrefixHit {
                word: word.clone(),
                syllables: split_sylls(&rec.sylls),
                freq: ((rec.count as f64 * USER_BOOST_PER_COUNT) * decay(rec.last_used, now))
                    as i32,
                segs: rec.segs.clone(),
            })
            .collect();
        WordPrefixHit::sort(&mut out);
        out
    }

    /// 联想上下文加成（Go UserDict.Score）：只含 Words 调频 + Bigram 共现，
    /// **不含** Phrases——与组词打分用的 score() 口径不同，不要混用。
    pub fn score_full(&self, word: &str, prev: Option<&str>) -> i32 {
        let state = self.read_data();
        let data = &state.file;
        let now = current_timestamp();
        let mut score = 0i32;
        if let Some(rec) = data.words.get(word) {
            score = ((rec.count as f64 * USER_BOOST_PER_COUNT) * decay(rec.last_used, now)) as i32;
        }
        if let Some(prev) = prev {
            let key = format!("{}->{}", prev, word);
            if let Some(rec) = data.bigrams.get(&key) {
                let n = rec.count.min(BIGRAM_MAX_COUNT);
                score += n * BIGRAM_BONUS_PER_COUNT as i32;
            }
        }
        score
    }

    /// 用户选择词上屏，累加调频与上下文共现
    pub fn bump_word(&self, word: &str, sylls: Option<&str>, segs: Option<Vec<String>>) {
        let mut state = self.write_data();
        let now = current_timestamp();
        let is_new = !state.file.words.contains_key(word);
        let entry = state.file.words.entry(word.to_string()).or_default();
        entry.count += 1;
        entry.last_used = now;
        let mut sylls_changed = is_new;
        if let Some(s) = sylls {
            if entry.sylls != s {
                entry.sylls = s.to_string();
                sylls_changed = true;
            }
        }
        if let Some(s) = segs {
            entry.segs = s;
        }
        if sylls_changed {
            let updated_sylls = entry.sylls.clone();
            state.index.upsert(
                index::EntryTable::Word,
                word.to_string(),
                word.chars().count(),
                &updated_sylls,
            );
        }
        self.mark_dirty();
    }

    /// 相邻两词的共现次数（Go PairCount）：词组进化的固化阈值判据。
    pub fn pair_count(&self, prev_word: &str, word: &str) -> i32 {
        self.read_data()
            .file
            .bigrams
            .get(&format!("{}->{}", prev_word, word))
            .map(|r| r.count)
            .unwrap_or(0)
    }

    /// 用户调频词记录自带的分段（整句式学习记录 ≥2 段；普通词为空）。
    pub fn word_segs(&self, word: &str) -> Vec<String> {
        self.read_data()
            .file
            .words
            .get(word)
            .map(|r| r.segs.clone())
            .unwrap_or_default()
    }

    pub fn bump_bigram(&self, prev_word: &str, word: &str) {
        let mut state = self.write_data();
        let now = current_timestamp();
        let key = format!("{}->{}", prev_word, word);
        let entry = state.file.bigrams.entry(key).or_default();
        entry.count += 1;
        entry.last_used = now;
        self.mark_dirty();
    }

    pub fn bump_phrase(&self, word: &str, sylls: &str, segs: Option<Vec<String>>) {
        let mut state = self.write_data();
        let now = current_timestamp();
        let is_new = !state.file.phrases.contains_key(word);
        let entry = state.file.phrases.entry(word.to_string()).or_default();
        entry.word = word.to_string();
        let sylls_changed = is_new || entry.sylls != sylls;
        entry.sylls = sylls.to_string();
        entry.count += 1;
        entry.last_used = now;
        if let Some(s) = segs {
            entry.segs = s;
        }
        if sylls_changed {
            state.index.upsert(
                index::EntryTable::Phrase,
                word.to_string(),
                word.chars().count(),
                sylls,
            );
        }
        self.mark_dirty();
    }

    /// 删除一个词的学习记录（Words + Phrases），返回是否真的删到了记录。
    ///
    /// 匹配规则（与 Go 引擎同语义）：
    ///   - 给了音节：先按「词 + 音节」精确匹配 Words/Phrases；
    ///   - 精确匹配完全没命中：按「词文本」兜底删除同词的所有读音/分词记录
    ///     （CLI 不带音节、右键删除语义是「把这个词从学习数据里删掉」）；
    ///   - 什么都不匹配：返回 false，不产生任何变更。
    ///
    /// Bigrams（前后词共现）刻意保留：它是「前词→后词」的成对统计而不是单词
    /// 自身的学习记录，删单侧会扭曲其它词的上下文加成；保留最多让该词在特定
    /// 前文后仍有不超过 2 次共现的加分，下次使用会重新学习。
    pub fn delete_word(&self, word: &str, syllables: &[String]) -> bool {
        if word.is_empty() {
            return false;
        }
        let mut state = self.write_data();
        let mut deleted = false;

        if !syllables.is_empty() {
            if let Some(rec) = state.file.words.get(word) {
                if split_sylls(&rec.sylls).as_slice() == syllables {
                    state.file.words.remove(word);
                    state.index.remove(index::EntryTable::Word, word);
                    deleted = true;
                }
            }
            if let Some(rec) = state.file.phrases.get(word) {
                if split_sylls(&rec.sylls).as_slice() == syllables {
                    state.file.phrases.remove(word);
                    state.index.remove(index::EntryTable::Phrase, word);
                    deleted = true;
                }
            }
        }

        if !deleted {
            if state.file.words.remove(word).is_some() {
                state.index.remove(index::EntryTable::Word, word);
                deleted = true;
            }
            if state.file.phrases.remove(word).is_some() {
                state.index.remove(index::EntryTable::Phrase, word);
                deleted = true;
            }
        }

        // 只有真删到记录才标脏：重复删除 / 未学习过不能触发落盘。
        if deleted {
            self.mark_dirty();
        }
        deleted
    }

    pub fn stats(&self) -> UserStats {
        let state = self.read_data();
        UserStats {
            words: state.file.words.len(),
            phrases: state.file.phrases.len(),
            bigrams: state.file.bigrams.len(),
        }
    }

    pub fn clear(&self) {
        let mut state = self.write_data();
        state.file.words.clear();
        state.file.phrases.clear();
        state.file.bigrams.clear();
        state.index.clear();
        self.mark_dirty();
    }

    pub fn flush_if_dirty(&self) -> std::io::Result<bool> {
        if !self.is_dirty() {
            return Ok(false);
        }
        self.save()?;
        Ok(true)
    }

    /// 把学习记录导出为多段 TSV（# 开头为注释段头）：
    /// 词 / 用户词组 / 上下文共现；条目按次数降序、同次数按词排序，时间列用
    /// UTC RFC3339，输出稳定可 diff；空段省略。
    ///
    /// 拼音列取记录里的 syllables（不是整句分段 segs）。phrases_only 只导出
    /// 用户词组，且为无段头的「词\t拼音\t次数」三列，可直接作为
    /// chaoset-import 的输入词库。
    pub fn export_tsv(&self, phrases_only: bool) -> String {
        let state = self.read_data();
        let data = &state.file;
        let mut out = String::new();

        if !phrases_only && !data.words.is_empty() {
            out.push_str("# 词\t拼音\t次数\t最近使用\n");
            let mut rows: Vec<(&String, &UserRecord)> = data.words.iter().collect();
            rows.sort_by(|a, b| b.1.count.cmp(&a.1.count).then_with(|| a.0.cmp(b.0)));
            for (word, rec) in rows {
                out.push_str(&format!(
                    "{}\t{}\t{}\t{}\n",
                    word,
                    format_sylls(&rec.sylls),
                    rec.count,
                    format_rfc3339_utc(rec.last_used)
                ));
            }
        }

        if !data.phrases.is_empty() {
            if !phrases_only {
                out.push_str("# 词组\t拼音\t次数\t最近使用\n");
            }
            let mut rows: Vec<&PhraseRecord> = data.phrases.values().collect();
            rows.sort_by(|a, b| b.count.cmp(&a.count).then_with(|| a.word.cmp(&b.word)));
            for rec in rows {
                if phrases_only {
                    out.push_str(&format!(
                        "{}\t{}\t{}\n",
                        rec.word,
                        format_sylls(&rec.sylls),
                        rec.count
                    ));
                } else {
                    out.push_str(&format!(
                        "{}\t{}\t{}\t{}\n",
                        rec.word,
                        format_sylls(&rec.sylls),
                        rec.count,
                        format_rfc3339_utc(rec.last_used)
                    ));
                }
            }
        }

        if !phrases_only && !data.bigrams.is_empty() {
            out.push_str("# 上下文\t前词\t后词\t次数\n");
            let mut rows: Vec<(&str, &str, i32)> = data
                .bigrams
                .iter()
                .filter_map(|(key, rec)| {
                    key.split_once("->")
                        .map(|(prev, next)| (prev, next, rec.count))
                })
                .collect();
            rows.sort_by(|a, b| {
                b.2.cmp(&a.2)
                    .then_with(|| a.0.as_bytes().cmp(b.0.as_bytes()))
                    .then_with(|| a.1.as_bytes().cmp(b.1.as_bytes()))
            });
            for (prev, next, count) in rows {
                out.push_str(&format!("{}\t{}\t{}\n", prev, next, count));
            }
        }

        out
    }

    /// 落盘：同目录**唯一**临时文件（`create_new`）+ rename。固定名 `.tmp` 在 daemon 与
    /// 本地模式 CLI 并发写同一文件时会交错出坏 JSON，下次启动整份学习数据被判损坏；
    /// 任一步失败都清掉临时文件，不留垃圾。成功后按 [`Self::settle_dirty`] 结算。
    pub fn save(&self) -> std::io::Result<()> {
        let path = match self.path {
            Some(ref p) => p,
            None => return Ok(()),
        };

        let pending = self.dirty.load(Ordering::SeqCst);
        if pending == 0 {
            return Ok(());
        }

        // 锁内只做序列化，不再深拷贝整份词条表：4.5MB 词典实测一次 clone 会额外
        // 申请约 13–28MB 峰值内存（分配器不归还），而锁外只写序列化后的字节。
        // 紧凑 JSON 也比 pretty 少约 35% 写量；读取侧对两种格式都能解析。
        let snapshot = {
            let state = self.read_data();
            serde_json::to_vec(&state.file)
                .map_err(|e| io::Error::new(io::ErrorKind::InvalidData, e))?
        };

        if let Some(parent) = path.parent() {
            fs::create_dir_all(parent)?;
        }

        let result = write_snapshot_atomically(path, &snapshot);
        if result.is_ok() {
            self.settle_dirty(pending);
        }
        result
    }
}

/// 把已序列化的快照原子写到 `path`：唯一临时文件（pid + 纳秒 + 尝试序号，
/// `create_new` 不覆盖他人文件）→ 写入 → rename；失败路径删除临时文件。
fn write_snapshot_atomically(path: &Path, snapshot: &[u8]) -> io::Result<()> {
    let (file, temp_path) = create_unique_temp(path)?;
    let write_result = (|| -> io::Result<()> {
        let mut writer = BufWriter::new(&file);
        writer.write_all(snapshot)?;
        writer.flush()
    })();
    drop(file);
    if let Err(err) = write_result {
        let _ = fs::remove_file(&temp_path);
        return Err(err);
    }
    if let Err(err) = fs::rename(&temp_path, path) {
        let _ = fs::remove_file(&temp_path);
        return Err(err);
    }
    Ok(())
}

fn create_unique_temp(path: &Path) -> io::Result<(File, PathBuf)> {
    let mut last_err: Option<io::Error> = None;
    for attempt in 0..100u32 {
        let nanos = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.subsec_nanos())
            .unwrap_or(0);
        let temp_path = PathBuf::from(format!(
            "{}.{}-{}-{}.tmp",
            path.display(),
            std::process::id(),
            nanos,
            attempt
        ));
        match OpenOptions::new().write(true).create_new(true).open(&temp_path) {
            Ok(file) => return Ok((file, temp_path)),
            Err(err) if err.kind() == io::ErrorKind::AlreadyExists => last_err = Some(err),
            Err(err) => return Err(err),
        }
    }
    Err(last_err.unwrap_or_else(|| {
        io::Error::new(io::ErrorKind::AlreadyExists, "无法创建唯一的临时文件")
    }))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp_leftovers(dir: &Path) -> Vec<String> {
        std::fs::read_dir(dir)
            .unwrap()
            .filter_map(|entry| entry.ok())
            .map(|entry| entry.file_name().to_string_lossy().to_string())
            .filter(|name| name.ends_with(".tmp"))
            .collect()
    }

    #[test]
    fn test_save_uses_unique_temp_file_and_leaves_no_leftovers() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("userdict.json");
        let dict = UserDict::open(Some(&path)).unwrap().0;
        assert!(!dict.is_dirty());
        dict.bump_word("测试", Some("ce'shi"), None);
        assert!(dict.is_dirty());
        dict.save().unwrap();
        assert!(!dict.is_dirty());
        assert!(path.is_file(), "快照必须落到目标路径");
        assert!(temp_leftovers(dir.path()).is_empty(), "成功后不残留临时文件");
        let reloaded = UserDict::open(Some(&path)).unwrap().0;
        assert_eq!(reloaded.score("测试", None).0 > 0, true, "落盘内容可重新加载");
    }

    #[test]
    fn test_save_failure_removes_temp_file() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("userdict.json");
        let dict = UserDict::open(Some(&path)).unwrap().0;
        dict.bump_word("测试", Some("ce'shi"), None);
        dict.save().unwrap();
        // 目标换成目录：临时文件能建、rename 必失败 → 临时文件必须被清掉、脏位保留。
        std::fs::remove_file(&path).unwrap();
        std::fs::create_dir(&path).unwrap();
        dict.bump_word("系统", Some("xi'tong"), None);
        assert!(dict.save().is_err());
        assert!(temp_leftovers(dir.path()).is_empty(), "失败后不残留临时文件");
        assert!(path.is_dir(), "目录目标不能被顶替");
        assert!(dict.is_dirty(), "失败后修改仍保持脏，等待下一次刷盘");
    }

    #[test]
    fn test_settle_dirty_keeps_modifications_after_snapshot() {
        let dict = UserDict::new::<&str>(None);
        dict.bump_word("甲", Some("jia"), None);
        dict.bump_word("乙", Some("yi"), None);
        let pending = dict.dirty.load(Ordering::SeqCst);
        assert_eq!(pending, 2);
        // 写入窗口内又发生一次学习：它不在本次快照里，必须保持脏。
        dict.bump_word("丙", Some("bing"), None);
        dict.settle_dirty(pending);
        assert!(dict.is_dirty());
        assert_eq!(dict.dirty.load(Ordering::SeqCst), 1);
        // 并发结算不会把计数减成负数。
        dict.settle_dirty(10);
        assert!(!dict.is_dirty());
        // 内存态 save 是空操作，且不 panic。
        dict.bump_word("丁", Some("ding"), None);
        dict.save().unwrap();
    }

    #[test]
    fn test_poisoned_data_lock_does_not_cascade() {
        let dict = std::sync::Arc::new(UserDict::new::<&str>(None));
        dict.bump_word("测试", Some("ce'shi"), None);
        {
            let poisoned = std::sync::Arc::clone(&dict);
            let _ = std::thread::spawn(move || {
                let _guard = poisoned.write_data();
                panic!("模拟持锁线程崩溃");
            })
            .join();
        }
        assert!(matches!(
            dict.data.try_write(),
            Err(std::sync::TryLockError::Poisoned(_))
        ));
        // 中毒后的读写都不能 panic，数据仍是结构完整的 map。
        dict.bump_word("系统", Some("xi'tong"), None);
        assert_eq!(dict.stats().words, 2);
        assert!(dict.score("系统", None).0 > 0);
        assert!(dict.delete_word("系统", &[]));
        assert_eq!(dict.stats().words, 1);
    }

    #[test]
    fn test_userdict_score_and_decay() {
        let udict = UserDict::new::<&str>(None);
        let (initial_score, from_user) = udict.score("测试", None);
        assert_eq!(initial_score, 0);
        assert!(!from_user);

        udict.bump_word("测试", Some("ce'shi"), None);
        let (bumped_score, from_user) = udict.score("测试", None);
        assert!(bumped_score >= 500);
        assert!(from_user);

        // Bigram 上下文加分
        udict.bump_bigram("系统", "测试");
        let (bigram_score, from_user) = udict.score("测试", Some("系统"));
        assert!(bigram_score > bumped_score);
        assert!(from_user);

        // Export TSV
        let tsv = udict.export_tsv(false);
        assert!(tsv.contains("测试"));
        assert!(tsv.contains("系统\t测试"));

        // Delete word
        assert!(udict.delete_word("测试", &[]));
        let (after_del_score, from_user_after) = udict.score("测试", None);
        assert_eq!(after_del_score, 0);
        assert!(!from_user_after);
    }

    #[test]
    fn test_userdict_index_consistency_and_dedup() {
        let udict = UserDict::new::<&str>(None);
        // 插入词与词组（含 z/c/s 简拼、续接、音节更新与跨表去重）
        udict.bump_word("郑州", Some("zheng'zhou"), None);
        udict.bump_word("正常", Some("zheng'chang"), None);
        udict.bump_word("同形", Some("ce'shi"), Some(vec!["同".into(), "形".into()]));
        udict.bump_phrase("同形", "ce'shi", Some(vec!["同形".into()]));
        udict.bump_phrase("同形", "ce'shi", None); // phrases count=2 > words count=1
        udict.bump_phrase("人工智能", "ren'gong'zhi'neng", None);

        // 连写查询：同 (word, sylls) 时 Words 先于 Phrases（保留 count=1，freq=500）
        let joined = udict.query_joined_pinyin("ceshi", 10);
        let same_shape = joined.iter().find(|h| h.word == "同形").unwrap();
        assert_eq!(same_shape.freq, 500);
        assert_eq!(same_shape.segs, vec!["同", "形"]);

        // token 精确/前缀查询：同 (word, sylls) 时 Phrases 先于 Words（count=2，freq=1000）
        let exact = udict.query_tokens_exact(&[("ce", true), ("shi", true)], 10);
        assert_eq!(exact.len(), 1);
        assert_eq!(exact[0].freq, 1000);

        // z 碎片兼容 zh
        let (frag_exacts, frag_prefixes) = udict.query_tokens(&[("z", false)], 10);
        assert!(frag_exacts.is_empty());
        assert_eq!(frag_prefixes.len(), 2);

        // 续接查询（不含 z/c/s 转换，仅字面 starts_with）
        let cont = udict.query_continuation(&[("zheng", true)], "zh", 10);
        assert_eq!(cont.len(), 1);
        assert_eq!(cont[0].0.word, "郑州");
        assert_eq!(cont[0].1, "ou");

        // 更新已有词的 sylls 必须摘除旧索引并挂载新索引
        udict.bump_word("郑州", Some("zheng'zhong"), None);
        assert!(udict.query_joined_pinyin("zhengzhou", 10).is_empty());
        assert_eq!(udict.query_joined_pinyin("zhengzhong", 10).len(), 1);

        // 删除与清空同步清理索引
        assert!(udict.delete_word("同形", &["ce".into(), "shi".into()]));
        assert!(udict.query_tokens_exact(&[("ce", true), ("shi", true)], 10).is_empty());
        assert!(udict.query_joined_pinyin("ceshi", 10).is_empty());

        udict.clear();
        assert!(udict.query_tokens(&[("ren", true)], 10).1.is_empty());
        assert!(udict.query_joined_pinyin("zhengzhong", 10).is_empty());
    }
}

/// 用户词库 token 查询命中（Go userdict *Entry 的 Rust 版）：带分段供整句
/// 安全判断与联想剥前缀使用。
#[derive(Debug, Clone)]
pub struct TokenHit {
    pub word: String,
    pub syllables: Vec<String>,
    pub freq: i32,
    pub segs: Vec<String>,
}

/// 单个音节与 token 的匹配（Go matchSyllable）：完整音节等值；碎片 token
/// 前缀匹配，且 z/c/s 兼容 zh/ch/sh。
pub(super) fn token_matches(syl: &str, tok: &str, exact: bool) -> bool {
    if exact {
        return syl == tok;
    }
    if syl.starts_with(tok) {
        return true;
    }
    matches!((tok, syl), ("z", "zh") | ("c", "ch") | ("s", "sh"))
        || (tok == "z" && syl.starts_with("zh"))
        || (tok == "c" && syl.starts_with("ch"))
        || (tok == "s" && syl.starts_with("sh"))
}

impl UserDict {
    /// 用户词库 token 精确查询（Go QueryTokensExact）：音节数恰好等于 tokens
    /// 且逐音节匹配；词组进化（Phrases）与调频词（Words）两张表都查。
    pub fn query_tokens_exact(&self, tokens: &[(&str, bool)], max_results: usize) -> Vec<TokenHit> {
        self.query_ctx().query_tokens_exact(tokens, max_results)
    }

    /// 用户词库 token 查询（Go QueryTokens）：exact（音节数相等）与 prefix
    /// （以 tokens 为音节前缀、词条更长）两池，各自排序去重截断。
    pub fn query_tokens(
        &self,
        tokens: &[(&str, bool)],
        max_results: usize,
    ) -> (Vec<TokenHit>, Vec<TokenHit>) {
        self.query_ctx().query_tokens(tokens, max_results)
    }

    /// 用户词库末音节续接（Go QueryContinuation）：tokens 是前面已完整的音节
    /// 约束、frag 是末段尚未打完的串；命中「tokens + 以 frag 为前缀的音节」
    /// 开头的词条，返回 (词条, 需补全的剩余字符)。
    pub fn query_continuation(
        &self,
        tokens: &[(&str, bool)],
        frag: &str,
        max_results: usize,
    ) -> Vec<(TokenHit, String)> {
        self.query_ctx()
            .query_continuation(tokens, frag, max_results)
    }
}
