use chaoset_engine::{Dictionary, Session, ShuangpinScheme, UserDict};
use std::io::{Read, Write};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
#[cfg(any(windows, test))]
use std::sync::{Condvar, Mutex};
use std::thread;
use std::time::Duration;

#[cfg(windows)]
mod pipe;
#[cfg(windows)]
pub use pipe::run_windows_server;

use crate::ipc::{dispatch, read_message, write_message, Request, Response};

pub struct ServerConfig {
    pub dict: Arc<Dictionary>,
    pub user_dict: Option<Arc<UserDict>>,
    pub fuzzy: bool,
    pub traditional: bool,
    pub shuangpin: Option<ShuangpinScheme>,
}

/// accept 报非 WouldBlock 错误（典型 EMFILE：文件描述符耗尽）或连接线程起不来
/// 后的退避：既不全速空转重试，也不会每圈刷一条日志。
#[cfg(unix)]
const ACCEPT_RETRY_WAIT: Duration = Duration::from_millis(50);

#[cfg(unix)]
pub fn run_unix_server(
    listener: std::os::unix::net::UnixListener,
    config: ServerConfig,
    running: Arc<AtomicBool>,
) -> std::io::Result<()> {
    listener.set_nonblocking(true)?;

    while running.load(Ordering::SeqCst) {
        match listener.accept() {
            Ok((stream, _addr)) => {
                let dict = Arc::clone(&config.dict);
                let user_dict = config.user_dict.clone();
                let fuzzy = config.fuzzy;
                let traditional = config.traditional;
                let shuangpin = config.shuangpin;

                // thread::spawn 起不了线程会在主线程 panic、整个 daemon 退出；
                // Builder::spawn 把它变成 io::Err：只丢这一条连接（stream 随闭包
                // 一起被丢弃、关闭），退避后继续 accept。
                let spawned = thread::Builder::new()
                    .name("chaosetd-conn".to_string())
                    .spawn(move || {
                        let _ = stream.set_nonblocking(false);
                        handle_connection(stream, dict, user_dict, fuzzy, traditional, shuangpin);
                    });
                if let Err(e) = spawned {
                    eprintln!("启动连接线程失败，已关闭该连接: {}", e);
                    thread::sleep(ACCEPT_RETRY_WAIT);
                }
            }
            Err(ref e) if e.kind() == std::io::ErrorKind::WouldBlock => {
                thread::sleep(Duration::from_millis(10));
            }
            Err(e) => {
                if !running.load(Ordering::SeqCst) {
                    break;
                }
                eprintln!("接受连接失败: {}", e);
                thread::sleep(ACCEPT_RETRY_WAIT);
            }
        }
    }
    Ok(())
}

/// 监听池共享状态：`in_flight` 为正在等连接的监听实例数（新建 +1、离开监听态 -1）；
/// `wake` 唤醒主循环补位。不用 `JoinHandle::is_finished` 判在听数：worker 连上后另起
/// 长连接服务线程即退出，原子计数由监听线程离开监听态时精确扣减，长连接不占监听名额。
#[cfg(any(windows, test))]
struct ListenerPoolShared {
    in_flight: std::sync::atomic::AtomicUsize,
    wake: (Mutex<usize>, Condvar),
}

#[cfg(any(windows, test))]
type SharedPool = Arc<ListenerPoolShared>;

