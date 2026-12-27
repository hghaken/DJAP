// SPDX-License-Identifier: GPL-3.0-or-later
// The system report (src/app/sysreport.*): the whole layout from a made-up input, which seconds of the history are
// worth printing, the end of a file, and where the report goes. No audio and no devices are needed for any of it.
#include "check.h"
#include "sysreport.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace ap;

namespace {

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

bool before(const std::string& text, const std::string& first, const std::string& second) {
    const size_t a = text.find(first), b = text.find(second);
    return a != std::string::npos && b != std::string::npos && a < b;
}

fs::path scratch() {
    const fs::path p = fs::temp_directory_path() / "DJAP-sysreport-test";
    std::error_code ec;
    fs::remove_all(p, ec);
    fs::create_directories(p, ec);
    return p;
}

ReportInput filled() {
    ReportInput in;
    in.madeAt = "2026-12-27 14:03:11";
    in.version = "0.1.513";
    in.who = "plug-in";
    in.windows = "Windows 11 Pro, version 24H2 (build 26300.1234)";
    in.computer = "Some Processor, 8 cores, 32.0 GB memory";
    in.settingsFile = "C:\\Settings\\DJAP-Plugin.ini";
    in.logFile = "C:\\Settings\\DJAP-Plugin-log.txt";
    in.state = L"ASIO: Some Driver, 44100 Hz, 256 frames\nDeck A: in 1-2, out 1-2";
    in.counters = L"Periods 1000   heaviest 27.7 %\nlate (dropout) 0";
    ReportApi asio;
    asio.name = "ASIO drivers";
    asio.in.push_back({"Some ASIO Driver", false, "C:\\Windows\\System32\\some.dll"});
    ReportApi wasapi;
    wasapi.name = "WASAPI";
    wasapi.in.push_back({"Line (Virtual Cable)", true, "shared periods at 44100 Hz: default 448, step 1"});
    wasapi.out.push_back({"Speakers", false, ""});
    ReportApi mme;
    mme.name = "MME";
    mme.error = "not available on this computer";
    in.apis = {asio, wasapi, mme};
    in.history = {"  -  12 s   27.7        0     1        0       0         0      0     0      1.20        0.0  0.00"};
    in.logTail = {"2026-12-27 14:02:00.123  instance 1 loaded by the host",
                  "2026-12-27 14:02:04.567  window of deck 1 opened by the host"};
    in.settingsText = "[Audio]\nApi=ASIO\n";
    return in;
}

void everySectionIsThere() {
    std::printf("-- the report holds every section, in order\n");
    const std::string r = systemReport(filled());
    CHECK(r.compare(0, 3, "\xEF\xBB\xBF") == 0); // the UTF-8 mark Notepad reads
    for (const char* part : {"DJAP system report", "What runs", "Counters", "The seconds worth looking at",
                             "Audio devices on this computer", "The end of the log", "The settings file",
                             "---- end of the report ----"})
        CHECK(has(r, part));
    CHECK(before(r, "What runs", "Counters"));
    CHECK(before(r, "Counters", "The seconds worth looking at"));
    CHECK(before(r, "Audio devices on this computer", "The end of the log"));
    CHECK(before(r, "The end of the log", "The settings file"));
    // the facts themselves
    CHECK(has(r, "2026-12-27 14:03:11"));
    CHECK(has(r, "0.1.513 (plug-in)"));
    CHECK(has(r, "build 26300.1234"));
    CHECK(has(r, "C:\\Settings\\DJAP-Plugin-log.txt"));
    CHECK(has(r, "ASIO: Some Driver, 44100 Hz, 256 frames")); // the wide texts, line by line
    CHECK(has(r, "Deck A: in 1-2, out 1-2"));
    CHECK(has(r, "heaviest 27.7 %"));
    CHECK(has(r, "in   Line (Virtual Cable)  (default)"));
    CHECK(has(r, "shared periods at 44100 Hz"));
    CHECK(has(r, "out  Speakers"));
    CHECK(has(r, "MME:"));
    CHECK(has(r, "not available: not available on this computer"));
    CHECK(has(r, "instance 1 loaded by the host"));
    CHECK(has(r, "[Audio]"));
    // Notepad reads it: every line ends CRLF, and no line ends with a lone LF
    CHECK(r.find("\r\n") != std::string::npos);
    for (size_t i = 0; i < r.size(); ++i)
        if (r[i] == '\n') CHECK(i > 0 && r[i - 1] == '\r');
}

void missingThingsSaySo() {
    std::printf("-- what is not known says so, and nothing is silently empty\n");
    ReportInput in;
    in.madeAt = "now";
    in.notes.push_back("the device lists were not read: the DJ software owns the audio");
    const std::string r = systemReport(in);
    CHECK(has(r, "(not known)"));
    CHECK(has(r, "Note: the device lists were not read"));
    CHECK(has(r, "(nothing: the audio has not run"));
    CHECK(has(r, "(not read)"));
    CHECK(has(r, "(no log)"));
}

// Which seconds are printed: the recent ones whatever they say, older ones only when something happened.
void historyPicksTheSecondsThatMatter() {
    std::printf("-- the history prints the recent seconds and the older ones that had something\n");
    HealthHistory h;
    HealthReading r;
    r.running = true;
    r.peakPercent = 20;
    for (int i = 0; i < 300; ++i) {
        r.peakPercent = 20;
        if (i == 10) r.late += 1;   // one old second with a dropout
        if (i == 11) r.resyncs += 1; // and one with a driver resync
        h.add(r, 1.0);
    }
    const std::vector<std::string> lines = historyLines(h, 120, 400);
    // 120 recent + the two old ones that had something
    CHECK(static_cast<int>(lines.size()) == 122);
    CHECK(has(lines.front(), "-")); // oldest first: a larger age than the last
    const int firstAge = std::atoi(lines.front().c_str() + 3);
    const int lastAge = std::atoi(lines.back().c_str() + 3);
    CHECK(firstAge > lastAge);
    CHECK(lastAge == 0);
    CHECK(!historyHeader().empty());
    CHECK(has(historyHeader(), "late"));
    // a quiet history gives only the recent seconds
    HealthHistory quiet;
    HealthReading q;
    q.running = true;
    for (int i = 0; i < 300; ++i) quiet.add(q, 1.0);
    CHECK(static_cast<int>(historyLines(quiet, 120, 400).size()) == 120);
    CHECK(historyLines(quiet, 0, 400).empty());
    // a history in which the audio never ran says nothing at all: those seconds are not worth printing
    HealthHistory idle;
    HealthReading none;
    for (int i = 0; i < 300; ++i) idle.add(none, 1.0);
    CHECK(historyLines(idle, 120, 400).empty());
    // the cut keeps the newest and says what went
    const std::vector<std::string> few = historyLines(h, 120, 50);
    CHECK(static_cast<int>(few.size()) == 51); // 50 plus the line that says so
    CHECK(has(few.front(), "older second(s) left out"));
    CHECK(has(few.back(), "-   0 s"));
}

void tailAndText() {
    std::printf("-- the end of a file, and a file that is too long\n");
    const fs::path dir = scratch(), file = dir / "log.txt";
    {
        std::ofstream f(file);
        for (int i = 1; i <= 500; ++i) f << "line " << i << "\n";
    }
    const std::vector<std::string> last = tailOf(file, 10);
    CHECK(last.size() == 11); // 10 plus the line that says what went
    CHECK(has(last.front(), "490 earlier line(s) left out"));
    CHECK(last.back() == "line 500");
    CHECK(tailOf(file, 1000).size() == 500); // shorter than asked: all of it, no note
    const std::vector<std::string> missing = tailOf(dir / "nothing.txt", 10);
    CHECK(missing.size() == 1);
    CHECK(has(missing[0], "could not be read"));
    { std::ofstream f(dir / "empty.txt"); }
    CHECK(has(tailOf(dir / "empty.txt", 10)[0], "empty"));

    const std::string whole = textOf(file, 1024 * 1024);
    CHECK(has(whole, "line 1"));  // written in text mode: the file holds CRLF, textOf gives it back as it is
    CHECK(has(whole, "line 500"));
    const std::string cut = textOf(file, 100);
    CHECK(cut.size() < 300);
    CHECK(has(cut, "the rest was left out"));
    CHECK(has(textOf(dir / "nothing.txt", 100), "could not be read"));
}

void reportGoesBesideTheSettings() {
    std::printf("-- the report goes beside the settings file, named after it\n");
    const fs::path a = reportFile("C:\\Users\\X\\AppData\\Roaming\\DJAP\\DJAP.ini", "20261227-140311");
    CHECK(a.filename().string() == "DJAP-report-20261227-140311.txt");
    CHECK(a.parent_path().filename().string() == "DJAP");
    const fs::path b = reportFile("C:\\Settings\\DJAP-Plugin.ini", "20261227-140311");
    CHECK(b.filename().string() == "DJAP-Plugin-report-20261227-140311.txt");
}

} // namespace

int main() {
    everySectionIsThere();
    missingThingsSaySo();
    historyPicksTheSecondsThatMatter();
    tailAndText();
    reportGoesBesideTheSettings();
    return test::finish("sysreport_test");
}
