#include <unistd.h>

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <thread>

#include "queue.hpp"

namespace {
std::atomic<bool> stopping{false};
void on_signal(int) { stopping = true; }

int env_int(const char* key, int fallback) {
    const char* v = std::getenv(key);
    return v ? std::stoi(v) : fallback;
}

// Runs step() until shutdown, reconnecting after database errors.
template <class Step>
void db_loop(Step step) {
    std::unique_ptr<Db> db;
    while (!stopping) {
        try {
            if (!db) db = std::make_unique<Db>();
            step(*db);
        } catch (const std::exception& e) {
            std::cerr << e.what() << '\n';
            db.reset();
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
}

void work(const std::string& id, int batch, int lease_s) {
    db_loop([&](Db& db) {
        auto jobs = queue::claim(db, id, batch, lease_s);
        if (jobs.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        for (const auto& job : jobs) {
            std::string error;
            try {
                run_task(job.task);
            } catch (const std::exception& e) {
                error = e.what();
            }
            if (error.empty()) queue::complete(db, job, id);
            else queue::fail(db, job, id, error);
        }
    });
}

void run_worker() {
    const int threads = env_int("THREADS", 16);
    const int batch = env_int("BATCH", 10);
    const int lease_s = env_int("LEASE_SECONDS", 30);
    char host[256] = "worker";
    gethostname(host, sizeof(host) - 1);
    const std::string id = std::string(host) + "-" + std::to_string(getpid());

    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    std::vector<std::thread> pool;
    for (int i = 0; i < threads; i++) pool.emplace_back(work, id, batch, lease_s);
    std::cout << id << " running " << threads << " threads" << std::endl;

    db_loop([&](Db& db) {
        queue::heartbeat(db, id, lease_s);
        // Beat three times per lease, but notice shutdown quickly.
        for (int i = 0; i < lease_s * 10 / 3 && !stopping; i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
    });
    // Threads finish their claimed batch; the lease is long enough for short tasks.
    for (auto& t : pool) t.join();
}
}  // namespace

int main(int argc, char** argv) {
    const std::string cmd = argc > 1 ? argv[1] : "";
    try {
        if (cmd == "worker") {
            run_worker();
        } else if (cmd == "submit" && argc > 2) {
            Db db;
            queue::submit(db, argv[2], argc > 3 ? std::stoi(argv[3]) : 1,
                          argc > 4 ? std::stoi(argv[4]) : 3);
        } else if (cmd == "stats") {
            Db db;
            auto res = db.exec("SELECT status, count(*) FROM jobs GROUP BY status ORDER BY status");
            for (int i = 0; i < PQntuples(res.get()); i++)
                std::cout << PQgetvalue(res.get(), i, 0) << ' ' << PQgetvalue(res.get(), i, 1) << '\n';
        } else {
            std::cerr << "usage: scheduler worker | submit <task> [count] [max_attempts] | stats\n";
            return 2;
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
