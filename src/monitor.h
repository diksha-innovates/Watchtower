#pragma once
#include "config.h"
#include "service.h"
#include <vector>
#include <memory>

namespace wt {

class Monitor {
public:
    explicit Monitor(Config cfg);
    void run_forever();
    void run_for(int seconds); // used by demo / tests: run a bounded loop

private:
    Config cfg_;
    std::vector<std::unique_ptr<ServiceProcess>> services_;
};

} // namespace wt
