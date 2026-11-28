#include "monitor.h"
#include <thread>
#include <chrono>
#include <iostream>
#include <algorithm>

namespace wt {

Monitor::Monitor(Config cfg) : cfg_(std::move(cfg)) {
    for (auto& sc : cfg_.services) {
        services_.push_back(std::make_unique<ServiceProcess>(sc));
    }
}

static bool all_resolved(const std::vector<std::unique_ptr<ServiceProcess>>& services) {
    return std::all_of(services.begin(), services.end(), [](const std::unique_ptr<ServiceProcess>& s) {
        return s->state() == HealthState::GAVE_UP;
    });
}

void Monitor::run_forever() {
    for (auto& s : services_) s->start();
    int min_interval = 200;
    for (auto& sc : cfg_.services) min_interval = std::min(min_interval, sc.check_interval_ms);
    if (min_interval <= 0) min_interval = 200;

    while (true) {
        for (auto& s : services_) s->tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(min_interval));
    }
}

void Monitor::run_for(int seconds) {
    for (auto& s : services_) s->start();
    int min_interval = 200;
    for (auto& sc : cfg_.services) min_interval = std::min(min_interval, sc.check_interval_ms);
    if (min_interval <= 0) min_interval = 200;

    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (std::chrono::steady_clock::now() < deadline) {
        for (auto& s : services_) s->tick();
        if (all_resolved(services_)) {
            std::cout << "[watchtower] all services have given up; stopping early.\n";
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(min_interval));
    }
}

} // namespace wt
