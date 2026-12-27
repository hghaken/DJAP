// SPDX-License-Identifier: GPL-3.0-or-later
// Main window: two deck strips side by side (loudness preset and colour - one set, on deck A, when the presets are
// linked -, processing / bypass, Graphs, meters), no menu bar (a right-click opens Setup / Shutdown)
// and a status bar (audio state, latency added by the processing). The stage switches are in the preset window.
// Every control has a tooltip that says what it does. Every change is heard at once and saved at once.
// The program lives in the notification area: closing or minimising the window hides it there and the audio goes
// on; Shutdown in the icon's menu or the window's right-click menu ends the program.
#pragma once

#include "aboutwnd.h"
#include "analysiswnd.h"
#include "audiodlg.h"
#include "healthwnd.h"
#include "latencyprobe.h"
#include "recovery.h"
#include "audioio.h"
#include "editwnd.h"
#include "settings.h"
#include "soundwnd.h"
#include "spectrumwnd.h"
#include "sysreport.h"
#include "theme.h"
#include "tooltips.h"
#include "tray.h"
#include "updater.h"
#include "winvolume.h"

#include <limits>

#include <windows.h>

#include <filesystem>
#include <future>

namespace ap {

class MainWindow {
public:
    MainWindow(Settings& settings, std::filesystem::path iniFile, AudioIO& audio);
    // `hidden`: straight into the notification area (started with Windows). `testRun` (--ini / --simulate): the
    // start-with-Windows switch is greyed out, so a test never changes the user's logon programs.
    bool create(HINSTANCE instance, bool hidden, bool testRun);
    // The audio of the last session at program start (StartAudio): the devices may not be there yet just after
    // Windows starts (a USB interface, a virtual cable), so a failed start is tried again every 5 s for 2 minutes.
    void startSavedAudio();
    HWND hwnd() const { return hwnd_; }
    HWND editor() const { return editor_.hwnd(); }
    // Shows a message in the status bar (e.g. an audio start at program start that failed).
    void setMessage(const std::string& text);
    // Saves nothing from now on (the settings file could not be read at the start); `why` shows in the status bar.
    void holdSaves(const std::string& why);
    // Publishes both decks' configurations (after the audio side changed its sample rate).
    void applyAll();
    void openAudioWindow(); // the first start: no device chosen yet
    // A second start of the program finds the first one's window by its class and posts it showMessage().
    static const wchar_t* windowClass();
    static UINT showMessage();

private:
    // A deck's strip: its sound list with Edit (the Sound window) took the place of the Loudness and EQ lists (client,
    // 2026-11-13: "the current Loudness and EQ drop-downs in the main window go").
    struct Strip {
        HWND title = nullptr, route = nullptr, soundLabel = nullptr, sound = nullptr, processing = nullptr, // bypass
             edit = nullptr, meter = nullptr, graphs = nullptr; // edit: the Sound window; graphs: the analysis window
        HWND parts = nullptr;    // the sound's loudness preset and EQ, as text
        HWND routeOut = nullptr; // route = where the audio comes from, routeOut = where it goes (two lines)
    };

    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    void createControls();
    void setFonts();
    void layout();
    void command(int id, int code);
    void fillSounds(int d); // the deck's sound list (and an entry for parts no sound holds)
    void chooseSound(int d, const std::string& sound); // a sound chosen for deck d (both decks when linked)
    // The meter panel's L and R faders (client, 2026-11-17): deck d's volume per channel - heard at once, saved when
    // `keep` (the drag's end).
    void setDeckGain(int d, double left, double right, bool keep);
    void presetsChanged(bool listChanged, bool saveNow); // from a preset or colour window
    void applyDeck(int d);
    void refreshStrip(int d);
    void updateMeters();
    void updateVolume(); // the Volume faders follow Windows' volume, the outputs its mute (the Setup window's switch)
    void updateStatus();
    void updateTrayTip();
    void toTray();       // hide the window (and its own windows); the icon stays
    void fromTray();     // show it again in front
    void trayMenu(int x, int y);
    void windowMenu(int x, int y); // right-click: Setup, Shutdown
    void checkForUpdate();          // asks GitHub (the daily check, or Check now)
    void installUpdate();           // Install update: download, check, start the setup, end the program
    void updateEvent(WPARAM what);  // a check (0) or a download (1) of the updater ended
    void startReport(HWND owner); // the Health window's System report...
    void tickReport();            // from the timer: the devices are in, write the file and say where it is
    void save();
    int px(double x) const { return static_cast<int>(x * dpi_ / 96.0 + 0.5); }
    // where layout() puts the meter panels: under the title row and the preset row (the bass sliders moved to the
    // spectrum window, client 2026-10-26)
    int meterTop() const { return px(12) + 2 * (px(28) + px(6)); }
    // the smallest client widths at 96 DPI (the height follows from the meter panel: WM_GETMINMAXINFO)
    static constexpr int kMinWidthOne = 600, kMinWidthTwo = 1080; // (two decks: 900 until the L / R faders, 2026-11-17)

