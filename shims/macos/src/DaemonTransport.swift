import Foundation
import os

func daemonPollReadable(dataEvents: Int16, wakeEvents: Int16) -> Bool {
    wakeEvents == 0 && (dataEvents & Int16(POLLNVAL)) == 0
        && (dataEvents & Int16(POLLIN | POLLHUP | POLLERR)) != 0
}

// DaemonTransport.swift：chaosetd 的 Unix socket 传输层（连接/帧读写/重连/懒启动）。
//
// 从 EngineClient.swift 拆出（2026-11-06 架构拆分，纯移动、行为零改动）。
// 协议与 Go 侧 ipc 包一致：4 字节大端长度 + JSON 载荷（上限 1 MiB），
// 请求 {"id","method","params"}，响应 {"id","result","error"}。
// 对外 API（组词/学习数据/联想）与响应解析见 EngineClient.swift。

final class DaemonTransport {
    private var fd: Int32 = -1
    private var nextID: UInt64 = 0
    private(set) var connGeneration: UInt64 = 0
    /// 上一次 callOnce 失败是否属于传输/协议层故障（区别于 daemon 正常返回的 JSON 业务错误）。
    private(set) var lastFailureWasTransportError = false
    /// 已放弃但响应可能迟到、尚留在 socket 缓冲里的响应个数（一次一问一答，
    /// 正常只有 0 或 1）。读超时**不断连**时用它记账，下次请求前按帧长丢弃。
    private var staleResponses = 0
    /// 上一次 readAll 失败是否只是「等到截止仍无数据」（区别于 EOF / I/O 错误）。
    private var lastReadTimedOut = false
    private var lastFailAt: TimeInterval = 0
    private let cooldown: TimeInterval = 1.0 // 连不上时的重试冷却，避免每次击键都白连
    // 懒启动 daemon 的节流时间戳与间隔。必须与 lastFailAt 的 1s 连接冷却分开：
    // daemon 缺失时每次击键都会连接失败，若复用同一时间戳就会每键 fork 一个
    // 进程。5s 足够让刚拉起的 daemon 加载完词库（实测约 100ms）并被下一次
    // 按键连上，又不会在 daemon 永久不可用时频繁产生进程。
    private var lastSpawnAt: TimeInterval = 0
    private let spawnCooldown: TimeInterval = 5.0
    private let socketPath: String
    /// 异步管线开启无界读取（poll 等待数据或 abort 唤醒，不使用 250ms 读超时）。
    private let unboundedRead: Bool
    private let abortLock = NSLock()
    private var aborted = false
    private var wakeReadFd: Int32 = -1
    private var wakeWriteFd: Int32 = -1

    // 壳侧 IPC 失败日志：macOS 输入法进程没有控制台，daemon 日志也看不到
    // 「壳为什么降级成英文」。用统一日志（Console.app / log show）记录，且
    // 2 秒内只记一条，避免 daemon 故障时每次击键都写日志影响输入延迟。
    private let logger = Logger(subsystem: "ime.chaoset.inputmethod", category: "ipc")
    private var lastFailureLogAt: TimeInterval = 0

    func logFailure(_ message: @autoclosure () -> String) {
        let now = Date().timeIntervalSince1970
        guard now - lastFailureLogAt >= 2 else { return }
        lastFailureLogAt = now
        let text = message()
        logger.error("\(text, privacy: .public)")
    }

    init(socketPath: String, unboundedRead: Bool = false) {
        self.socketPath = socketPath
        self.unboundedRead = unboundedRead
        if unboundedRead {
            var fds: [Int32] = [-1, -1]
            if Darwin.pipe(&fds) == 0 {
                for pfd in fds {
                    let fl = fcntl(pfd, F_GETFL, 0)
                    _ = fcntl(pfd, F_SETFL, fl | O_NONBLOCK)
                }
                wakeReadFd = fds[0]
                wakeWriteFd = fds[1]
            }
        }
    }

