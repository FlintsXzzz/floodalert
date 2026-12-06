#!/usr/bin/env bash
# Doctor for verify-floodalert: read-only check "is this instance worth driving?"
# Usage: doctor.sh <url> <pidfile>
set -u
url="${1:-http://127.0.0.1:5173}"
pidfile="${2:-}"
fail=0
if [ -n "$pidfile" ]; then
  if [ -f "$pidfile" ]; then
    pid="$(cat "$pidfile")"
    if kill -0 "$pid" 2>/dev/null; then
      echo "OK pid $pid alive"
    else
      echo "FAIL pid $pid not running"; fail=1
    fi
  else
    echo "FAIL pidfile not found: $pidfile"; fail=1
  fi
fi
body="$(curl -fsS -m 5 "$url/" 2>/dev/null)" || { echo "FAIL HTTP not 200 at $url"; exit 1; }
case "$body" in
  *'id="root"'*) echo "OK HTTP 200 with app root at $url" ;;
  *) echo "FAIL HTTP 200 but no app root at $url"; fail=1 ;;
esac
exit "$fail"
