//! 导入/导出共用的文件工具：本地时间戳、唯一临时文件、0644 权限与原子替换。
//!
//! 与 Go 工具链（internal/tools/dictimport、internal/tools/userdict）行为一致：
//! 写目标一律「同目录临时文件 + 权限设置 + rename」，失败时旧文件不变或已恢复
//! （Windows 的可恢复回退见 `replace_file`）。

use std::fs::{self, File, OpenOptions};
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::{SystemTime, UNIX_EPOCH};

static TEMP_SEQ: AtomicU64 = AtomicU64::new(0);

fn current_unix_secs() -> i64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0)
}

/// UTC 时间戳 YYYYMMDD-HHMMSS（本地时区不可用时的兜底）。
///
/// 复用引擎导出的 RFC3339 格式化（引擎不引第三方时间库，这里同样不引）。
pub fn utc_stamp_now() -> String {
    let rfc = chaoset_engine::userdict::format_rfc3339_utc(current_unix_secs());
    // "YYYY-MM-DDTHH:MM:SSZ" → "YYYYMMDD-HHMMSS"
    format!(
        "{}{}{}-{}{}{}",
        &rfc[0..4],
        &rfc[5..7],
        &rfc[8..10],
        &rfc[11..13],
        &rfc[14..16],
        &rfc[17..19]
    )
}

/// 本地时间戳 YYYYMMDD-HHMMSS（备份文件名用；Windows/macOS/Linux 都取系统
/// 本地时区，与 Go 的 time.Now().Format("20060102-150405") 同口径）。
pub fn local_stamp() -> String {
    #[cfg(unix)]
    if let Some(fields) = unix_local_fields() {
        return format_fields(fields);
    }
    #[cfg(windows)]
    if let Some(fields) = windows_local_fields() {
        return format_fields(fields);
    }
    utc_stamp_now()
}

fn format_fields(
    (year, month, day, hour, minute, second): (i32, u32, u32, u32, u32, u32),
) -> String {
    format!(
        "{:04}{:02}{:02}-{:02}{:02}{:02}",
        year, month, day, hour, minute, second
    )
}

#[cfg(unix)]
fn unix_local_fields() -> Option<(i32, u32, u32, u32, u32, u32)> {
    // SAFETY: 标准 POSIX 调用；localtime_r 写入我们自己栈上的 tm 结构。
    unsafe {
        let secs = libc::time(std::ptr::null_mut());
        if secs < 0 {
            return None;
        }
        let mut tm: libc::tm = std::mem::zeroed();
        if libc::localtime_r(&secs, &mut tm).is_null() {
            return None;
        }
        Some((
            tm.tm_year + 1900,
            (tm.tm_mon + 1) as u32,
            tm.tm_mday as u32,
            tm.tm_hour as u32,
            tm.tm_min as u32,
            tm.tm_sec as u32,
        ))
    }
}

#[cfg(windows)]
fn windows_local_fields() -> Option<(i32, u32, u32, u32, u32, u32)> {
    use windows_sys::Win32::Foundation::SYSTEMTIME;
    use windows_sys::Win32::System::SystemInformation::GetLocalTime;
    // SAFETY: GetLocalTime 填充调用方提供的 SYSTEMTIME。
    unsafe {
        let mut st: SYSTEMTIME = std::mem::zeroed();
        GetLocalTime(&mut st);
        if st.wYear == 0 {
            return None;
        }
        Some((
            st.wYear as i32,
            st.wMonth as u32,
            st.wDay as u32,
            st.wHour as u32,
            st.wMinute as u32,
            st.wSecond as u32,
        ))
    }
}

/// 路径所在目录；裸文件名（无父目录）返回 "."（与 Go filepath.Dir 一致）。
pub fn parent_dir(path: &Path) -> &Path {
    match path.parent() {
        Some(p) if !p.as_os_str().is_empty() => p,
        _ => Path::new("."),
    }
}