    deinit {
        abort()
        disconnect()
        if wakeReadFd >= 0 { Darwin.close(wakeReadFd) }
        if wakeWriteFd >= 0 { Darwin.close(wakeWriteFd) }
    }

    private var isAborted: Bool {
        abortLock.lock(); defer { abortLock.unlock() }
        return aborted
    }

    /// 唤醒正在 poll 等待的阻塞读取（EnginePipeline 析构停机时调用）。
    func abort() {
        abortLock.lock()
        let already = aborted
        aborted = true
        let wfd = wakeWriteFd
        abortLock.unlock()
        if !already && wfd >= 0 {
            var b: UInt8 = 1
            _ = Darwin.write(wfd, &b, 1)
        }
    }

    /// 连接快照（引擎线程查询；fd >= 0 即有连接）。
    var isConnected: Bool { fd >= 0 }

    /// 预热连接：复用 connectIfNeeded（必要时懒启动 daemon）。
    /// 只在引擎线程调用；不做任何组词请求。
    func warmUp() -> Bool { connectIfNeeded() }

    func disconnect() {
        if fd >= 0 {
            Darwin.close(fd)
            fd = -1
        }
        // 连接断开后待丢的迟到帧已不可达；不清零会让下一次干净连接误把正常响应
        // 当成 stale 丢掉，同时清掉读超时标记避免残留到下次连接。
        staleResponses = 0
        lastReadTimedOut = false
    }

    private func connectIfNeeded() -> Bool {
        if fd >= 0 { return true }
        let now = Date().timeIntervalSince1970
        if now - lastFailAt < cooldown { return false }
        if connectOnce(now: now) { return true }
        // 确实没连上：daemon 可能根本没在运行（LaunchAgent 缺失 / 被 bootout /
        // 崩溃后没人拉起）。补一次懒启动；本次按键仍按英文透传，下次按键在
        // 1s 冷却后重连，自然接上刚拉起的 daemon。
        spawnDaemonIfNeeded()
        return false
    }

    // connectOnce 执行一次真实的非阻塞连接尝试：成功时把 fd 置为已连接的
    // 套接字，失败时更新 lastFailAt 并记日志。任何路径都不等待 daemon 就绪。
    private func connectOnce(now: TimeInterval) -> Bool {
        let sock = socket(AF_UNIX, SOCK_STREAM, 0)
        guard sock >= 0 else {
            lastFailAt = now
            logFailure("socket(AF_UNIX) 创建失败 errno=\(errno)")
            return false
        }
        // daemon 在写入途中消失时不能触发 SIGPIPE：否则整个输入法进程会被信号杀死
        //（macOS 没有 MSG_NOSIGNAL，BSD 的做法是给套接字设 SO_NOSIGPIPE）。
        var nosigpipe: Int32 = 1
        // 必须检查返回值：设置失败时，daemon 若在我们写入途中消失，write 会触发
        // SIGPIPE 直接把整个输入法进程杀掉（默认动作），表现为「打着字输入法突然
        // 没了」。失败就放弃这次连接，下次按键再试（2026-10-26 审查发现）。
        if setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, &nosigpipe,
                      socklen_t(MemoryLayout<Int32>.size)) != 0 {
            let err = errno
            Darwin.close(sock)
            lastFailAt = now
            logFailure("SO_NOSIGPIPE 设置失败 errno=\(err)")
            return false
        }

