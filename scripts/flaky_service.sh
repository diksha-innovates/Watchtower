#!/usr/bin/env bash
# A deliberately flaky "service" used for the demo: runs for a short random
# time then crashes (non-zero exit), simulating a service that keeps dying.
# Usage: flaky_service.sh <name>
NAME="${1:-flaky}"
LIFETIME=$(( (RANDOM % 2) + 1 ))  # lives 1-2 seconds then crashes
echo "[$NAME] starting pid=$$ (will crash in ${LIFETIME}s)" >> /tmp/watchtower_demo_service.log
sleep "$LIFETIME"
echo "[$NAME] crashing now (pid=$$)" >> /tmp/watchtower_demo_service.log
exit 1
