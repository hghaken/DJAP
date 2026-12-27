// SPDX-License-Identifier: GPL-3.0-or-later
#include "applog.h"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <thread>

namespace ap::applog {
namespace {

namespace fs = std::filesystem;
using clock_ = std::chrono::steady_clock;

std::mutex g_mutex; // the file, g_path and g_last: the instances in one process share them
fs::path g_path;
std::string g_last;
bool g_open = false;

std::atomic<long long> g_beat{0};  // the GUI thread's last sign of life (steady clock, ms); 0 = not beating yet
std::atomic<bool> g_watching{false};
std::thread g_watchdog;
std::mutex g_wakeMutex;
std::condition_variable g_wake;

long long nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(clock_::now().time_since_epoch()).count();
}

std::string stamp() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char b[32];
    std::snprintf(b, sizeof b, "%04u-%02u-%02u %02u:%02u:%02u.%03u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                  t.wSecond, t.wMilliseconds);
    return b;
}

// The caller holds g_mutex.
void put(const std::string& line) {
    if (!g_open) return;
    std::ofstream f(g_path, std::ios::app);
    if (!f) return;
    f << stamp() << "  " << line << "\n";
    g_last = line;
}

// The file renamed to <name>.old when it has grown past kMaxBytes, so a long-running machine keeps a bounded log
// and still has the evening before it. The caller holds g_mutex.
void rollIfLarge() {
    std::error_code ec;
    const auto size = fs::file_size(g_path, ec);
    if (ec || size < kMaxBytes) return;
    fs::path old = g_path;
    old += ".old";
    fs::remove(old, ec);
    fs::rename(g_path, old, ec);
}

} // namespace

void open(const fs::path& file, const std::string& who, const std::string& version) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_open && g_path == file) return;
    g_path = file;
    std::error_code ec;
    fs::create_directories(g_path.parent_path(), ec);
    g_open = true;
    rollIfLarge();
    wchar_t exe[MAX_PATH + 1] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const fs::path host(exe);
    put("---- DJAP " + version + " " + who + " started in " + host.filename().string() + " (process " +
        std::to_string(GetCurrentProcessId()) + ")");
}

void write(const std::string& line) {
    std::lock_guard<std::mutex> lock(g_mutex);
    put(line);
}

std::string lastLine() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_last;
}

void beat() { g_beat.store(nowMs(), std::memory_order_relaxed); }

void watchGui(bool on, double stallSeconds) {
    if (on == g_watching.load()) return;
    if (!on) {
        g_watching = false;
        {
            std::lock_guard<std::mutex> lock(g_wakeMutex);
        }
        g_wake.notify_all();
        if (g_watchdog.joinable()) g_watchdog.join();
        return;
    }
    g_watching = true;
    const long long stallMs = static_cast<long long>(stallSeconds * 1000.0);
    g_watchdog = std::thread([stallMs] {
        bool reported = false;
        long long reportedAt = 0;
        while (g_watching.load()) {
            {
                std::unique_lock<std::mutex> lock(g_wakeMutex);
                g_wake.wait_for(lock, std::chrono::milliseconds(500), [] { return !g_watching.load(); });
            }
            if (!g_watching.load()) break;
            const long long last = g_beat.load(std::memory_order_relaxed);
            if (last == 0) continue; // the window is not beating yet (none open)
            const long long quiet = nowMs() - last;
            if (quiet >= stallMs) {
                // every 10 s while it lasts, so a long freeze shows its length without filling the file
                if (!reported || nowMs() - reportedAt >= 10000) {
                    reported = true;
                    reportedAt = nowMs();
                    std::string last_;
                    {
                        std::lock_guard<std::mutex> lock(g_mutex);
                        last_ = g_last;
                    }
                    write("!! the window has not answered for " + std::to_string(quiet / 1000) +
                          " s - the last step before it was: " + (last_.empty() ? "(nothing)" : last_));
                }
            } else if (reported) {
                reported = false;
                write("   the window answers again");
            }
        }
    });
}

void close() {
    watchGui(false);
    std::lock_guard<std::mutex> lock(g_mutex);
    put("---- ended");
    g_open = false;
    g_last.clear();
    g_beat = 0;
}

fs::path file() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_path;
}

bool isOpen() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_open;
}

} // namespace ap::applog
