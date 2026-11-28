#include "config.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <algorithm>

namespace wt {

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

Config load_config(const std::string& path) {
    std::ifstream in(path);
    if (!in.good()) throw std::runtime_error("cannot open config: " + path);

    Config cfg;
    ServiceConfig* current = nullptr;
    std::string line;
    while (std::getline(in, line)) {
        std::string l = trim(line);
        if (l.empty() || l[0] == '#' || l[0] == ';') continue;
        if (l.front() == '[' && l.back() == ']') {
            std::string section = l.substr(1, l.size() - 2);
            const std::string prefix = "service.";
            if (section.rfind(prefix, 0) == 0) {
                cfg.services.emplace_back();
                current = &cfg.services.back();
                current->name = section.substr(prefix.size());
            } else {
                current = nullptr;
            }
            continue;
        }
        auto pos = l.find('=');
        if (pos == std::string::npos || !current) continue;
        std::string key = trim(l.substr(0, pos));
        std::string val = trim(l.substr(pos + 1));
        if (key == "command") current->command = val;
        else if (key == "check_interval_ms") current->check_interval_ms = std::stoi(val);
        else if (key == "port") current->port = std::stoi(val);
        else if (key == "connect_timeout_ms") current->connect_timeout_ms = std::stoi(val);
        else if (key == "restart_window_sec") current->restart_window_sec = std::stoi(val);
        else if (key == "max_restarts") current->max_restarts = std::stoi(val);
        else if (key == "backoff_base_ms") current->backoff_base_ms = std::stoi(val);
        else if (key == "alert_cmd") current->alert_cmd = val;
    }
    return cfg;
}

} // namespace wt
