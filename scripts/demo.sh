#!/usr/bin/env bash
# End-to-end demo: launches watchtower against a deliberately flaky sample
# service, showing crash detection, restart-with-backoff, and finally an
# alert firing once the restart budget is exhausted.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="$ROOT/build/watchtower"
FLAKY="$ROOT/scripts/flaky_service.sh"
ALERTS_LOG="/tmp/watchtower_alerts.log"
SERVICE_LOG="/tmp/watchtower_demo_service.log"
CONFIG="/tmp/watchtower_demo.ini"

rm -f "$ALERTS_LOG" "$SERVICE_LOG"
chmod +x "$FLAKY"

cat > "$CONFIG" <<EOF
[service.flaky-worker]
command=$FLAKY flaky-worker
check_interval_ms=300
port=0
restart_window_sec=12
max_restarts=3
backoff_base_ms=300
alert_cmd=echo "\$(date -u +%Y-%m-%dT%H:%M:%SZ) ALERT: {name} exceeded restart budget: {reason}" >> $ALERTS_LOG
EOF

echo "== config =="
cat "$CONFIG"

echo
echo "== running watchtower for 25 seconds against the flaky service =="
"$BIN" "$CONFIG" --seconds 25

echo
echo "== service crash/restart log (from the flaky service itself) =="
cat "$SERVICE_LOG" 2>/dev/null || echo "(none)"

echo
echo "== alerts.log (fired once restart budget exceeded) =="
if [ -s "$ALERTS_LOG" ]; then
  cat "$ALERTS_LOG"
else
  echo "(no alerts fired)"
fi

echo
echo "Demo complete."
