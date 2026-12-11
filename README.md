# Job Scheduler

Fault-tolerant C++17 job queue on PostgreSQL.

- Workers claim batches with `FOR UPDATE SKIP LOCKED`, so they never block or double-claim
- Failed jobs retry with exponential backoff up to `max_attempts`
- Leases renewed by heartbeat; jobs from a dead worker are re-run by another
- Delivery is **at-least-once**, so tasks should be idempotent

## Run
    docker compose up --build -d
    docker compose exec worker scheduler submit noop 1000
    docker compose exec worker scheduler stats

## Build locally (macOS)
    brew install cmake postgresql@17 googletest
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
    ctest --test-dir build

Settings: standard `PG*` variables, plus `THREADS`, `BATCH`, `LEASE_SECONDS`.
`scripts/integration.sh` tests retries and crash recovery (it wipes the jobs table).

## Benchmark
100,000 `noop` jobs drained at about 16.7K jobs/s: one worker process, 16 threads,
PostgreSQL 17 on the same Mac. `noop` measures scheduling overhead only.
