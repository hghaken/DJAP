// SPDX-License-Identifier: GPL-3.0-or-later
#include "sysreport.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace ap {
namespace fs = std::filesystem;
namespace {

// The report is read in Notepad as often as anywhere else: CRLF throughout.
void line(std::string& out, const std::string& text = {}) { out += text + "\r\n"; }

void heading(std::string& out, const std::string& title) {
    line(out);
    line(out, title);
    line(out, std::string(title.size(), '-'));
}

// A wide string of the window's own texts; they hold no characters outside the ASCII range today, but a device name
// in them might, so this is a real conversion.
std::string narrow(const std::wstring& w) {
    std::string out;
    out.reserve(w.size());
    for (wchar_t c : w) { // UTF-16 -> UTF-8
        const unsigned u = static_cast<unsigned>(c);
        if (u < 0x80) {
            out += static_cast<char>(u);
        } else if (u < 0x800) {
            out += static_cast<char>(0xC0 | (u >> 6));
            out += static_cast<char>(0x80 | (u & 0x3F));
        } else {
            out += static_cast<char>(0xE0 | (u >> 12));
            out += static_cast<char>(0x80 | ((u >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (u & 0x3F));
        }
    }
    return out;
}

// A text that may hold newlines of its own, indented under a heading and ended with CRLF.
void block(std::string& out, const std::string& text, const std::string& indent = "  ") {
    std::string current = indent;
    for (char c : text) {
        if (c == '\r') continue;
        if (c == '\n') {
            line(out, current);
            current = indent;
            continue;
        }
        current += c;
    }
    if (current != indent) line(out, current);
}

std::string field(const std::string& name, const std::string& value) {
    std::string n = name;
    if (n.size() < 20) n.append(20 - n.size(), ' ');
    return n + (value.empty() ? "(not known)" : value);
}

} // namespace

std::string historyHeader() {
    return "   when    load%  over1/2  late  silence  resync  overload  under  over   late ms  drift ppm  buffer ms";
}

std::vector<std::string> historyLines(const HealthHistory& history, int recentSeconds, int maxLines) {
    std::vector<std::string> out;
    const int have = history.size();
    for (int age = have - 1; age >= 0; --age) { // oldest first
        const HealthPoint& p = history.point(age);
        const bool trouble = p.late > 0 || p.refused > 0 || p.resyncs > 0 || p.overloads > 0 || p.underruns > 0 ||
                             p.overruns > 0 || p.overHalf > 0;
        if (!trouble && (age >= recentSeconds || !p.running)) continue; // a second with no audio says nothing
        char b[256];
        std::snprintf(b, sizeof b,
                      "  -%4d s  %5.1f  %7.0f  %4.0f  %7.0f  %6.0f  %8.0f  %5.0f  %4.0f  %8.2f  %9.1f  %9.2f", age,
                      p.peakPercent, p.overHalf, p.late, p.refused, p.resyncs, p.overloads, p.underruns, p.overruns,
                      p.lateMs, p.inputOn[0] ? p.driftPpm[0] : p.driftPpm[1],
                      p.inputOn[0] ? p.fillMs[0] : p.fillMs[1]);
        out.emplace_back(b);
    }
    if (static_cast<int>(out.size()) > maxLines) {
        const size_t drop = out.size() - static_cast<size_t>(maxLines);
        out.erase(out.begin(), out.begin() + static_cast<long long>(drop));
        out.insert(out.begin(), "  (" + std::to_string(drop) + " older second(s) left out)");
    }
    return out;
}

std::vector<std::string> tailOf(const fs::path& file, int lines) {
    std::vector<std::string> all;
    std::ifstream in(file);
    if (!in) return {"(the file could not be read: " + file.string() + ")"};
    std::string text;
    while (std::getline(in, text)) {
        if (!text.empty() && text.back() == '\r') text.pop_back();
        all.push_back(text);
    }
    if (all.empty()) return {"(the file is empty)"};
    if (static_cast<int>(all.size()) > lines) {
        const size_t drop = all.size() - static_cast<size_t>(lines);
        all.erase(all.begin(), all.begin() + static_cast<long long>(drop));
        all.insert(all.begin(), "(" + std::to_string(drop) + " earlier line(s) left out)");
    }
    return all;
}

std::string textOf(const fs::path& file, size_t maxBytes) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return "(the file could not be read: " + file.string() + ")";
    std::ostringstream buf;
    buf << in.rdbuf();
    std::string text = buf.str();
    if (text.size() > maxBytes) {
        text.resize(maxBytes);
        text += "\n(the rest was left out: the file is longer than " + std::to_string(maxBytes) + " bytes)";
    }
    return text;
}

// ---- what the computer is ----
namespace {

std::string regText(HKEY root, const wchar_t* key, const wchar_t* value) {
    wchar_t buf[512];
    DWORD bytes = sizeof buf;
    if (RegGetValueW(root, key, value, RRF_RT_REG_SZ, nullptr, buf, &bytes) != ERROR_SUCCESS) return {};
    std::string out;
    for (wchar_t* p = buf; *p; ++p) out += static_cast<char>(*p < 0x80 ? *p : '?'); // these values are plain ASCII
    return out;
}

DWORD regNumber(HKEY root, const wchar_t* key, const wchar_t* value) {
    DWORD v = 0, bytes = sizeof v;
    if (RegGetValueW(root, key, value, RRF_RT_REG_DWORD, nullptr, &v, &bytes) != ERROR_SUCCESS) return 0;
    return v;
}

} // namespace

std::string windowsVersion() {
    const wchar_t* key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    std::string name = regText(HKEY_LOCAL_MACHINE, key, L"ProductName");
    const std::string build = regText(HKEY_LOCAL_MACHINE, key, L"CurrentBuildNumber");
    const std::string display = regText(HKEY_LOCAL_MACHINE, key, L"DisplayVersion");
    const DWORD ubr = regNumber(HKEY_LOCAL_MACHINE, key, L"UBR");
    // Windows 11 still says "Windows 10" in ProductName; the build number is what tells them apart
    if (!build.empty() && std::atoi(build.c_str()) >= 22000 && name.find("Windows 10") == 0)
        name.replace(0, 10, "Windows 11");
    if (name.empty()) return {};
    std::string out = name;
    if (!display.empty()) out += ", version " + display;
    if (!build.empty()) out += " (build " + build + (ubr ? "." + std::to_string(ubr) : std::string()) + ")";
    return out;
}

std::string computerDescription() {
    std::string out = regText(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                              L"ProcessorNameString");
    SYSTEM_INFO si{};
    GetNativeSystemInfo(&si);
    if (si.dwNumberOfProcessors > 0) {
        if (!out.empty()) out += ", ";
        out += std::to_string(si.dwNumberOfProcessors) + " processors";
    }
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof mem;
    if (GlobalMemoryStatusEx(&mem)) {
        char b[64];
        std::snprintf(b, sizeof b, "%.1f GB memory", mem.ullTotalPhys / (1024.0 * 1024.0 * 1024.0));
        if (!out.empty()) out += ", ";
        out += b;
    }
    return out;
}

fs::path reportFile(const fs::path& settingsFile, const std::string& stamp) {
    const std::string stem = settingsFile.stem().string(); // DJAP or DJAP-Plugin
    return settingsFile.parent_path() / (stem + "-report-" + stamp + ".txt");
}

std::string systemReport(const ReportInput& in) {
    std::string out = "\xEF\xBB\xBF"; // a UTF-8 mark, so Notepad shows device names with accents right
    line(out, "DJAP system report");
    line(out, "==================");
    line(out, field("Made", in.madeAt));
    line(out, field("DJAP", in.version.empty() ? "" : in.version + (in.who.empty() ? "" : " (" + in.who + ")")));
    line(out, field("Windows", in.windows));
    line(out, field("Computer", in.computer));
    line(out, field("Settings file", in.settingsFile));
    line(out, field("Log file", in.logFile));
    if (!in.notes.empty()) {
        line(out);
        for (const std::string& n : in.notes) line(out, "Note: " + n);
    }

    heading(out, "What runs");
    block(out, narrow(in.state));

    heading(out, "Counters");
    block(out, narrow(in.counters));

    heading(out, "The seconds worth looking at");
    if (in.history.empty()) {
        line(out, "  (nothing: the audio has not run, or every second was quiet)");
    } else {
        line(out, historyHeader());
        for (const std::string& l : in.history) line(out, l);
    }

    heading(out, "Audio devices on this computer");
    if (in.apis.empty()) line(out, "  (not read)");
    for (const ReportApi& a : in.apis) {
        line(out, a.name + ":");
        if (!a.error.empty()) {
            line(out, "  not available: " + a.error);
            continue;
        }
        if (a.in.empty() && a.out.empty()) line(out, "  (none)");
        for (const ReportDevice& d : a.in) {
            line(out, "  in   " + d.name + (d.isDefault ? "  (default)" : ""));
            if (!d.note.empty()) line(out, "         " + d.note);
        }
        for (const ReportDevice& d : a.out) {
            line(out, "  out  " + d.name + (d.isDefault ? "  (default)" : ""));
            if (!d.note.empty()) line(out, "         " + d.note);
        }
    }

    heading(out, "The end of the log");
    if (in.logTail.empty()) line(out, "  (no log)");
    for (const std::string& l : in.logTail) line(out, "  " + l);

    heading(out, "The settings file");
    block(out, in.settingsText);

    line(out);
    line(out, "---- end of the report ----");
    return out;
}

} // namespace ap
