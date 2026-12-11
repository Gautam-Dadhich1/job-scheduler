#pragma once
#include <string>
#include <vector>

#include "db.hpp"
#include "task.hpp"

struct Job {
    std::string id, task;
    int attempts;
};

namespace queue {

inline void submit(Db& db, const std::string& task, int count, int max_attempts) {
    db.exec("INSERT INTO jobs (task, max_attempts) "
            "SELECT $1, $3::int FROM generate_series(1, $2::int)",
            {task, std::to_string(count), std::to_string(max_attempts)});
}

// SKIP LOCKED lets many workers claim concurrently without blocking or double-claiming.
inline std::vector<Job> claim(Db& db, const std::string& worker, int batch, int lease_s) {
    auto res = db.exec(
        "UPDATE jobs SET status = 'running', attempts = attempts + 1, locked_by = $1, "
        "  lease_until = now() + make_interval(secs => $3::int) "
        "WHERE id IN (SELECT id FROM jobs WHERE status = 'pending' AND run_at <= now() "
        "             ORDER BY run_at, id LIMIT $2::int FOR UPDATE SKIP LOCKED) "
        "RETURNING id, task, attempts",
        {worker, std::to_string(batch), std::to_string(lease_s)});
    std::vector<Job> jobs;
    for (int i = 0; i < PQntuples(res.get()); i++)
        jobs.push_back({PQgetvalue(res.get(), i, 0), PQgetvalue(res.get(), i, 1),
                        std::stoi(PQgetvalue(res.get(), i, 2))});
    return jobs;
}

// The locked_by/attempts guard stops a stale worker overwriting a job that was reassigned.
inline void complete(Db& db, const Job& job, const std::string& worker) {
    db.exec("UPDATE jobs SET status = 'done', finished_at = now(), lease_until = NULL "
            "WHERE id = $1 AND status = 'running' AND locked_by = $2 AND attempts = $3::int",
            {job.id, worker, std::to_string(job.attempts)});
}

inline void fail(Db& db, const Job& job, const std::string& worker, const std::string& error) {
    db.exec("UPDATE jobs SET "
            "  status = CASE WHEN attempts >= max_attempts THEN 'failed' ELSE 'pending' END, "
            "  finished_at = CASE WHEN attempts >= max_attempts THEN now() END, "
            "  run_at = now() + make_interval(secs => $4::int), "
            "  last_error = $5, locked_by = NULL, lease_until = NULL "
            "WHERE id = $1 AND status = 'running' AND locked_by = $2 AND attempts = $3::int",
            {job.id, worker, std::to_string(job.attempts),
             std::to_string(backoff_seconds(job.attempts)), error});
}

// Keeps this worker's leases alive, and recovers jobs whose worker stopped doing so.
inline void heartbeat(Db& db, const std::string& worker, int lease_s) {
    db.exec("UPDATE jobs SET lease_until = now() + make_interval(secs => $2::int) "
            "WHERE status = 'running' AND locked_by = $1",
            {worker, std::to_string(lease_s)});
    db.exec("UPDATE jobs SET "
            "  status = CASE WHEN attempts >= max_attempts THEN 'failed' ELSE 'pending' END, "
            "  finished_at = CASE WHEN attempts >= max_attempts THEN now() END, "
            "  last_error = 'lease expired', locked_by = NULL, lease_until = NULL "
            "WHERE id IN (SELECT id FROM jobs WHERE status = 'running' AND lease_until < now() "
            "             FOR UPDATE SKIP LOCKED)");
}

}  // namespace queue
