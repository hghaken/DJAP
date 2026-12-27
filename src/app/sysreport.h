// SPDX-License-Identifier: GPL-3.0-or-later
// The system report (client, 2026-12-27: "maak hier een button die het systeem checked ... zet dit in een bestand om
// deze verder te onderzoeken samen met een eventuele log. Een soort debug 'snap' die we ook wel eens zien bij pro
// soft en hardware"): one text file holding everything needed to look into a problem afterwards - DJAP's version,
// Windows and the computer, the route that runs, the health counters, the seconds of the last hour that had
// something, every audio device on the machine, the end of the log and the settings file. The Health window's
// "System report..." writes it beside the settings file and shows it in Explorer.
//
// `systemReport` is a pure function of what it is given, so the whole layout is tested without a computer's audio;
// gathering the facts is the caller's work. The device lists take a few hundred milliseconds each, so they are read
// on a thread of its own - nothing slow on the window thread (design 6.2).
#pragma once

#include "healthhistory.h"

#include <filesystem>
#include <string>
#include <vector>

namespace ap {

struct ReportDevice {
    std::string name;
    bool isDefault = false;
    std::string note; // e.g. the shared periods a WASAPI device allows
};

// One audio API (or the ASIO drivers), as the machine has it now.
struct ReportApi {
    std::string name;
    std::string error; // not empty: the API could not be asked, and in / out are empty
    std::vector<ReportDevice> in, out;
};

struct ReportInput {
    std::string madeAt;   // "2026-12-27 14:03:11"
    std::string version;  // "0.1.512"
    std::string who;      // "program" or "plug-in"
    std::string windows;  // "Windows 11 Pro, version 24H2 (build 26300.1234)"
    std::string computer; // the processor, its cores and the memory
    std::string settingsFile, logFile;
    std::wstring state;    // the Health window's "what runs"
    std::wstring counters; // its counters
    std::vector<ReportApi> apis;
    std::vector<std::string> history; // historyLines(), newest last
    std::vector<std::string> logTail; // tailOf(), in order
    std::string settingsText;         // the settings file as it is
    std::vector<std::string> notes;   // what could not be read, if anything
};

// The whole report as one text (CRLF, so Notepad shows it right).
std::string systemReport(const ReportInput& in);

// The seconds worth looking at, oldest first: every second of the last `recentSeconds`, and any older second of the
// history that had a problem (late, silence, a resync, an overload, an underrun or overrun) or a period over half
// its time. At most `maxLines`, the oldest dropped first with a line saying so.
std::vector<std::string> historyLines(const HealthHistory& history, int recentSeconds = 120, int maxLines = 400);
// The header above those lines (the same columns).
std::string historyHeader();

// The last `lines` lines of a text file, in order. An unreadable or missing file gives one line saying so.
std::vector<std::string> tailOf(const std::filesystem::path& file, int lines);
// A text file whole, at most `maxBytes` (the end is dropped, with a line saying so).
std::string textOf(const std::filesystem::path& file, size_t maxBytes);

// What this computer is, read from Windows itself (the only two parts of this file that are not pure): the edition
// with its version and build, and the processor with its cores and memory. Never a computer or user name.
std::string windowsVersion();
std::string computerDescription();

// Where a report goes: <settings folder>\DJAP-report-<date>-<time>.txt (or DJAP-Plugin-report-... for the plug-in).
std::filesystem::path reportFile(const std::filesystem::path& settingsFile, const std::string& stamp);

} // namespace ap
