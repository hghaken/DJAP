// SPDX-License-Identifier: GPL-3.0-or-later
// The plug-in's Setup window (client, 2026-10-29: "a right-click with the Setup window and About", as in the
// program): what applies to a plug-in - the limiter's look-ahead and the oversampling (its parameters, stored with the
// project; Mono, also one, is a box in the plug-in's window since 2026-11-17), the link of the plug-ins in one process,
// and the two switches it shares with the program through the settings file: Show tooltips and
// the daily update check (Settings::saveMerged merges them); Factory reset of the plug-in's loudness presets, EQs and
// sounds (Plugin::factoryReset), and System report... - the plug-in has no Health window (the DJ software owns the
// audio), so this is where its snapshot is written (client, 2026-12-27: "ik zie dat de health niet bereikbaar is via
// de VST in VDJ"). No devices: the DJ software chooses the plug-in's input and output.
// On the brushed metal; one modeless window, owned by the host's window.
#pragma once

#include "theme.h"
#include "tooltips.h"

#include <windows.h>

namespace ap::plugin {

class Plugin;

class SetupWindow {
public:
    explicit SetupWindow(Plugin*& plugin) : plugin_(plugin) {}
    ~SetupWindow() { close(); }
    SetupWindow(const SetupWindow&) = delete;
    SetupWindow& operator=(const SetupWindow&) = delete;
    void show(HWND owner);
    void close();
    void refresh(); // from the plug-in window's timer: a host or the main window may have changed a choice
    static void setModule(HINSTANCE instance);
    static void unregisterClass();

private:
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    void create();
    void command(int id, int code);
    void factoryReset(); // asks (No is the default), resets, says where the copy is
    void writeReport();  // System report...: the file beside the plug-in's settings, and where it is
    int px(int v) const { return MulDiv(v, static_cast<int>(dpi_), 96); }

    Plugin*& plugin_; // the plug-in window's (nullptr after it ended)
    HWND hwnd_ = nullptr, look_ = nullptr, oversampling_ = nullptr, link_ = nullptr,
         tooltips_ = nullptr, updates_ = nullptr, factory_ = nullptr, report_ = nullptr, close_ = nullptr;
    HFONT font_ = nullptr;
    UINT dpi_ = 96;
    theme::Metal metal_;
    Tooltips tips_;
};

} // namespace ap::plugin
