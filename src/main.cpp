#include "config.h"
#include "monitor.h"
#include <iostream>
#include <cstdlib>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: watchtower <config.ini> [--seconds N]\n";
        return 1;
    }
    std::string config_path = argv[1];
    int run_seconds = 0; // 0 = run forever
    for (int i = 2; i < argc; i++) {
        if (std::string(argv[i]) == "--seconds" && i + 1 < argc) {
            run_seconds = std::atoi(argv[++i]);
        }
    }

    try {
        wt::Config cfg = wt::load_config(config_path);
        if (cfg.services.empty()) {
            std::cerr << "no [service.*] sections found in " << config_path << "\n";
            return 1;
        }
        std::cout << "[watchtower] loaded " << cfg.services.size() << " service(s) from "
                   << config_path << "\n";
        wt::Monitor mon(std::move(cfg));
        if (run_seconds > 0) {
            mon.run_for(run_seconds);
        } else {
            mon.run_forever();
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
