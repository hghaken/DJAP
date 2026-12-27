// SPDX-License-Identifier: GPL-3.0-or-later
// A small log beside the settings file, so a freeze or a strange evening can be looked at afterwards. The program
// writes DJAP-log.txt, the plug-in DJAP-Plugin-log.txt (one file per process, and the instances in one process share
// it under a lock). It holds a line per step that matters - the program or the DLL starting, a window opening or
// closing, the audio starting or stopping, an update check, an error - never any audio and nothing about the music.
//
// It also watches the window thread. The GUI thread says it is alive at every timer tick (`beat`); a thread of its
// own notices when it stops saying so and writes how long it has been quiet and what the last step was. That is what
// was missing when the plug-in froze during a gig (client, 2026-12-27: "DJAP in VDJ liep vast, geen GUI was te zien.
// melding: DJAP is not responding") - the window was gone and nothing was left behind to read.
//
// Writing is cheap (a line, appended, under a process mutex) and never happens on the audio thread: these calls
// belong on the GUI thread or a worker. A file over `kMaxBytes` is renamed to <name>.old and started again, so it
// cannot grow without end.
#pragma once

#include <filesystem>
#include <string>

namespace ap::applog {

constexpr unsigned long long kMaxBytes = 1024 * 1024;

// Starts the log at `file` and writes the header (`who`: "program" or "plug-in", with the version and the process).
// Called again with the same file: nothing happens. Without this call every other function does nothing.
void open(const std::filesystem::path& file, const std::string& who, const std::string& version);
// One line, with the time before it. Keep it short and say what happened, not what it means.
void write(const std::string& line);
// The last line written, as the watchdog reports it.
std::string lastLine();
void close(); // the closing line; stops the watchdog

// The GUI thread is alive (call it from the window's timer). Starts counting from the first call.
void beat();
// Watches the beat: after `stallSeconds` without one it writes a line, and another when it starts beating again.
// Stopped by `close`, which waits for the thread - it only sleeps, so that is short.
void watchGui(bool on, double stallSeconds = 5.0);
// For tests: where the log is and whether it is open.
std::filesystem::path file();
bool isOpen();

} // namespace ap::applog
