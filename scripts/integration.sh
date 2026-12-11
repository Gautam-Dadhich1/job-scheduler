#!/usr/bin/env bash
# Needs a reachable PostgreSQL (PG* env variables). Wipes the jobs table.
set -euo pipefail
cd "$(dirname "$0")/.."
psql -qv ON_ERROR_STOP=1 -f schema.sql
psql -qc 'TRUNCATE jobs'
count() { psql -Atc "SELECT count(*) FROM jobs WHERE $1"; }
wait_for() { for _ in $(seq 200); do [ "$(count "$1")" = "$2" ] && return; sleep 0.2; done; echo "timeout: $1"; exit 1; }
export LEASE_SECONDS=3 THREADS=4

echo "== success and retries"
build/scheduler submit noop 100
build/scheduler submit fail 1 3
build/scheduler worker & A=$!
trap 'kill -9 $A ${B:-} 2>/dev/null || true' EXIT
wait_for "status = 'done'" 100
wait_for "status = 'failed' AND attempts = 3" 1

echo "== recovery after a worker is killed"
build/scheduler submit sleep:2000
wait_for "status = 'running'" 1
kill -9 $A
build/scheduler worker & B=$!
wait_for "task = 'sleep:2000' AND status = 'done' AND attempts = 2" 1
kill $B; wait $B
echo PASS