/// 常驻监听循环：始终维持 `want` 个等待连接的监听实例；客户端长连接不占监听名额
/// （连接数不受 `want` 限制）。`spawn` 建实例失败只记日志并退避 `retry_wait` 重试。
#[cfg(any(windows, test))]
fn run_listener_pool<F>(
    want: usize,
    running: &AtomicBool,
    idle_wait: Duration,
    retry_wait: Duration,
    mut spawn: F,
) where
    F: FnMut(SharedPool) -> std::io::Result<thread::JoinHandle<()>>,
{
    use std::sync::atomic::AtomicUsize;
    let shared: SharedPool = Arc::new(ListenerPoolShared {
        in_flight: AtomicUsize::new(0),
        wake: (Mutex::new(0), Condvar::new()),
    });
    while running.load(Ordering::SeqCst) {
        let mut spawn_failed = false;
        loop {
            let cur = shared.in_flight.load(Ordering::SeqCst);
            if cur >= want || !running.load(Ordering::SeqCst) {
                break;
            }
            // 先占位 in_flight +1，避免并发补位超额；spawn 失败回滚。
            if shared
                .in_flight
                .compare_exchange(cur, cur + 1, Ordering::SeqCst, Ordering::SeqCst)
                .is_err()
            {
                continue;
            }
            match spawn(Arc::clone(&shared)) {
                Ok(_) => {
                    // 句柄不保留：worker 结束监听时自行扣减 in_flight，内存由 shared Arc 保证。
                }
                Err(e) => {
                    shared.in_flight.fetch_sub(1, Ordering::SeqCst);
                    eprintln!("创建监听实例失败，{}ms 后重试: {e}", retry_wait.as_millis());
                    spawn_failed = true;
                    break;
                }
            }
        }
        if spawn_failed {
            thread::sleep(retry_wait);
            continue;
        }
        // 容量已满：等待补位信号或 idle_wait 到期。
        let (pending, signal) = &shared.wake;
        let guard = pending.lock().unwrap_or_else(|p| p.into_inner());
        if *guard == 0 && running.load(Ordering::SeqCst) {
            let _guard = signal
                .wait_timeout(guard, idle_wait)
                .unwrap_or_else(|p| p.into_inner());
        } else {
            let mut guard = guard;
            *guard = 0;
        }
    }
}

