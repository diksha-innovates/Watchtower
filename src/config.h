#pragma once
#include <string>
#include <vector>

namespace wt {

struct ServiceConfig {
    std::string name;
    std::string command;          // launch command (shell string)
    int check_interval_ms = 1000; // how often to health-check
    int port = 0;                 // 0 = no TCP check, else check localhost:port
    int connect_timeout_ms = 500;
    int restart_window_sec = 60;  // sliding window for counting restarts
    int max_restarts = 3;         // max restarts allowed within window
    int backoff_base_ms = 500;    // exponential backoff base
    std::string alert_cmd;        // shell command run (with {name} substituted) on give-up
};

struct Config {
    std::vector<ServiceConfig> services;
};

// Parses a simple INI-style config:
//   [service.<name>]
//   command=...
//   check_interval_ms=...
//   port=...
//   restart_window_sec=...
//   max_restarts=...
//   backoff_base_ms=...
//   alert_cmd=...
Config load_config(const std::string& path);

} // namespace wt
