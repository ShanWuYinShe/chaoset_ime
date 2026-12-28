#include "daemon.hpp"

#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

bool tempSocketPath(std::string* out) {
    char buf[] = "/tmp/chaoset-connect-test-XXXXXX";
    const int fd = ::mkstemp(buf);
    if (fd < 0) return false;
    ::close(fd);
    ::unlink(buf);
    *out = buf;
    return out->size() < sizeof(sockaddr_un::sun_path);
}

void fillAddr(sockaddr_un* addr, const std::string& path) {
    std::memset(addr, 0, sizeof(*addr));
    addr->sun_family = AF_UNIX;
    std::strncpy(addr->sun_path, path.c_str(), sizeof(addr->sun_path) - 1);
}

int makeListener(const sockaddr_un& addr, int backlog) {
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    if (::bind(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0 ||
        ::listen(fd, backlog) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

bool waitExit(pid_t pid, int timeoutMs, int* status) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        const pid_t r = ::waitpid(pid, status, WNOHANG);
        if (r == pid) return true;
        if (r < 0) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

bool runConnectChild(const std::string& path, bool expectSuccess, const char* label) {
    const pid_t pid = ::fork();
    if (pid < 0) {
        std::fprintf(stderr, "FAIL: fork 失败（%s）\n", label);
        return false;
    }
    if (pid == 0) {
        chaoset::UnixTransport transport(path);
        const bool ok = transport.connectSocket();
        _exit(ok == expectSuccess ? 0 : 2);
    }
    int status = 0;
    if (!waitExit(pid, 500, &status)) {
        ::kill(pid, SIGKILL);
        ::waitpid(pid, &status, 0);
        std::fprintf(stderr, "FAIL: %s 在 500ms 内未返回——connectSocket 仍会阻塞主循环\n", label);
        return false;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        std::fprintf(stderr, "FAIL: %s 返回值不符（status=%d）\n", label, status);
        return false;
    }
    return true;
}

}  // namespace

int main() {
    std::string path;
    if (!tempSocketPath(&path)) {
        std::fprintf(stderr, "FAIL: 无法创建临时 socket 路径\n");
        return 1;
    }

    sockaddr_un addr {};
    fillAddr(&addr, path);
    const int listener = makeListener(addr, 0);
    if (listener < 0) {
        std::fprintf(stderr, "FAIL: 创建监听 socket 失败: %s\n", std::strerror(errno));
        ::unlink(path.c_str());
        return 1;
    }

    // 用非阻塞客户端填满 accept backlog；下一个 connect 在阻塞模式下会挂住。
    std::vector<int> fillers;
    bool full = false;
    for (int i = 0; i < 128; ++i) {
        const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
        if (fd < 0) break;
        if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
            fillers.push_back(fd);
            continue;
        }
        if (errno == EINPROGRESS || errno == EAGAIN || errno == EWOULDBLOCK) {
            full = true;
            ::close(fd);
            break;
        }
        ::close(fd);
    }
    if (!full) {
        std::fprintf(stderr, "FAIL: 未能填满 Unix socket backlog\n");
        for (int fd : fillers) ::close(fd);
        ::close(listener);
        ::unlink(path.c_str());
        return 1;
    }

    bool ok = runConnectChild(path, false, "满 backlog 非阻塞探测");
    for (int fd : fillers) ::close(fd);
    fillers.clear();
    ::close(listener);
    ::unlink(path.c_str());

    // 重新绑一个干净 listener，确认 O_NONBLOCK 只在 connect 期间生效且成功路径正常。
    const int normalListener = makeListener(addr, 8);
    if (normalListener < 0) {
        std::fprintf(stderr, "FAIL: 重建监听 socket 失败: %s\n", std::strerror(errno));
        ::unlink(path.c_str());
        return 1;
    }
    ok = runConnectChild(path, true, "正常连接探测") && ok;

    ::close(normalListener);
    ::unlink(path.c_str());
    if (!ok) return 1;
    std::printf("PASS: 满 backlog 下 connectSocket 立即返回，正常连接可成功\n");
    return 0;
}
