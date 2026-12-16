// SPDX-License-Identifier: GPL-3.0-or-later
// Setup window (client, 2026-10-25: "all settings in one window"; was the Audio window, docs/design.md section 6):
// the program-wide settings - limiter look-ahead, start with Windows - and the audio API - ASIO, WASAPI (shared or exclusive), DirectSound, MME.
// ASIO: the driver (from the registry; opened only on request, after a warning), the channel pair of each deck's
// input and output, sample rate, buffer size, the driver's control panel. Other APIs: each deck's input and output
// device (or none), sample rate, period. With ASIO the decks' inputs may instead come from WASAPI / DirectSound /
// MME devices ("Deck inputs"; drift-corrected, docs/design.md section 6.1). Start / stop, the latency (with such an
// input: its buffer and the measured drift), and the real-time health counters (handbook 11.7). Choices are saved
// at once.
#pragma once

#include "audioio.h"
#include "settings.h"
#include "theme.h"
#include "tooltips.h"
#include "updater.h"

#include <windows.h>

#include <filesystem>
#include <functional>
#include <future>
#include <string>
#include <vector>

namespace ap {

class AudioWindow {
public:
    using Changed = std::function<void()>; // settings changed or the device started / stopped
    AudioWindow(Settings& settings, AudioIO& audio, Changed onChange);
    ~AudioWindow();
    void show(HWND owner);
    void refresh(); // from the main window's timer: state and health
    HWND hwnd() const { return hwnd_; }
    // Test runs (--ini / --simulate) never change the user's logon programs: the start-with-Windows box is greyed.
    void setTestRun(bool testRun) { testRun_ = testRun; }
    // Updates: the main window's updater. The About window shows its state (Check now / Install update are there);
    // this window knows whether the audio runs, which the text and Install update depend on.
    void setUpdater(const Updater* updater) { updater_ = updater; }
    UpdateView updateView() const;
    // Messages of the main window shown under the state too (a start that is retried, settings that could not be
    // saved) - the status bar shows only the Windows volume and the CPU use (client, 2026-10-27).
    void setNotes(const std::wstring& notes) { notes_ = notes; }
    // The countdown after each Try again for (the fallback's number, 1 or 2): "4:32" while trying, "On fallback",
    // "Trying", or empty (client, 2026-11-05; the second row 2026-11-17).
    void setRetryStatus(std::function<std::wstring(int)> f) { retryStatus_ = std::move(f); }
    // The Factory reset button (client, 2026-12-04): after the user's yes, `run` keeps a copy of the settings file as
    // `backup`, resets the loudness presets, EQs and sounds (Settings::factoryReset), saves, and lets every window
    // follow; it returns an error text, empty when it was done.
    void setFactoryReset(std::filesystem::path backup, std::function<std::wstring()> run) {
        factoryBackup_ = std::move(backup);
        factoryReset_ = std::move(run);
    }
    // For the Health window: what runs (per deck: the route, the latency, the drift), with any message, and the counters.
    std::wstring healthState() const;
    std::wstring healthCounters() const;

private:
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK ledProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void updateLeds(); // from refresh(): whether each chosen device is there now
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    void createControls();
    void setFonts();
    void layout();
    void fillAll();     // API, driver list, pairs or devices, rates, buffer sizes
    void command(int id, int code);
    bool openDriver();  // ASIO; asks first
    // Starts (or, while running, restarts) the audio with the settings; asks before an exclusive open when asked to.
    bool startAudio(bool askExclusive);
    void readChoices(); // combos -> settings
    void factoryReset(); // asks, then lets the owner reset
    void describe(std::wstring& info, std::wstring& state) const; // the driver's or the devices' line, what runs
    std::wstring messages() const;                                // a device's error, the main window's notes
    void fillBuffers(); // the buffer list; a shared WASAPI route takes its sizes from the output device
    bool asio() const;
    bool mixed() const; // ASIO, with the decks' inputs from devices of another API
    int px(double x) const { return static_cast<int>(x * dpi_ / 96.0 + 0.5); }

    Settings& settings_;
    AudioIO& audio_;
    Changed onChange_;
    HWND hwnd_ = nullptr, owner_ = nullptr;
    HWND labels_[18] = {};
    // a LED before each device list (client, 2026-11-05: "a LED that shows green or red whether the interface is
    // online"): deck A input, output, deck B input, output, fallback 1, fallback 2 - its state 0 none, 1 there, 2 not
    // there, 3 not known (an ASIO driver that is installed but not open)
    static constexpr int kLeds = 6;
    HWND led_[kLeds] = {};
    struct Listing {
        AudioApi api = AudioApi::Wasapi;
        bool ok = false;
        std::vector<SysDevice> inputs, outputs;
    };
    std::future<Listing> listing_; // the devices, read on a thread of its own (a list takes up to a few 100 ms)
    Listing listed_;
    bool haveListed_ = false;
    ULONGLONG listedAt_ = 0;
    // WASAPI / DirectSound / MME: the fallback outputs, each with the time to try again before it and its countdown
    // (client, 2026-11-17: "a second fallback output" - per row Try again for, then the fallback under the outputs)
    HWND fallback_ = nullptr, retry_ = nullptr, countdown_ = nullptr;
    HWND fallback2_ = nullptr, retry2_ = nullptr, countdown2_ = nullptr;
    std::function<std::wstring(int)> retryStatus_; // a countdown's text (the main window's recovery)
    std::wstring retryShown_[2];
    HWND decks_ = nullptr, api_ = nullptr, exclusive_ = nullptr, drift_ = nullptr, link_ = nullptr, inputs_ = nullptr, follow_ = nullptr;
    HWND inPeriod_ = nullptr; // ASIO with WASAPI inputs: their period (in drift_'s place, which ASIO does not use)
    HWND driver_ = nullptr, open_ = nullptr, close_ = nullptr, panel_ = nullptr, info_ = nullptr;
    HWND inA_ = nullptr, outA_ = nullptr, inB_ = nullptr, outB_ = nullptr, rate_ = nullptr, buffer_ = nullptr;
    HWND start_ = nullptr, stop_ = nullptr, state_ = nullptr, note_ = nullptr;
    HWND soundPanel_ = nullptr, soundSettings_ = nullptr; // Windows' Sound window and its Sound settings page
    HWND look_ = nullptr, startup_ = nullptr; // look-ahead, start with Windows
    HWND oversampling_ = nullptr; // the soft clipper's and the exciter's
    HWND tooltips_ = nullptr;                                    // the switch of all tooltips
    HWND checkUpdates_ = nullptr; // the daily update check
    HWND factory_ = nullptr, factoryText_ = nullptr; // Factory reset... and what it does
    std::filesystem::path factoryBackup_;
    std::function<std::wstring()> factoryReset_;
    std::wstring notes_;
    int stateLines_ = 1; // the lines the state text takes now (the Health section is as high as its text)
    std::wstring stateShown_; // the state text as set (compared whole: a text over 2048 was set again at every tick)
    const Updater* updater_ = nullptr;
    bool testRun_ = false;
    HFONT font_ = nullptr;
    UINT dpi_ = 96;
    Tooltips tips_;
    theme::Metal metal_;
    bool filling_ = false;
    std::vector<long> bufferSizes_; // 0 = the driver's preferred size / the API's default
    std::vector<double> rates_;
    std::vector<SysDevice> sysInputs_, sysOutputs_; // devices of the chosen API (not ASIO; mixed: the inputs' API)
    std::string listError_;
};

} // namespace ap
