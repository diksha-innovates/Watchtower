# Watchtower

A small systemd-style health-monitor daemon in C++17: it launches and
watches processes, restarts them with exponential backoff when they crash,
and fires an alert hook once a service exceeds its restart budget.

## Problem it solves

Supervisors like `systemd`, `supervisord`, or `monit` are great, but their
restart/backoff/alert logic is often opaque config magic. Watchtower is a
~500-line, fully readable implementation of the same core idea: watch N
processes, enforce "at most K restarts per window before giving up and
paging someone," and make that policy's state machine visible in a single
`ServiceProcess::tick()` function.

## Architecture

```
  watchtower.ini                     +------------------------+
  [service.foo]        load_config   |        Monitor         |
  command=...     ---------------->  |  owns N ServiceProcess  |
  check_interval_ms=...               |  loop: tick() every    |
  max_restarts=...                    |  min(check_interval)   |
  backoff_base_ms=...                 +-----------+------------+
  alert_cmd=...                                    |
                                        each tick() v
                                   +-------------------------------+
                                   |        ServiceProcess          |
                                   |  state: RUNNING / DEAD /       |
                                   |         GAVE_UP                |
                                   |  is_alive(): waitpid(WNOHANG)  |
                                   |  port_responds(): optional     |
                                   |    non-blocking TCP connect     |
                                   |  restart_times_: sliding window |
                                   |    (deque, pruned by age)       |
                                   +---------------+-----------------+
                                                    |
                            fork()+execl() restart  |  budget exceeded
                                                    v        |
                                           child process      v
                                           (the watched     alert_cmd
                                            service)         (shell, e.g.
                                                              append to
                                                              alerts.log)
```

* **Process supervision**: `fork()` + `execl("/bin/sh", "-c", command)` so
  `command` can be any shell command line, not just a bare executable.
  Liveness is checked with a non-blocking `waitpid(pid, &status, WNOHANG)` —
  no polling `/proc`, no signals-as-liveness-check hacks.
* **Optional TCP health check**: if `port` is set, each tick also attempts a
  non-blocking `connect()` to `127.0.0.1:<port>` with a timeout via
  `select()`, so a process that's alive but wedged (not accepting
  connections) is still correctly flagged unhealthy.
* **Restart policy**: a per-service sliding window (`std::deque` of
  timestamps, pruned by `restart_window_sec`) counts recent restarts.
  Backoff before each restart attempt is `backoff_base_ms * 2^attempt`
  (capped). Once the window already holds `max_restarts` entries, the
  service transitions to `GAVE_UP` and the alert hook fires exactly once.
* **Alerting**: `alert_cmd` is an arbitrary shell command with `{name}` and
  `{reason}` placeholders, run via `std::system()` — in the demo it appends
  a line to `alerts.log`, but in practice it could be `curl` to a webhook,
  `mail`, a PagerDuty API call, etc.

## Build

```bash
cmake -B build -S .
cmake --build build
```

Produces `build/watchtower`.

## Run

```bash
./build/watchtower path/to/config.ini             # runs forever
./build/watchtower path/to/config.ini --seconds 30 # bounded run (demo/tests)
```

Config format (one `[service.<name>]` section per watched process):

```ini
[service.my-worker]
command=/usr/local/bin/my-worker --flag
check_interval_ms=1000
port=8080                 ; 0 disables the TCP check
connect_timeout_ms=500
restart_window_sec=60
max_restarts=5
backoff_base_ms=500
alert_cmd=curl -s -X POST https://hooks.example.com/alert -d "service={name} reason={reason}"
```

## Demo

```bash
./scripts/demo.sh
```

Writes a config pointing at `scripts/flaky_service.sh` (a script that
starts, sleeps 1-2s, then exits non-zero — a deliberately crashy
"service"), runs `watchtower` for 25 seconds, and prints:
1. the service's own start/crash log,
2. watchtower's live restart-with-backoff decisions, and
3. `alerts.log`, showing the alert fired once the 3-restarts-per-12s
   budget was exhausted.

Real sample output from a run:

```
[watchtower] started 'flaky-worker' pid=81189
[watchtower] 'flaky-worker' (pid=81189) is DOWN
[watchtower] restarting 'flaky-worker' (attempt 1/3, backoff was 300ms)
...
[watchtower] restarting 'flaky-worker' (attempt 3/3, backoff was 1200ms)
[watchtower] 'flaky-worker' (pid=81203) is DOWN
[watchtower] ALERT for 'flaky-worker': exceeded restart budget (3 restarts in 12s)
```

## What was interesting / hard (interview talking points)

* **Avoiding zombie processes.** Every liveness check is a non-blocking
  `waitpid`, which both checks and reaps in one call — skip it and crashed
  children pile up as zombies instead of being detected.
* **Sliding-window restart budgets vs. simple counters.** A flat "max 3
  restarts ever" is too strict for a long-running daemon; a flat "3 per
  minute, counter resets every minute" has pathological edge cases at
  minute boundaries. A pruned deque of restart timestamps gives a true
  sliding window with O(1) amortized pruning.
* **Non-blocking TCP health checks.** A naive blocking `connect()` can stall
  the whole monitor loop if a service is wedged; using `O_NONBLOCK` +
  `select()` with an explicit timeout keeps one bad service from starving
  health checks on every other watched service.
* **Bounded run mode for testability.** Production wants `run_forever()`;
  demos and CI want a deterministic, bounded `run_for(seconds)` that still
  exits early once every service has given up, so the demo doesn't need to
  guess a "long enough" sleep.

## Resume bullets

* Built Watchtower, a C++17 process-supervisor daemon implementing
  systemd-style restart policies: sliding-window restart budgets,
  exponential backoff, and optional TCP-level health checks via
  non-blocking `connect()`.
* Designed a restart state machine (RUNNING / DEAD / GAVE_UP) that
  correctly reaps child processes via non-blocking `waitpid`, avoiding
  zombie-process leaks under repeated crash/restart cycles.
* Implemented a pluggable alerting hook (arbitrary shell command with
  templated placeholders) so restart-budget exhaustion can page any
  downstream system (webhook, email, log) without code changes.
* Validated the full crash-detect -> backoff-restart -> give-up -> alert
  pipeline end-to-end against an intentionally flaky sample service,
  observed via scripted demo output.

## License

MIT, see [LICENSE](LICENSE).
