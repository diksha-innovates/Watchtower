#pragma once
#include "config.h"
#include <deque>
#include <chrono>
#include <sys/types.h>

namespace wt {

enum class HealthState { RUNNING, DEAD, GAVE_UP };

// Tracks one supervised process: launching it, checking liveness/port,
// and enforcing a restart-budget-with-backoff policy.
class ServiceProcess {
public:
    explicit ServiceProcess(ServiceConfig cfg);

    void start();                  // fork/exec the command
    bool is_alive() const;         // is the tracked pid still running?
    bool port_responds() const;    // if port configured, does it accept a TCP connect?
    bool healthy() const;          // alive && (no port configured || port_responds())

    // Call periodically. Handles detecting death, restart-with-backoff,
    // and giving up + firing the alert hook once the restart budget within
    // restart_window_sec is exhausted.
    void tick();

    HealthState state() const { return state_; }
    pid_t pid() const { return pid_; }
    const std::string& name() const { return cfg_.name; }
    int restart_count_in_window() const { return static_cast<int>(restart_times_.size()); }

private:
    ServiceConfig cfg_;
    pid_t pid_ = -1;
    HealthState state_ = HealthState::DEAD;
    std::deque<std::chrono::steady_clock::time_point> restart_times_;
    std::chrono::steady_clock::time_point next_restart_allowed_;
    bool backoff_pending_ = false;

    void prune_window();
    void fire_alert(const std::string& reason);
};

} // namespace wt