/// 在 dir 下创建唯一临时文件（Go os.CreateTemp 语义：create_new 不覆盖已有文件）。
/// prefix/suffix 形如 ".chaoset-import-" 与 ".tmp"。
pub fn create_temp_file(dir: &Path, prefix: &str, suffix: &str) -> io::Result<(File, PathBuf)> {
    for _ in 0..100 {
        let seq = TEMP_SEQ.fetch_add(1, Ordering::Relaxed);
        let nanos = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.subsec_nanos())
            .unwrap_or(0);
        let name = format!("{prefix}{}-{seq}-{nanos}{suffix}", std::process::id());
        let path = dir.join(name);
        match OpenOptions::new().write(true).create_new(true).open(&path) {
            Ok(file) => return Ok((file, path)),
            Err(err) if err.kind() == io::ErrorKind::AlreadyExists => continue,
            Err(err) => return Err(err),
        }
    }
    Err(io::Error::new(
        io::ErrorKind::AlreadyExists,
        "无法在目标目录创建唯一临时文件",
    ))
}

/// 把文件权限设为 0644（Unix；其他平台无操作）。CreateTemp 默认 0600，导出/词库
/// 文件需要可被同机其他工具读取，与旧实现保持一致。
pub fn set_mode_0644(path: &Path) -> io::Result<()> {
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        fs::set_permissions(path, fs::Permissions::from_mode(0o644))
    }
    #[cfg(not(unix))]
    {
        let _ = path;
        Ok(())
    }
}

/// rename 原子替换目标。
///
/// Unix：单次 rename，失败时目标不变。Windows 上 rename 覆盖可能因目标被占用/
/// 杀软扫描失败（MoveFileEx 的 REPLACE_EXISTING 被拒），此时走可恢复回退
/// [`replace_via_backup`]：绝不先删旧文件。
///
/// 返回 Err 时错误信息末尾用括号写明旧目标的**真实状态**（未改动 / 已恢复 /
/// 已移至备份路径且恢复失败），调用方直接透传即可，不要再自行断言「旧文件保持不变」。
pub fn replace_file(tmp: &Path, target: &Path) -> io::Result<()> {
    match fs::rename(tmp, target) {
        Ok(()) => Ok(()),
        Err(first) if cfg!(windows) => replace_via_backup(tmp, target, first),
        Err(first) => Err(untouched(first)),
    }
}

fn untouched(err: io::Error) -> io::Error {
    io::Error::new(err.kind(), format!("{err}（旧文件未改动）"))
}

/// Windows 的可恢复回退：目标先改名为同目录 `<文件名>.old-<pid>` → rename tmp 到
/// 目标 → 成功后删备份；任一步失败则把备份改回目标。
///
/// 旧实现「先删旧文件再重试」在二次 rename 失败时（临时文件被锁、磁盘满）旧新皆无，
/// 且调用方仍报「旧文件保持不变」。现在任何一步失败都能恢复旧文件；只有连恢复
/// 也失败时才返回 Err，并在错误里给出备份路径。
///
/// 目标不是普通文件（不存在 / 目录等）时不做任何尝试：目录绝不能被文件顶替。
/// 所有平台都编译（便于在 CI 的 Linux job 单测），只在 Windows 被调用。
#[cfg_attr(not(windows), allow(dead_code))]
fn replace_via_backup(tmp: &Path, target: &Path, first: io::Error) -> io::Result<()> {
    let is_regular_file = fs::metadata(target).map(|m| m.is_file()).unwrap_or(false);
    let Some(name) = target.file_name().filter(|_| is_regular_file) else {
        return Err(untouched(first));
    };
    let backup = parent_dir(target).join(format!(
        "{}.old-{}",
        name.to_string_lossy(),
        std::process::id()
    ));
    if let Err(e) = fs::rename(target, &backup) {
        return Err(io::Error::new(
            first.kind(),
            format!("{first}（旧文件未改动；无法改名为备份: {e}）"),
        ));
    }
    match fs::rename(tmp, target) {
        Ok(()) => {
            let _ = fs::remove_file(&backup);
            Ok(())
        }
        Err(second) => match fs::rename(&backup, target) {
            Ok(()) => Err(io::Error::new(
                second.kind(),
                format!("{second}（已恢复旧文件）"),
            )),
            Err(restore) => Err(io::Error::new(
                second.kind(),
                format!(
                    "{second}（旧文件已移至 {}，且恢复失败: {restore}）",
                    backup.display()
                ),
            )),
        },
    }
}

