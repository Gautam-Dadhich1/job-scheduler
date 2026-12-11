#pragma once
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>

// Exponential backoff in seconds: 1, 2, 4, ... capped at 5 minutes.
inline int backoff_seconds(int attempt) {
    return std::min(1 << std::min(std::max(attempt - 1, 0), 20), 300);
}

// Built-in tasks: "noop", "sleep:<ms>", "fail". Throws on failure.
inline void run_task(const std::string& task) {
    if (task == "noop") return;
    if (task.rfind("sleep:", 0) == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(std::stoi(task.substr(6))));
        return;
    }
    if (task == "fail") throw std::runtime_error("task failed on purpose");
    throw std::runtime_error("unknown task: " + task);
}