fn handle_connection<S: Read + Write>(
    mut stream: S,
    dict: Arc<Dictionary>,
    user_dict: Option<Arc<UserDict>>,
    fuzzy: bool,
    traditional: bool,
    shuangpin: Option<ShuangpinScheme>,
) {
    let mut session = Session::new(dict, user_dict.clone());
    if fuzzy {
        session.set_fuzzy(true);
    }
    if traditional {
        session.set_traditional(true);
    }
    session.set_shuangpin(shuangpin);

    while let Ok(Some(req)) = read_message::<_, Request>(&mut stream) {
        let started = std::time::Instant::now();
        let (result, error) = match dispatch(&mut session, &user_dict, &req) {
            Ok(val) => (Some(val), None),
            Err(e) => (None, Some(e)),
        };
        let resp = Response {
            id: req.id,
            result,
            error,
        };
        if let Err(e) = write_message(&mut stream, &resp) {
            // 壳侧引擎线程的请求有 200ms 截止，但**读超时不再断开连接**（连接与会话保留，
            // 响应迟到后由壳侧按帧丢弃），所以这里写失败通常是连接真的没了（客户端
            // 退出/断管）。带上方法名与本端处理耗时，日志能直接区分「daemon 处理慢」
            //（耗时大）与「客户端自己断开」（耗时小）（issue #122）。
            eprintln!(
                "ipc 响应写出失败 method={} 本端耗时={:.2}ms: {}",
                req.method,
                started.elapsed().as_secs_f64() * 1000.0,
                e
            );
            break;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::AtomicUsize;

    #[derive(Default)]
    struct Stats {
        spawned: AtomicUsize,
        /// 当前实际处于「监听等待」状态的实例数（模拟 ConnectNamedPipe 阻塞）。
        listening: AtomicUsize,
        long_conns_alive: AtomicUsize,
        peak_listening: AtomicUsize,
    }

    type PoolParams = (usize, Duration, Duration, usize, Duration, Duration, Duration);
    fn run_pool(p: PoolParams) -> (Arc<Stats>, Duration) {
        let (want, idle_wait, retry_wait, fail_first, run_for, accept_after, long_conn_hold) = p;
        let stats = Arc::new(Stats::default());
        let attempts = AtomicUsize::new(0);
        let st_spawn = Arc::clone(&stats);
        let spawn = move |shared: SharedPool| -> std::io::Result<thread::JoinHandle<()>> {
            if attempts.fetch_add(1, Ordering::SeqCst) < fail_first {
                return Err(std::io::Error::other("模拟 CreateNamedPipe 失败"));
            }
            st_spawn.spawned.fetch_add(1, Ordering::SeqCst);
            let listening_now = st_spawn.listening.fetch_add(1, Ordering::SeqCst) + 1;
            st_spawn.peak_listening.fetch_max(listening_now, Ordering::SeqCst);
            let st = Arc::clone(&st_spawn);

            thread::Builder::new()
                .name("sim-listen".into())
                .spawn(move || {
                    thread::sleep(accept_after);
                    // 离开监听：扣减 in_flight 并唤醒主循环补位。
                    st.listening.fetch_sub(1, Ordering::SeqCst);
                    shared.in_flight.fetch_sub(1, Ordering::SeqCst);
                    {
                        let (pending, signal) = &shared.wake;
                        *pending.lock().unwrap_or_else(|p| p.into_inner()) += 1;
                        signal.notify_one();
                    }
                    // 另起长连接服务线程：
                    let st_conn = Arc::clone(&st);
                    thread::Builder::new()
                        .name("sim-conn".into())
                        .spawn(move || {
                            st_conn.long_conns_alive.fetch_add(1, Ordering::SeqCst);
                            thread::sleep(long_conn_hold);
                            st_conn.long_conns_alive.fetch_sub(1, Ordering::SeqCst);
                        })
                        .expect("spawn sim connection");
                })
        };
        let running = Arc::new(AtomicBool::new(true));
        let pool_running = Arc::clone(&running);
        let pool = thread::spawn(move || {
            run_listener_pool(want, &pool_running, idle_wait, retry_wait, spawn)
        });
        thread::sleep(run_for);
        let stopped = std::time::Instant::now();
        running.store(false, Ordering::SeqCst);
        pool.join().expect("监听池线程不应 panic");
        (stats, stopped.elapsed())
    }

    /// 长连接永不关闭时仍持续补位，连接数不受监听池大小限制。
    #[test]
    fn listener_pool_keeps_capacity_with_unbounded_persistent_connections() {
        let (stats, _) = run_pool((8, Duration::from_millis(2000), Duration::from_millis(10), 0, Duration::from_millis(600), Duration::from_millis(20), Duration::from_secs(30)));
        // 给长连接计数一个稳定窗口后再读取（600ms 内每次 20ms 接入 8 个 ≈ 200+ 连接）。
        let spawned = stats.spawned.load(Ordering::SeqCst);
        assert_eq!(
            stats.peak_listening.load(Ordering::SeqCst),
            8,
            "同时在等连接的监听实例峰值不得超过 want"
        );
        assert!(
            spawned >= 40,
            "600ms 内若每 20ms 接入 8 个实例，应持续补位启动远多于 8 个监听实例（证明未被长连接卡死），实际 spawned={spawned}"
        );
        assert!(spawned <= 800, "补位次数异常（疑似忙等循环）：{spawned}");
    }

    /// 建实例失败不退出：退避后重试，直到补满容量。
    #[test]
    fn listener_pool_retries_after_spawn_error() {
        let (stats, _) = run_pool((
            2,
            Duration::from_millis(200),
            Duration::from_millis(20),
            5,
            Duration::from_millis(600),
            Duration::from_millis(10_000),
            Duration::from_secs(10),
        ));
        let spawned = stats.spawned.load(Ordering::SeqCst);
        assert_eq!(stats.listening.load(Ordering::SeqCst), 2, "失败后必须重试并最终恰好补满监听容量");
        assert_eq!(stats.peak_listening.load(Ordering::SeqCst), spawned);
    }

    /// 停止：监听 worker 都还活着（相当于阻塞在等连接）时，监听池也必须在一个
    /// 空闲等待周期内退出，让 daemon 正常收尾。
    #[test]
    fn listener_pool_exits_promptly_when_stopped() {
        let (stats, exit_took) = run_pool((
            4,
            Duration::from_millis(50),
            Duration::from_millis(10),
            0,
            Duration::from_millis(150),
            Duration::from_millis(10_000),
            Duration::from_secs(10),
        ));
        assert_eq!(stats.spawned.load(Ordering::SeqCst), 4);
        assert!(
            exit_took < Duration::from_millis(500),
            "停止后监听池应及时退出，实际 {exit_took:?}（worker 仍在阻塞，不应等它们）"
        );
    }
}
