// SPDX-License-Identifier: GPL-3.0-or-later
// The log beside the settings file (src/app/applog.*): the header, a line per step, the watchdog that notices a
// window thread which has stopped answering, and the roll of a file that has grown too large. Everything in %TEMP%.
#include "applog.h"
#include "check.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace ap;

namespace {

fs::path scratch() {
    const fs::path p = fs::temp_directory_path() / "DJAP-applog-test";
    std::error_code ec;
    fs::remove_all(p, ec);
    fs::create_directories(p, ec);
    return p;
}

std::vector<std::string> lines(const fs::path& f) {
    std::vector<std::string> out;
    std::ifstream in(f);
    std::string line;
    while (std::getline(in, line)) out.push_back(line);
    return out;
}

bool has(const std::vector<std::string>& ls, const std::string& text) {
    for (const std::string& l : ls)
        if (l.find(text) != std::string::npos) return true;
    return false;
}

// Waits for a line instead of sleeping a fixed time: the watchdog looks every 500 ms and a loaded machine (the whole
// test suite running) makes a fixed wait flaky.
bool waitFor(const fs::path& f, const std::string& text, bool beating = false, double seconds = 10.0) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int>(seconds * 1000));
    while (std::chrono::steady_clock::now() < until) {
        if (beating) applog::beat(); // a window that answers does this at every timer tick
        if (has(lines(f), text)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

void headerAndLines() {
    std::printf("-- the header and a line per step\n");
    const fs::path dir = scratch(), file = dir / "DJAP-Plugin-log.txt";
    applog::open(file, "plug-in", "0.1.509");
    CHECK(applog::isOpen());
    CHECK(applog::file() == file);
    applog::write("view of deck 1 opened");
    applog::write("update check started");
    CHECK(applog::lastLine() == "update check started");
    applog::close();
    CHECK(!applog::isOpen());
    const std::vector<std::string> ls = lines(file);
    CHECK(ls.size() == 4);
    CHECK(has(ls, "DJAP 0.1.509 plug-in started in"));
    CHECK(has(ls, "view of deck 1 opened"));
    CHECK(has(ls, "update check started"));
    CHECK(has(ls, "---- ended"));
    // every line starts with a date and a time of its own: "2026-12-27 19:36:21.004  ..."
    for (const std::string& l : ls) {
        CHECK(l.size() > 25);
        CHECK(l[4] == '-' && l[7] == '-' && l[13] == ':' && l[16] == ':' && l[19] == '.');
    }
    // nothing is written once it is closed
    applog::write("after the end");
    CHECK(lines(file).size() == 4);
}

void rollsALargeFile() {
    std::printf("-- a file that has grown too large is rolled to .old\n");
    const fs::path dir = scratch(), file = dir / "DJAP-log.txt";
    {
        std::ofstream f(file);
        const std::string filler(1000, 'x');
        for (unsigned long long n = 0; n < applog::kMaxBytes + 2000; n += filler.size() + 1) f << filler << "\n";
    }
    const auto before = fs::file_size(file);
    CHECK(before > applog::kMaxBytes);
    applog::open(file, "program", "0.1.509");
    applog::write("after the roll");
    applog::close();
    fs::path old = file;
    old += ".old";
    CHECK(fs::exists(old));
    CHECK(fs::file_size(old) == before);
    CHECK(fs::file_size(file) < 1000); // started again: only the header, the line and the end
    CHECK(has(lines(file), "after the roll"));
}

// The point of the whole thing: a window thread that stops answering leaves something to read.
void watchdogSeesAStall() {
    std::printf("-- the watchdog notices a window thread that stopped answering\n");
    const fs::path dir = scratch(), file = dir / "DJAP-Plugin-log.txt";
    applog::open(file, "plug-in", "0.1.509");
    applog::write("the window's last step before the freeze");
    applog::watchGui(true, 0.3); // what a window's 50 ms timer would do, at test speed
    for (int i = 0; i < 6; ++i) { // beating: nothing is reported
        applog::beat();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    CHECK(!has(lines(file), "has not answered"));
    CHECK(waitFor(file, "the window has not answered")); // the thread hangs: the watchdog writes it
    CHECK(has(lines(file), "the last step before it was: the window's last step before the freeze"));
    CHECK(waitFor(file, "the window answers again", true)); // it answers again (beating at every tick)
    applog::close(); // stops the watchdog and waits for it
    applog::open(file, "plug-in", "0.1.509"); // no watchdog now: a stall is not reported
    const size_t was = lines(file).size();
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    CHECK(lines(file).size() == was);
    applog::close();
}

// A window that never opens (no beat at all) is not a stall: nothing is reported.
void noWindowIsNoStall() {
    std::printf("-- a process without a window is not a stall\n");
    const fs::path dir = scratch(), file = dir / "DJAP-log.txt";
    applog::open(file, "program", "0.1.509");
    applog::watchGui(true, 0.3);
    std::this_thread::sleep_for(std::chrono::milliseconds(900));
    CHECK(!has(lines(file), "has not answered"));
    applog::close();
}

} // namespace

int main() {
    headerAndLines();
    rollsALargeFile();
    watchdogSeesAStall();
    noWindowIsNoStall();
    return test::finish("applog_test");
}