/// 同目录「临时文件 + 0644 + rename」原子写；不创建父目录。
/// 失败时清掉临时文件，旧目标不变或已恢复（错误信息带真实状态，见 `replace_file`）。
pub fn write_atomic(path: &Path, content: &[u8]) -> io::Result<()> {
    let dir = parent_dir(path);
    let (mut file, tmp) = create_temp_file(dir, ".chaoset-write-", ".tmp")?;
    let cleanup = |tmp: &Path| {
        let _ = fs::remove_file(tmp);
    };
    if let Err(err) = file.write_all(content) {
        drop(file);
        cleanup(&tmp);
        return Err(err);
    }
    if let Err(err) = file.flush() {
        drop(file);
        cleanup(&tmp);
        return Err(err);
    }
    drop(file);
    if let Err(err) = set_mode_0644(&tmp) {
        cleanup(&tmp);
        return Err(err);
    }
    if let Err(err) = replace_file(&tmp, path) {
        cleanup(&tmp);
        return Err(err);
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use tempfile::tempdir;

    fn assert_stamp_shape(stamp: &str) {
        assert_eq!(stamp.len(), 15, "时间戳应为 YYYYMMDD-HHMMSS: {stamp}");
        let bytes = stamp.as_bytes();
        assert_eq!(bytes[8], b'-', "第 9 位应是短横线: {stamp}");
        for (idx, byte) in bytes.iter().enumerate() {
            if idx == 8 {
                continue;
            }
            assert!(byte.is_ascii_digit(), "时间戳只含数字/短横线: {stamp}");
        }
    }

    #[test]
    fn local_stamp_shape() {
        assert_stamp_shape(&local_stamp());
    }

    #[test]
    fn utc_stamp_shape() {
        assert_stamp_shape(&utc_stamp_now());
    }

    #[test]
    fn parent_dir_handles_bare_name() {
        assert_eq!(parent_dir(Path::new("dict.tsv")), Path::new("."));
        assert_eq!(
            parent_dir(Path::new("/tmp/a/dict.tsv")),
            Path::new("/tmp/a")
        );
    }

    #[test]
    fn temp_files_are_unique() {
        let dir = tempdir().unwrap();
        let (file_a, path_a) = create_temp_file(dir.path(), ".chaoset-test-", ".tmp").unwrap();
        let (file_b, path_b) = create_temp_file(dir.path(), ".chaoset-test-", ".tmp").unwrap();
        drop(file_a);
        drop(file_b);
        assert_ne!(path_a, path_b);
        assert!(path_a.is_file() && path_b.is_file());
        assert!(path_a
            .file_name()
            .unwrap()
            .to_string_lossy()
            .starts_with(".chaoset-test-"));
    }

    #[test]
    fn write_atomic_replaces_target_and_sets_mode() {
        let dir = tempdir().unwrap();
        let target = dir.path().join("out.tsv");
        fs::write(&target, "旧内容").unwrap();
        write_atomic(&target, "新内容".as_bytes()).unwrap();
        assert_eq!(fs::read_to_string(&target).unwrap(), "新内容");
        #[cfg(unix)]
        {
            use std::os::unix::fs::PermissionsExt;
            let mode = fs::metadata(&target).unwrap().permissions().mode() & 0o777;
            assert_eq!(mode, 0o644);
        }
        // 目录里不应残留临时文件
        let leftovers: Vec<_> = fs::read_dir(dir.path())
            .unwrap()
            .filter_map(|entry| entry.ok())
            .filter(|entry| {
                entry
                    .file_name()
                    .to_string_lossy()
                    .starts_with(".chaoset-write-")
            })
            .collect();
        assert!(leftovers.is_empty(), "残留临时文件: {leftovers:?}");
    }

    fn leftovers(dir: &Path, prefix: &str) -> Vec<String> {
        fs::read_dir(dir)
            .unwrap()
            .filter_map(|entry| entry.ok())
            .map(|entry| entry.file_name().to_string_lossy().to_string())
            .filter(|name| name.starts_with(prefix))
            .collect()
    }

    #[test]
    fn replace_via_backup_succeeds_and_removes_backup() {
        let dir = tempdir().unwrap();
        let target = dir.path().join("dict.tsv");
        let tmp = dir.path().join("dict.tsv.tmp");
        fs::write(&target, "旧").unwrap();
        fs::write(&tmp, "新").unwrap();
        let first = fs::rename(dir.path().join("nope"), &target).unwrap_err();
        replace_via_backup(&tmp, &target, first).unwrap();
        assert_eq!(fs::read_to_string(&target).unwrap(), "新");
        assert!(leftovers(dir.path(), "dict.tsv.old").is_empty(), "成功后应删掉备份");
    }

    #[test]
    fn replace_via_backup_restores_target_when_second_rename_fails() {
        let dir = tempdir().unwrap();
        let target = dir.path().join("dict.tsv");
        fs::write(&target, "旧").unwrap();
        // 模拟「备份成功、临时文件却替换不上」：临时文件根本不存在。
        let missing_tmp = dir.path().join("dict.tsv.tmp");
        let first = fs::rename(dir.path().join("nope"), &target).unwrap_err();
        let err = replace_via_backup(&missing_tmp, &target, first).unwrap_err();
        assert!(err.to_string().contains("已恢复旧文件"), "err={err}");
        assert_eq!(fs::read_to_string(&target).unwrap(), "旧", "旧文件必须原样恢复");
        assert!(leftovers(dir.path(), "dict.tsv.old").is_empty(), "恢复后不应残留备份");
    }

    #[test]
    fn replace_via_backup_never_touches_directory_or_missing_target() {
        let dir = tempdir().unwrap();
        // 目标是目录：绝不能被文件顶替，也不产生备份。
        let target = dir.path().join("target-dir");
        fs::create_dir(&target).unwrap();
        fs::write(target.join("keep.txt"), "keep").unwrap();
        let tmp = dir.path().join("new.tsv");
        fs::write(&tmp, "新").unwrap();
        let first = fs::rename(&tmp, &target).unwrap_err();
        let err = replace_via_backup(&tmp, &target, first).unwrap_err();
        assert!(err.to_string().contains("旧文件未改动"), "err={err}");
        assert!(target.is_dir() && tmp.is_file());
        assert!(leftovers(dir.path(), "target-dir.old").is_empty());
        // 目标不存在（父目录都没有，首次 rename 必失败）：同样不做任何尝试。
        let missing = dir.path().join("no-such-dir").join("missing.tsv");
        let first = fs::rename(&tmp, &missing).unwrap_err();
        let err = replace_via_backup(&tmp, &missing, first).unwrap_err();
        assert!(err.to_string().contains("旧文件未改动"), "err={err}");
        assert!(!missing.exists() && tmp.is_file());
    }

    #[cfg(unix)]
    #[test]
    fn replace_file_failure_reports_target_untouched() {
        let dir = tempdir().unwrap();
        let target = dir.path().join("target-dir");
        fs::create_dir(&target).unwrap();
        let tmp = dir.path().join("new.tsv");
        fs::write(&tmp, "新").unwrap();
        let err = replace_file(&tmp, &target).unwrap_err();
        assert!(err.to_string().contains("旧文件未改动"), "err={err}");
        assert!(target.is_dir() && tmp.is_file());
    }

    #[test]
    fn write_atomic_fails_when_parent_missing() {
        let dir = tempdir().unwrap();
        let target = dir.path().join("missing").join("out.tsv");
        assert!(write_atomic(&target, b"x").is_err());
        assert!(!dir.path().join("missing").exists());
    }
}