        // 写超时保底 250ms；有界模式保留 250ms 读超时，异步引擎管线启用 unboundedRead 后
        // 由 poll 等待真实响应或 abort 唤醒，不再因慢请求硬超时断连/丢组词。
        var tv = timeval(tv_sec: 0, tv_usec: 250_000) // 250ms
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, socklen_t(MemoryLayout<timeval>.size))
        if !unboundedRead {
            setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, socklen_t(MemoryLayout<timeval>.size))
        }

        var addr = sockaddr_un()
        addr.sun_family = sa_family_t(AF_UNIX)
        let pathBytes = Array(socketPath.utf8)
        guard pathBytes.count < MemoryLayout.size(ofValue: addr.sun_path) else {
            Darwin.close(sock)
            lastFailAt = now
            logFailure("socket 路径过长（\(pathBytes.count) 字节）")
            return false
        }
        withUnsafeMutableBytes(of: &addr.sun_path) { dest in
            dest.copyBytes(from: pathBytes)
        }

        // 设置非阻塞模式，防止 connect 在主线程上挂起
        let flags = fcntl(sock, F_GETFL, 0)
        _ = fcntl(sock, F_SETFL, flags | O_NONBLOCK)

        let result = withUnsafePointer(to: &addr) { ptr in
            ptr.withMemoryRebound(to: sockaddr.self, capacity: 1) { sa in
                Darwin.connect(sock, sa, socklen_t(MemoryLayout<sockaddr_un>.size))
            }
        }
        if result != 0 {
            let err = errno
            if err == EINPROGRESS {
                var pfd = pollfd(fd: sock, events: Int16(POLLOUT), revents: 0)
                let pollRes = poll(&pfd, 1, 20) // 20ms 超短超时
                if pollRes <= 0 || (pfd.revents & Int16(POLLOUT)) == 0 {
                    let pollErr = errno
                    Darwin.close(sock)
                    lastFailAt = now
                    logFailure("connect 超时/未就绪 poll=\(pollRes) errno=\(pollErr)")
                    return false
                }
                var sockErr: Int32 = 0
                var errLen = socklen_t(MemoryLayout<Int32>.size)
                if getsockopt(sock, SOL_SOCKET, SO_ERROR, &sockErr, &errLen) != 0 || sockErr != 0 {
                    let getErr = errno
                    Darwin.close(sock)
                    lastFailAt = now
                    logFailure("connect SO_ERROR 失败 errno=\(getErr) sockErr=\(sockErr)")
                    return false
                }
            } else {
                Darwin.close(sock)
                lastFailAt = now
                logFailure("connect 失败 errno=\(err) socket=\(socketPath)")
                return false
            }
        }
        // 连上后恢复常规模式（受上面设置的 SO_RCVTIMEO/SO_SNDTIMEO 250ms 保护）
        _ = fcntl(sock, F_SETFL, flags)
        fd = sock
        connGeneration &+= 1
        if lastFailureLogAt != 0 {
            logger.info("daemon 连接已恢复")
            lastFailureLogAt = 0
        }
        return true
    }

    // 懒启动 daemon：优先交给 LaunchAgent。直接 fork 的实例会先拿到
    // `<socket>.lock`，launchd 的 KeepAlive 实例抢锁失败后每 ~10s 重试一次，
    // 形成永久重启循环（现网实测 runs>35000、日志>8MB）。job 已加载时只用
    // `launchctl kickstart` 让 launchd 成为唯一 owner；只有 LaunchAgent 不存在
    // （开发态/绿色包）才回退直接启动。启动后立即返回，不等待 daemon 就绪。
    private func spawnDaemonIfNeeded() {
        let now = Date().timeIntervalSince1970
        guard now - lastSpawnAt >= spawnCooldown else { return }
        // 先记账再启动：即使 run() 抛错（chaosetd 缺失/无执行权限）也照样节流，
        // 避免 daemon 没部署时每个按键都尝试 fork 一次。
        lastSpawnAt = now
        if kickstartLaunchAgentIfLoaded() { return }
        guard let resourcePath = Bundle.main.resourcePath else {
            logFailure("懒启动 daemon 失败：Bundle.main.resourcePath 不可用")
            return
        }
        // 用户数据目录与 LaunchAgent 的 SUPPORT 同一口径（install.sh 里
        // SUPPORT="$HOME/Library/Application Support/chaoset"）：两种启动方式
        // 必须读写同一份词库/用户词典/日志，否则会各写一套。套接字不另算，
        // 复用 EngineClient 的 socketPath（支持 CHAOSET_SOCKET 覆盖）。
        let support = NSHomeDirectory() + "/Library/Application Support/chaoset"
        let daemon = resourcePath + "/chaosetd"
        let process = Process()
        process.executableURL = URL(fileURLWithPath: daemon)
        // 参数顺序与 LaunchAgent 的 ProgramArguments 保持一致。
        process.arguments = [
            "-socket", socketPath,
            "-dict", support + "/dict.tsv",
            "-userdict", support + "/userdict.json",
            "-log", support + "/chaosetd.log",
        ]
        do {
            try process.run()
            // OSLog 的 \(值, privacy: .public) 是 autoclosure，闭包内引用实例属性
            // 必须显式写 self.，否则 swiftc 报「requires explicit use of 'self'」。
            logger.info("chaosetd 懒启动已发起（无 LaunchAgent，直接 spawn）path=\(daemon, privacy: .public) socket=\(self.socketPath, privacy: .public)")
        } catch {
            logFailure("懒启动 daemon 失败 path=\(daemon) error=\(error.localizedDescription)")
        }
    }

    /// 若 LaunchAgent 已加载，用 `launchctl kickstart` 让 launchd 拉起 daemon。
    ///
    /// 返回 true 表示「已交给 launchd」，调用方不能再直接 spawn；返回 false
    /// 表示 job 不存在（开发态/绿色包），调用方走直接启动回退。
    private func kickstartLaunchAgentIfLoaded() -> Bool {
        let domain = "gui/\(getuid())"
        let label = "ime.chaoset.daemon"
        let probe = Process()
        probe.executableURL = URL(fileURLWithPath: "/bin/launchctl")
        probe.arguments = ["print", "\(domain)/\(label)"]
        probe.standardOutput = FileHandle.nullDevice
        probe.standardError = FileHandle.nullDevice
        do {
            try probe.run()
            probe.waitUntilExit()
        } catch {
            return false
        }
        guard probe.terminationStatus == 0 else { return false }
        let kick = Process()
        kick.executableURL = URL(fileURLWithPath: "/bin/launchctl")
        // 不用 -k：daemon 可能只是暂时连不上，-k 会额外杀掉仍在写学习数据的实例。
        kick.arguments = ["kickstart", "\(domain)/\(label)"]
        kick.standardOutput = FileHandle.nullDevice
        kick.standardError = FileHandle.nullDevice
        do {
            try kick.run()
            kick.waitUntilExit()
        } catch {
            logFailure("launchctl kickstart 失败: \(error.localizedDescription)")
            return true
        }
        if kick.terminationStatus == 0 {
            logger.info("已通过 launchd kickstart 拉起 chaosetd")
        } else {
            logFailure("launchctl kickstart 退出码 \(kick.terminationStatus)，等待下次重试")
        }
        return true
    }

    private func writeAll(_ bytes: [UInt8]) -> Bool {
        var off = 0
        while off < bytes.count {
            let n = bytes.withUnsafeBufferPointer { buf in
                Darwin.send(fd, buf.baseAddress! + off, bytes.count - off, 0)
            }
            if n < 0, errno == EINTR {
                continue  // 被信号打断：连接没坏，重发剩余字节（readAll 同样处理）
            }
            guard n > 0 else {
                logFailure("IPC send 失败 errno=\(errno) fd=\(fd)")
                return false
            }
            off += n
        }
        return true
    }

    /// 读满 count 字节。失败返回 nil，区分两种性质（调用方据此决定是否断连）：
    ///   * `lastReadTimedOut = true`：等到 SO_RCVTIMEO 仍无数据——**连接没坏**，
    ///     daemon 只是算得慢，响应会迟到；保留连接 + 记账，下次请求前丢弃迟到响应。
    ///   * `lastReadTimedOut = false`：对端关闭（n == 0）或真错误，必须断连。
    private func readAll(_ count: Int) -> [UInt8]? {
        lastReadTimedOut = false
        var out = [UInt8](repeating: 0, count: count)
        var off = 0
        while off < count {
            if isAborted { return nil }
            if unboundedRead {
                var pfds: [pollfd] = [pollfd(fd: fd, events: Int16(POLLIN), revents: 0)]
                if wakeReadFd >= 0 {
                    pfds.append(pollfd(fd: wakeReadFd, events: Int16(POLLIN), revents: 0))
                }
                let pr = pfds.withUnsafeMutableBufferPointer { buf in
                    poll(buf.baseAddress, nfds_t(buf.count), -1)
                }
                if pr < 0 {
                    if errno == EINTR { continue }
                    logFailure("IPC poll 失败 errno=\(errno) fd=\(fd)")
                    return nil
                }
                let wakeEvents = pfds.count > 1 ? pfds[1].revents : 0
                let dataEvents = pfds[0].revents
                // POLLNVAL/未知事件绝不 continue：poll 会立即重复返回，空转吃满一个核。
                if !daemonPollReadable(dataEvents: dataEvents, wakeEvents: wakeEvents) {
                    logFailure("IPC poll 返回非预期事件 data=\(dataEvents) wake=\(wakeEvents) fd=\(fd)")
                    return nil
                }
            }
            let n = out.withUnsafeMutableBufferPointer { buf in
                Darwin.recv(fd, buf.baseAddress! + off, count - off, 0)
            }
            if n < 0 {
                if errno == EINTR { continue }
                if errno == EAGAIN || errno == EWOULDBLOCK {
                    // **只有「一个字节都没读到」的超时才能保留连接**（有界模式用；异步管线不设 SO_RCVTIMEO）。
                    lastReadTimedOut = (off == 0)
                    if off == 0 {
                        logFailure("IPC recv 超时（干净，保留连接）fd=\(fd)")
                    } else {
                        logFailure("IPC recv 超时且已部分读取 \(off) 字节（字节流已错位，断开）fd=\(fd)")
                    }
                    return nil
                }
            }
            guard n > 0 else {
                logFailure("IPC recv 失败/EOF errno=\(errno) fd=\(fd)")
                return nil
            }
            off += n
        }
        return out
    }

    /// 丢弃一个迟到的响应（按帧长整帧读掉，不看 id——它对应的请求已放弃）。
    /// 读不到就保持计数、下次再试；帧长非法说明流已错位，断连。
    private func drainStaleResponse() {
        guard staleResponses > 0 else { return }
        guard let head = readAll(4) else {
            // 读超时：迟到帧还没到，保持计数、下次再试（本次请求的响应循环会
            // 兜住「发出后才到」的时序）；真断/EOF：待丢帧随连接消失，计数清零，
            // 否则下一次干净连接会一直等一个永远不会来的旧帧。
            if !lastReadTimedOut { staleResponses = 0 }
            return
        }
        let size = Int(head[0]) << 24 | Int(head[1]) << 16 | Int(head[2]) << 8 | Int(head[3])
        guard size > 0, size <= (1 << 20), readAll(size) != nil else {
            logFailure("IPC 迟到帧无法对齐，断开重连")
            disconnect()
            return
        }
        staleResponses -= 1
    }

    func callOnce(method: String, params: [String: Any]) -> [String: Any]? {
        lastFailureWasTransportError = false
        guard !isAborted else {
            lastFailureWasTransportError = true
            return nil
        }
        guard connectIfNeeded() else {
            lastFailureWasTransportError = true
            return nil
        }
        // 上一次读超时留下的迟到响应：先按帧长丢弃，避免被当成本次响应。
        drainStaleResponse()
        nextID += 1
        let reqID = nextID
        var req: [String: Any] = ["id": reqID, "method": method]
        if !params.isEmpty { req["params"] = params }
        guard let payload = try? JSONSerialization.data(withJSONObject: req) else {
            logFailure("IPC 请求序列化失败 method=\(method)")
            lastFailureWasTransportError = true
            return nil
        }

        let len = payload.count
        let header: [UInt8] = [
            UInt8((len >> 24) & 0xFF), UInt8((len >> 16) & 0xFF),
            UInt8((len >> 8) & 0xFF), UInt8(len & 0xFF),
        ]
        guard writeAll(header + [UInt8](payload)) else {
            // 写失败（含写超时）：请求帧可能只写了一半，字节流无法再对齐 → 断连。
            logFailure("IPC 帧头写入失败 method=\(method)")
            disconnect()
            lastFailureWasTransportError = true
            return nil
        }
        // 读响应。正常情况下第一帧就是本次响应；但上一次读超时留下的迟到响应可能
        // 在 drainStaleResponse 时还没到（drain 自己也超时），直到本次请求发出后
        // 才到达——它会排在本帧前面。此时按 staleResponses 计数丢弃并继续读，不能
        // 把旧帧当成本次响应；计数为 0 的 id 错位才是真正的协议错位，仍断连。
        var response: [String: Any]?
        while true {
            guard let headBytes = readAll(4) else {
                if lastReadTimedOut && staleResponses < 2 {
                    // 读超时：请求已完整发出，daemon 只是慢。保留连接与会话（daemon 的
                    // Session 原地保留，下一键就是正常增量输入），把这次响应记为迟到
                    // 待丢；本次返回 nil 由调用方按「超时」处理（不是 fail-open）。
                    staleResponses += 1
                    logFailure("IPC 响应超时，保留连接待下次丢弃 method=\(method)")
                    lastFailureWasTransportError = true
                    return nil
                }
                logFailure("IPC 帧头读取失败 method=\(method)")
                disconnect()
                lastFailureWasTransportError = true
                return nil
            }
            let size = Int(headBytes[0]) << 24 | Int(headBytes[1]) << 16 | Int(headBytes[2]) << 8 | Int(headBytes[3])
            guard size > 0, size <= (1 << 20), let body = readAll(size),
                  let resp = try? JSONSerialization.jsonObject(with: Data(body)) as? [String: Any] else {
                logFailure("IPC 响应帧无效 method=\(method) size=\(size)")
                disconnect()
                lastFailureWasTransportError = true
                return nil
            }
            // 响应 id 必须与本次请求一致。
            //
            // 协议规定请求/响应经 id 关联（见 Go 侧 ipc/protocol.go）。当前是实现
            // 全串行的一问一答，理论上不会错位；但一旦将来引入并发或连接复用，
            // 不校验就会把**别的请求的结果当成本次的**——在输入法里就是上屏错字。
            // 迟到的旧响应是唯一允许的 id 不匹配，按 staleResponses 计数丢弃；
            // 其余错位立即断开重连，让下一次按键走干净路径。
            guard let respID = resp["id"] as? UInt64, respID == reqID else {
                if staleResponses > 0 {
                    staleResponses -= 1  // 预清理时还没到、现在才到的旧响应
                    continue
                }
                logFailure("IPC 响应 id 不匹配 method=\(method) req=\(reqID)")
                disconnect()
                lastFailureWasTransportError = true
                return nil
            }
            response = resp
            break
        }
        guard let resp = response else { return nil }
        if let error = resp["error"] as? String {
            logFailure("daemon 业务错误 method=\(method): \(error)")
            lastFailureWasTransportError = false
            return nil
        }
        return resp["result"] as? [String: Any] ?? [:]
    }

    /// 上一次 callOnce 失败是否只是「等满 SO_RCVTIMEO 仍没有响应」。
    ///
    /// 读超时**不代表 daemon 没处理**——请求可能已经执行、只是响应迟到。对 `input`
    /// 这类增量写会话的方法，超时后原样重发会把同一段输入追加两次（预编辑变成
    /// "aa"、上屏错字）；调用方必须改成「全量重建」（resetComposition + input(完整串)）。
    var lastFailureWasReadTimeout: Bool { lastReadTimedOut }

    /// 重试前清零连接冷却（EngineClient.call 的网络重试用；语义同旧 lastFailAt = 0）。
    func resetFailureCooldown() {
        lastFailAt = 0
    }
}