    Settings& settings_;
    std::filesystem::path ini_;
    Settings base_; // the preset lists as last read or written (the plug-in may add its own: Settings::saveMerged)
    AudioIO& audio_;
    HWND hwnd_ = nullptr, status_ = nullptr;
    HFONT font_ = nullptr, bold_ = nullptr;
    UINT dpi_ = 96;
    Strip strips_[2];
    int layoutDecks_ = 0; // the strips were laid out for this many decks
    // presets linked: only with two decks
    bool linked() const { return settings_.linkPresets && settings_.decks == 2; }
    Tooltips tips_;
    theme::Metal metal_;
    EditWindow editor_, colourEditor_;
    SoundWindow soundWindow_; // a deck's Edit button: its sound's loudness preset and EQ
    AudioWindow audioWindow_;
    HealthHistory healthHistory_; // a point per second, also while the Health window is closed
    // System report...: the device lists are read on a thread of its own, the file written when they are in
    std::future<std::vector<ReportApi>> reportDevices_;
    HWND reportOwner_ = nullptr;
    HealthWindow healthWindow_;
    LatencyProbe latencyProbe_; // the Health window's Windows latency (Settings::latencyProbe)
    ULONGLONG healthLast_ = 0;
    void sampleHealth();
    // what the analysis window shows: the decks of the settings and the audio
    class Graphs : public AnalysisSource {
    public:
        Graphs(const Settings& settings, const AudioIO& audio) : settings_(settings), audio_(audio) {}
        int decks() const override { return settings_.decks; }
        bool audioActive() const override { return audio_.audioActive(); }
        const DeckMeters& meters(int d) const override { return audio_.meters(d); }
        const DeckAnalysis& analysis(int d) const override { return audio_.analysis(d); }
        PresetValues values(int d) const override { return settings_.deckValues(d); }
        std::wstring title(int d) const override;
        bool processing(int d) const override { return settings_.deck[d].processing; }

    private:
        const Settings& settings_;
        const AudioIO& audio_;
    } graphs_;
    AnalysisWindow analysisWindow_;
    SettingsSpectrum spectrumSource_; // what the spectrum window shows and changes: the decks' presets and colours
    SpectrumWindow spectrumWindow_;
    AboutWindow about_;
    std::string saveError_, message_, holdSaves_;
    int ticks_ = 0;
    WindowsVolume winVolume_;
    double shownVolume_ = -3.0; // the volume in the status bar (-2 unknown, -1 muted)
    // the Windows volume the Volume faders were last moved to (dB, in its step; NaN: not yet - updateVolume), and when
    // that is saved (GetTickCount64; 0: nothing to save) - once the volume has rested for a second, not at every look
    double fadersAt_ = std::numeric_limits<double>::quiet_NaN();
    unsigned long long fadersSaveAt_ = 0;
    // the program's CPU use, as Task Manager shows it (% of the whole computer), measured over about a second
    double cpuPercent_ = -1.0;
    unsigned long long cpuLastBusy_ = 0, cpuLastWall_ = 0;
    double audioLastBusy_ = -1.0, audioPercent_ = -1.0; // the audio thread's processing: its share of one core
    int audioCore_ = -1;
    unsigned long long quietSince_ = 0; // GetTickCount64 when the decks last had sound (or the audio stopped)
    void measureCpu();
    void fillHealthDemo(); // a GUI test's picture with every line in the graphs (DJAP_HEALTH_DEMO, test runs only)
    TrayIcon tray_;
    HICON iconSmall_ = nullptr;
    bool quitting_ = false; // Shutdown chosen (or Windows ends the session): WM_CLOSE really closes
    bool testRun_ = false;
    DeviceRecovery recovery_; // a device that went away, or was not there at the start: try again, then the fallback
    std::string startError_;  // why the last start failed
    int onFallback_ = 0; // at the last recoverAudio(): what runs plays on fallback 1 or 2 (0: as chosen)
    bool programStart_ = false; // the next recoverAudio() is the program's start (startSavedAudio)
    std::wstring retryStatus(int fallback) const; // the Setup window's countdown before fallback 1 or 2
    void recoverAudio();      // every 5 s
    bool startChosen(int fallback, const std::vector<SysDevice>& outputs); // fallback 1 / 2 for the outputs gone; 0: none
    Updater updater_;
    ULONGLONG nextCheck_ = 0;   // GetTickCount64() of the next daily update check
    std::string notified_;      // the version the notification-area message was shown for
    std::wstring title_;        // the title bar's text: the version, and a newer one when GitHub has it
};

} // namespace ap
