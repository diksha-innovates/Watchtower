#include "service.h"
#include <unistd.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <ctime>
#include <sys/select.h>
#include <algorithm>
#include <cerrno>

namespace wt {

static std::string now_str() {
    std::time_t t = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
    return buf;
}

ServiceProcess::ServiceProcess(ServiceConfig cfg) : cfg_(std::move(cfg)) {}

void ServiceProcess::start() {
    pid_t pid = fork();
    if (pid < 0) {
        std::cerr << "[watchtower] fork failed for " << cfg_.name << "\n";
        state_ = HealthState::DEAD;
        return;
    }
    if (pid == 0) {
        // Child: exec via shell so `command` can be any shell command line.
        execl("/bin/sh", "sh", "-c", cfg_.command.c_str(), nullptr);
        _exit(127); // execl failed
    }
    pid_ = pid;
    state_ = HealthState::RUNNING;
    std::cout << "[watchtower] " << now_str() << " started '" << cfg_.name
               << "' pid=" << pid_ << "\n";
}

bool ServiceProcess::is_alive() const {
    if (pid_ <= 0) return false;
    // Reap if it has exited (non-blocking), update nothing here, just check.
    int status = 0;
    pid_t r = waitpid(pid_, &status, WNOHANG);
    if (r == 0) return true;          // still running
    return false;                      // r == pid_ (exited) or r == -1 (gone)
}

bool ServiceProcess::port_responds() const {
    if (cfg_.port == 0) return true;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;

    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(cfg_.port));
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    int rc = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    bool ok = false;
    if (rc == 0) {
        ok = true;
    } else if (errno == EINPROGRESS) {
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(fd, &wfds);
        timeval tv{};
        tv.tv_sec = cfg_.connect_timeout_ms / 1000;
        tv.tv_usec = (cfg_.connect_timeout_ms % 1000) * 1000;
        if (select(fd + 1, nullptr, &wfds, nullptr, &tv) > 0) {
            int err = 0;
            socklen_t len = sizeof(err);
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
            ok = (err == 0);
        }
    }
    close(fd);
    return ok;
}

bool ServiceProcess::healthy() const {
    return is_alive() && port_responds();
}

void ServiceProcess::prune_window() {
    auto cutoff = std::chrono::steady_clock::now() - std::chrono::seconds(cfg_.restart_window_sec);
    while (!restart_times_.empty() && restart_times_.front() < cutoff) {
        restart_times_.pop_front();
    }
}

void ServiceProcess::fire_alert(const std::string& reason) {
    std::string cmd = cfg_.alert_cmd;
    size_t pos;
    while ((pos = cmd.find("{name}")) != std::string::npos) {
        cmd.replace(pos, 6, cfg_.name);
    }
    while ((pos = cmd.find("{reason}")) != std::string::npos) {
        cmd.replace(pos, 8, reason);
    }
    std::cout << "[watchtower] " << now_str() << " ALERT for '" << cfg_.name
               << "': " << reason << "\n";
    if (!cmd.empty()) {
        int rc = std::system(cmd.c_str());
        (void)rc;
    }
}

void ServiceProcess::tick() {
    if (state_ == HealthState::GAVE_UP) return;

    prune_window();

    auto now = std::chrono::steady_clock::now();

    if (state_ == HealthState::DEAD) {
        // Waiting out a backoff window before restart attempt.
        if (backoff_pending_ && now < next_restart_allowed_) return;

        if (restart_count_in_window() >= cfg_.max_restarts) {
            state_ = HealthState::GAVE_UP;
            fire_alert("exceeded restart budget (" + std::to_string(cfg_.max_restarts) +
                       " restarts in " + std::to_string(cfg_.restart_window_sec) + "s)");
            return;
        }

        int attempt = restart_count_in_window(); // 0-indexed for this attempt
        int backoff_ms = cfg_.backoff_base_ms * (1 << std::min(attempt, 6));
        std::cout << "[watchtower] " << now_str() << " restarting '" << cfg_.name
                   << "' (attempt " << (attempt + 1) << "/" << cfg_.max_restarts
                   << ", backoff was " << backoff_ms << "ms)\n";
        restart_times_.push_back(now);
        backoff_pending_ = false;
        start();
        return;
    }

    // state_ == RUNNING: check health.
    if (!healthy()) {
        std::cout << "[watchtower] " << now_str() << " '" << cfg_.name
                   << "' (pid=" << pid_ << ") is DOWN\n";
        state_ = HealthState::DEAD;
        int attempt = restart_count_in_window();
        int backoff_ms = cfg_.backoff_base_ms * (1 << std::min(attempt, 6));
        next_restart_allowed_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(backoff_ms);
        backoff_pending_ = true;
    }
}

} // namespace wt
