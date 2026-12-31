//! Windows 命名管道服务端：常驻空闲监听实例 + 独立连接服务线程 + 管道 ACL（SDDL）。
//!
//! 从 server.rs 按职责拆出（server.rs 保留平台无关的连接处理与监听池骨架）。
//! 整个模块只在 Windows 下编译，条目不再逐个标 `cfg(windows)`。

use std::io::{Read, Write};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::thread;
use std::time::Duration;

use super::{handle_connection, run_listener_pool, ServerConfig, SharedPool};

/// 常驻「空闲等待连接」的监听实例数（`ConnectNamedPipe` 阻塞中的实例个数）。
/// 客户端连接数不受此值限制（`PIPE_UNLIMITED_INSTANCES`）：每接入一条连接立即
/// 另起服务线程并补建新的监听实例，保证任意时刻都有 `want` 个空闲监听实例可连。
const PIPE_LISTEN_INSTANCES: usize = 8;
/// 建实例失败后的退避（daemon 生命周期内一直重试）。
const CREATE_RETRY: Duration = Duration::from_millis(200);
/// 空闲时的等待上限：只为在 daemon 退出（running=false）时及时收尾。
const IDLE_WAIT: Duration = Duration::from_millis(250);

/// 命名管道服务端（Windows）。监听实例的补位、回收与失败退避见
/// `run_listener_pool`；本函数只负责「一个监听实例怎么建、连上后怎么服务」。
///
/// 旧实现在主线程上「建实例 → 阻塞等连接 → 起服务线程 → 再建下一实例」：
/// 客户端连上到下一实例建好之间没有任何实例在监听，并发重连的壳拿到
/// ERROR_FILE_NOT_FOUND 只能 fail-open；且 CreateNamedPipe 一旦失败就 `?`
/// 返回，daemon 主线程随即退出、所有已连客户端一起断开（issue #122）。
pub fn run_windows_server(
    pipe_name: &str,
    config: ServerConfig,
    running: Arc<AtomicBool>,
) -> std::io::Result<()> {
    let pipe_name = pipe_name.to_string();
    run_listener_pool(
        PIPE_LISTEN_INSTANCES,
        &running,
        IDLE_WAIT,
        CREATE_RETRY,
        |refill| spawn_pipe_worker(&pipe_name, &config, Arc::clone(&running), refill),
    );
    Ok(())
}

/// 建一个监听实例并起线程等连接；连上后**另起连接服务线程**处理该长连接，
/// 监听 worker 自身立即结束并发补充信号，由监听池补建新的监听实例。
///
/// 为什么监听 worker 不直接跑 `handle_connection`：长连接生命周期由客户端决定
/// （壳里多个 TIP 实例各自维持长连接，部分宿主进程数小时不释放）。若监听 worker
/// 就地变成服务线程，监听池的 `workers` 里全是永不结束的句柄，被连走 `want` 个
/// 实例后空闲监听数归零，后续所有应用连管道都拿到 `ERROR_PIPE_BUSY`（231）——
/// 表现为「中文模式下直接打英文、没有候选窗」。监听与服务线程彻底分离后，同时
/// 连接多少客户端都不占用监听名额（`PIPE_UNLIMITED_INSTANCES`）。
fn spawn_pipe_worker(
    pipe_name: &str,
    config: &ServerConfig,
    running: Arc<AtomicBool>,
    shared: SharedPool,
) -> std::io::Result<thread::JoinHandle<()>> {
    use windows_sys::Win32::Foundation::GetLastError;
    use windows_sys::Win32::System::Pipes::ConnectNamedPipe;

    // 注意：主循环在 spawn 前已把 shared.in_flight +1 预占名额，因此这里的闭包
    // 无论正常结束监听、异常返回还是 spawn 失败被 drop，都必须把 in_flight 减回去，
    // 绝不泄漏「占位计数」。用一个 RAII 守卫保证任何退出路径都恰好扣减一次。
    struct InFlightGuard {
        shared: SharedPool,
        notified: bool,
    }
    impl InFlightGuard {
        fn release(&mut self) {
            if !self.notified {
                self.notified = true;
                self.shared.in_flight.fetch_sub(1, Ordering::SeqCst);
                let (pending, signal) = &self.shared.wake;
                *pending.lock().unwrap_or_else(|p| p.into_inner()) += 1;
                signal.notify_one();
            }
        }
    }
    impl Drop for InFlightGuard {
        fn drop(&mut self) {
            self.release();
        }
    }

    let stream = NamedPipeStream {
        handle: create_named_pipe_instance(pipe_name)?,
    };
    let dict = Arc::clone(&config.dict);
    let user_dict = config.user_dict.clone();
    let fuzzy = config.fuzzy;
    let traditional = config.traditional;
    let shuangpin = config.shuangpin;
    thread::Builder::new()
        .name("chaosetd-listen".to_string())
        .spawn(move || {
            // 若线程闭包意外提前 return/panic，Drop 也会释放 in_flight 名额。
            let mut guard = InFlightGuard {
                shared: Arc::clone(&shared),
                notified: false,
            };
            let connected = unsafe {
                ConnectNamedPipe(stream.handle, std::ptr::null_mut()) != 0 || GetLastError() == 535
            };
            // 离开监听态（连上客户端或监听失败）：立即归还监听名额并唤醒主循环补位。
            guard.release();
            if connected && running.load(Ordering::SeqCst) {
                if let Err(e) = thread::Builder::new()
                    .name("chaosetd-conn".to_string())
                    .spawn(move || {
                        handle_connection(stream, dict, user_dict, fuzzy, traditional, shuangpin);
                    })
                {
                    eprintln!("启动管道连接服务线程失败，已关闭该连接: {e}");
                }
            }
        })
}

pub struct NamedPipeStream {
    handle: windows_sys::Win32::Foundation::HANDLE,
}

impl Read for NamedPipeStream {
    fn read(&mut self, buf: &mut [u8]) -> std::io::Result<usize> {
        use windows_sys::Win32::Storage::FileSystem::ReadFile;
        let mut bytes_read = 0;
        unsafe {
            let ok = ReadFile(
                self.handle,
                buf.as_mut_ptr() as _,
                buf.len() as u32,
                &mut bytes_read,
                std::ptr::null_mut(),
            );
            if ok == 0 {
                let err = std::io::Error::last_os_error();
                if err.raw_os_error() == Some(109) {
                    // ERROR_BROKEN_PIPE: 客户端断开连接
                    return Ok(0);
                }
                return Err(err);
            }
            Ok(bytes_read as usize)
        }
    }
}

impl Write for NamedPipeStream {
    fn write(&mut self, buf: &[u8]) -> std::io::Result<usize> {
        use windows_sys::Win32::Storage::FileSystem::WriteFile;
        let mut bytes_written = 0;
        unsafe {
            let ok = WriteFile(
                self.handle,
                buf.as_ptr() as _,
                buf.len() as u32,
                &mut bytes_written,
                std::ptr::null_mut(),
            );
            if ok == 0 {
                return Err(std::io::Error::last_os_error());
            }
            Ok(bytes_written as usize)
        }
    }

    fn flush(&mut self) -> std::io::Result<()> {
        // Windows 命名管道 WriteFile 同步返回时数据已交由内核管道缓冲；
        // FlushFileBuffers 会阻塞到客户端把字节读空（超时/断连时会把服务线程
        // 卡在同步等待上，客户端 crates/chaoset-ipc 已明文禁止调用它）。
        Ok(())
    }
}

impl Drop for NamedPipeStream {
    fn drop(&mut self) {
        use windows_sys::Win32::Foundation::CloseHandle;
        use windows_sys::Win32::System::Pipes::DisconnectNamedPipe;
        if self.handle != 0 {
            unsafe {
                DisconnectNamedPipe(self.handle);
                CloseHandle(self.handle);
            }
            self.handle = 0;
        }
    }
}

fn create_named_pipe_instance(
    pipe_name: &str,
) -> std::io::Result<windows_sys::Win32::Foundation::HANDLE> {
    use windows_sys::Win32::Foundation::{GetLastError, LocalFree};
    use windows_sys::Win32::Security::Authorization::ConvertStringSecurityDescriptorToSecurityDescriptorW;
    use windows_sys::Win32::Security::SECURITY_ATTRIBUTES;
    // PIPE_ACCESS_DUPLEX 是 FILE_FLAGS_AND_ATTRIBUTES，定义在 Storage::FileSystem
    // （System::Pipes 只有 NAMED_PIPE_MODE 那组常量）；导错模块在 CI 的 Windows
    // 构建里是硬错误，macOS/Linux 因 cfg(windows) 不编译而无法暴露。
    use windows_sys::Win32::Storage::FileSystem::PIPE_ACCESS_DUPLEX;
    use windows_sys::Win32::System::Pipes::{
        CreateNamedPipeW, PIPE_READMODE_BYTE, PIPE_TYPE_BYTE, PIPE_UNLIMITED_INSTANCES, PIPE_WAIT,
    };

    let wide_name: Vec<u16> = pipe_name.encode_utf16().chain(std::iter::once(0)).collect();
    let sid = chaoset_config::paths::default_pipe_name()
        .map_err(|e| std::io::Error::new(std::io::ErrorKind::Other, e))?
        .strip_prefix(r"\\.\pipe\chaoset-")
        .unwrap_or("")
        .to_string();
    let sddl = format!(
        "D:P(A;;GA;;;SY)(A;;GA;;;{})(A;;GRGW;;;S-1-15-2-1)S:(ML;;NW;;;LW)\0",
        sid
    );
    let wide_sddl: Vec<u16> = sddl.encode_utf16().collect();

    let mut sec_desc = std::ptr::null_mut();
    let mut sa = SECURITY_ATTRIBUTES {
        nLength: std::mem::size_of::<SECURITY_ATTRIBUTES>() as u32,
        lpSecurityDescriptor: std::ptr::null_mut(),
        bInheritHandle: 0,
    };

    unsafe {
        if ConvertStringSecurityDescriptorToSecurityDescriptorW(
            wide_sddl.as_ptr(),
            1, // SDDL_REVISION_1
            &mut sec_desc,
            std::ptr::null_mut(),
        ) != 0
        {
            sa.lpSecurityDescriptor = sec_desc;
        }

        let handle = CreateNamedPipeW(
            wide_name.as_ptr(),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            65536,
            65536,
            0,
            &sa,
        );

        if !sec_desc.is_null() {
            LocalFree(sec_desc as _);
        }

        if handle == windows_sys::Win32::Foundation::INVALID_HANDLE_VALUE {
            return Err(std::io::Error::from_raw_os_error(GetLastError() as i32));
        }

        Ok(handle)
    }
}


