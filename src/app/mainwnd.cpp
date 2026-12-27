// SPDX-License-Identifier: GPL-3.0-or-later
#include "mainwnd.h"

#include "applog.h"
#include "appstate.h"
#include "meterview.h"
#include "placement.h"
#include "resource.h"
#include "settingslock.h"
#include "stages.h"
#include "version.h"

#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace ap {

namespace {

const wchar_t* const kClass = L"APMainWindow";
const UINT_PTR kTimer = 1;
const UINT kTimerMs = 50; // meters at 20 Hz
const UINT_PTR kStartTimer = 2; // startSavedAudio() again
// The Windows volume is read more often than the meters are drawn: the input factor that undoes it (updateVolume) must
// not come later than the music that carries the new volume - that music needs 30-60 ms to get here (WASAPI), a look
// every 50 ms could be later than that. Read in time, the factor is only ever early, which the deck covers
// (kVolumeHoldS). One read takes some tens of microseconds (winvolume_test prints it).
const UINT_PTR kVolumeTimer = 3;
const UINT kVolumeMs = 15;
const UINT kStartRetryMs = 5000;

// control ids: deck d uses 1000 + 100 d + item
enum Item { iSound = 1, iProcessing, iEdit = 5, iGraphs = 8, iMeter = 30 };
int idOf(int d, int item) { return 1000 + 100 * d + item; }

// commands of the right-click and notification-area menus (also sent by GUI tests: 100 setup, 102 exit, 103
// analysis, 104 open)
enum MenuId { mAudio = 100, mAbout, mExit, mAnalysis, mOpen, mSpectrum, mHealth }; // 103 / 105: GUI tests open the windows

std::wstring deckName(int d) { return d == 0 ? L"Deck A" : L"Deck B"; }

// " (P-core)" / " (E-core)" for a logical processor of a processor with both kinds (Windows' efficiency class: the
// higher, the faster), else "".
const wchar_t* coreKind(int core) {
    static std::vector<BYTE> cls; // by logical processor index (group 0)
    static bool read = false;
    if (!read) {
        read = true;
        ULONG len = 0;
        GetSystemCpuSetInformation(nullptr, 0, &len, GetCurrentProcess(), 0);
        std::vector<char> buf(len);
        if (len && GetSystemCpuSetInformation(reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(buf.data()), len, &len,
                                              GetCurrentProcess(), 0)) {
            for (ULONG at = 0; at < len;) {
                const auto* i = reinterpret_cast<const SYSTEM_CPU_SET_INFORMATION*>(buf.data() + at);
                if (i->Type == CpuSetInformation && i->CpuSet.Group == 0) {
                    const size_t k = i->CpuSet.LogicalProcessorIndex;
                    if (cls.size() <= k) cls.resize(k + 1, 0);
                    cls[k] = i->CpuSet.EfficiencyClass;
                }
                at += i->Size ? i->Size : static_cast<ULONG>(sizeof(SYSTEM_CPU_SET_INFORMATION));
            }
        }
    }
    if (core < 0 || static_cast<size_t>(core) >= cls.size()) return L"";
    const BYTE lo = *std::min_element(cls.begin(), cls.end()), hi = *std::max_element(cls.begin(), cls.end());
    if (lo == hi) return L"";
    return cls[static_cast<size_t>(core)] == hi ? L" (P-core)" : L" (E-core)";
}

// the size of a text in a font, in pixels (a line's height for an empty text)
SIZE textSize(HWND h, HFONT font, const std::wstring& text) {
    SIZE sz{0, 0};
    HDC dc = GetDC(h);
    HGDIOBJ old = SelectObject(dc, font);
    if (text.empty()) {
        TEXTMETRICW tm{};
        GetTextMetricsW(dc, &tm);
        sz.cy = tm.tmHeight;
    } else {
        GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &sz);
    }
    SelectObject(dc, old);
    ReleaseDC(h, dc);
    return sz;
}

} // namespace

MainWindow::MainWindow(Settings& settings, std::filesystem::path iniFile, AudioIO& audio)
    : settings_(settings), ini_(std::move(iniFile)), base_(settings), audio_(audio),
      editor_(settings, [this](bool listChanged, bool save) { presetsChanged(listChanged, save); }),
      colourEditor_(settings, [this](bool listChanged, bool save) { presetsChanged(listChanged, save); },
                    PresetKind::Colour),
      soundWindow_(settings,
                   [this](bool listChanged) {
                       presetsChanged(listChanged, true);
                       editor_.refresh(); // the loudness and EQ windows: who uses the preset shown, the lists
                       colourEditor_.refresh();
                   },
                   [this](PresetKind kind, const std::string& preset, int d) {
                       if (kind == PresetKind::Colour) colourEditor_.show(hwnd_, preset, d);
                       else editor_.show(hwnd_, preset, d);
                   }),
      audioWindow_(settings, audio, [this] {
          // the user changed the audio (a device, Start, Stop): the message of the start at program start no longer
          // holds - it stayed on after the device had been chosen again (client, 2026-10-27); a retry still under way
          // sets it again if it fails again
          if (!message_.empty()) setMessage("");
          save();
          applyAll(); // routes, and deck B's preset when the presets were just linked
          editor_.refresh();
          colourEditor_.refresh();
          soundWindow_.refresh(); // its title bar's colour: with one channel none
          recoverAudio(); // a Start that failed: the tries begin now (the countdown shows at once)
      }),
      healthWindow_(healthHistory_,
                    {[this] { return audioWindow_.healthState(); }, [this] { return audioWindow_.healthCounters(); },
                     [this] { audio_.resetHealth(); }, [this](HWND owner) { startReport(owner); },
                     [this] { return settings_.decks; },
                     [this] { return settings_.latencyProbe; },
                     [this](bool on) {
                         settings_.latencyProbe = on;
                         if (on) latencyProbe_.start();
                         else latencyProbe_.stop();
                         save();
                     }}),
      graphs_(settings, audio), analysisWindow_(graphs_),
      spectrumSource_(settings, graphs_, [&audio] { return audio.sampleRate(); },
                      [this](bool saveNow) { // a colour point or band handle dragged, a list, snap switched
                          presetsChanged(false, saveNow);
                          refreshStrip(0);
                          refreshStrip(1);
                          editor_.refresh();
                          colourEditor_.refresh();
                          soundWindow_.refresh();
                      }),
      spectrumWindow_(spectrumSource_) {
    editor_.setLive(&graphs_); // the tabs' graphs draw the deck's audio
    colourEditor_.setLive(&graphs_);
    // Snap to bands: a split moved in the loudness window moves an EQ point, an EQ point a split - the other window
    // and the spectrum window follow
    editor_.onOtherChanged([this] {
        colourEditor_.valuesChanged();
        spectrumWindow_.refresh();
    });
    colourEditor_.onOtherChanged([this] {
        editor_.valuesChanged();
        spectrumWindow_.refresh();
    });
    // a click on a step in the analysis window: that deck's preset (or colour) window on the step's tab
    for (int d = 0; d < 2; ++d) analysisWindow_.setScope(d, settings_.scope[d].input, settings_.scope[d].ms);
    analysisWindow_.onScopeChanged([this](int d, bool input, int ms) {
        settings_.scope[d] = {input, ms};
        save();
    });
    analysisWindow_.onOpenStage([this](int d, const std::string& stage, bool colour) {
        if (colour) colourEditor_.show(hwnd_, settings_.deck[d].colour, d, stage);
        else editor_.show(hwnd_, settings_.deck[d].preset, d, stage);
    });
}

std::wstring MainWindow::Graphs::title(int d) const {
    const DeckSettings& k = settings_.deck[d];
    return (settings_.decks == 1 ? L"Channel" : d == 0 ? L"Deck A" : L"Deck B") + std::wstring(L"   ") +
           (k.sound.empty() ? L"" : fromUtf8(k.sound) + L": ") + fromUtf8(k.preset) + L", " + fromUtf8(k.colour);
}

// After a change in a preset, EQ or sound window: saved (not while a slider is dragged), the lists filled again when
// names changed, the decks applied - a sound's new part is heard at once.
void MainWindow::presetsChanged(bool listChanged, bool saveNow) {
    if (saveNow) save();
    if (listChanged) {
        fillSounds(0);
        fillSounds(1);
    }
    applyAll();
    soundWindow_.refresh();
}

void MainWindow::setDeckGain(int d, double left, double right, bool keep) {
    settings_.deck[d].gainL = clampVolume(left);
    settings_.deck[d].gainR = clampVolume(right);
    applyDeck(d); // heard at once (a 40 ms glide in the deck: kFaderGlideS)
    if (keep) save();
}

void MainWindow::chooseSound(int d, const std::string& sound) {
    if (!settings_.chooseSound(d, sound)) return;
    if (linked()) settings_.chooseSound(1 - d, sound); // both decks
    save();
    applyAll(); // the other strip too
    editor_.refresh();
    colourEditor_.refresh();
    soundWindow_.refresh();
}

bool MainWindow::create(HINSTANCE instance, bool hidden, bool testRun) {
    testRun_ = testRun;
    Tooltips::setEnabled(settings_.showTooltips); // before the first window makes its tooltips
    audioWindow_.setTestRun(testRun);
    audioWindow_.setRetryStatus([this](int fallback) { return retryStatus(fallback); });
    // the Setup window's Factory reset: a copy of the settings file first (beside it, the last one replaced), then the
    // reset, saved like every change; the decks play their new sound at once and the open windows follow
    const std::filesystem::path backup = factoryResetCopy(ini_);
    audioWindow_.setFactoryReset(backup, [this, backup]() -> std::wstring {
        if (!holdSaves_.empty()) return L"Nothing was reset: " + fromUtf8(holdSaves_);
        if (!copyBeforeFactoryReset(ini_))
            return L"The settings file could not be copied, so nothing was reset:\n" + backup.wstring();
        settings_.factoryReset();
        save();
        fillSounds(0);
        fillSounds(1);
        applyAll();
        editor_.refresh(); // an own preset shown there is gone: the deck's preset in its place
        colourEditor_.refresh();
        soundWindow_.refresh();
        spectrumWindow_.refresh();
        if (!saveError_.empty()) return L"Reset, but " + fromUtf8(saveError_);
        return {};
    });
    if (settings_.latencyProbe) latencyProbe_.start();
    // the spectra's averaging (the spectrum window's list): both decks' meter panels and the spectrum window
    audio_.setSpectrumAverage(settings_.spectrumAverageMs[0] / 1000.0);
    spectrumSource_.onAverage([this](int ms) {
        audio_.setSpectrumAverage(ms / 1000.0);
        save();
    });
    if (testRun && GetEnvironmentVariableW(L"DJAP_HEALTH_DEMO", nullptr, 0)) fillHealthDemo();
    registerMeterView(instance);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = kClass;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    RegisterClassExW(&wc);
    title_ = L"DJAP (DJ Audio Processor) " + fromUtf8(AP_VERSION_STRING); // updateStatus adds a newer version
    // every window remembers its place in the settings, saved at each change (placement.h)
    placement::setStore(&settings_.windows, [this] { save(); });
    hwnd_ = CreateWindowExW(0, kClass, title_.c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                            CW_USEDEFAULT, nullptr, nullptr, instance, this);
    if (!hwnd_) return false;
    // a second start may come from a program at a lower integrity level than this one (this one run as administrator):
    // let its "show the window" through (fifth outside review: Windows dropped it and the second start just ended)
    ChangeWindowMessageFilterEx(hwnd_, showMessage(), MSGFLT_ALLOW, nullptr);
    // the first size for the window's DPI; then its remembered place (or centred on the screen)
    RECT r{0, 0, px(1180), px(640)};
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi_); // no menu bar
    SetWindowPos(hwnd_, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
    placement::remember(hwnd_, "Main", nullptr);
    applyAll();
    // hidden: the icon in the notification area opens it
    ShowWindow(hwnd_, hidden ? SW_HIDE : placement::showCommand(hwnd_));
    SetTimer(hwnd_, kTimer, kTimerMs, nullptr);
    SetTimer(hwnd_, kStartTimer, kStartRetryMs, nullptr);
    SetTimer(hwnd_, kVolumeTimer, kVolumeMs, nullptr);
    // the icon in the notification area: the small size for this screen (16 px at 100 %, 24 at 150 %, ...)
    if (FAILED(LoadIconMetric(instance, MAKEINTRESOURCEW(IDI_APP), LIM_SMALL, &iconSmall_))) iconSmall_ = nullptr;
    tray_.add(hwnd_, iconSmall_ ? iconSmall_ : wc.hIconSm, L"DJAP");
    updateTrayTip();
    nextCheck_ = GetTickCount64() + 15000; // the first update check a little after the start
    audioWindow_.setUpdater(&updater_);
    about_.setBeatSource([this] { return &audio_.analysis(0).scopeOut; });
    about_.setUpdates([this] { return audioWindow_.updateView(); }, [this] { checkForUpdate(); },
                      [this] { installUpdate(); });
    return true;
}

const wchar_t* MainWindow::windowClass() { return kClass; }

UINT MainWindow::showMessage() {
    static const UINT msg = RegisterWindowMessageW(L"DJAP.ShowWindow");
    return msg;
}

void MainWindow::openAudioWindow() { audioWindow_.show(hwnd_); }

void MainWindow::startSavedAudio() {
    programStart_ = true; // a chosen output that is not there: the fallback at once
    recoverAudio();
    programStart_ = false;
}

// The chosen devices; with `fallback` 1 or 2 that fallback output in the place of the outputs that are gone.
bool MainWindow::startChosen(int fallback, const std::vector<SysDevice>& outputs) {
    // the Windows volume first: the decks take it over without a glide when the stream starts (prepare); else the
    // first 50 ms played at 100 % and glided down - a loud blast at program start (client, 2026-10-25)
    updateVolume();
    startError_.clear();
    AudioApi api = AudioApi::Asio;
    apiFromName(settings_.api, api);
    bool ok = false;
    if (api == AudioApi::Asio) {
        if (audio_.driverOpen() && audio_.driverName() != settings_.driver) audio_.closeDriver();
        ok = (audio_.driverOpen() || audio_.openDriver(settings_.driver, hwnd_, startError_)) &&
             audio_.startDevice(settings_.sampleRate, settings_.bufferSize, asioChannelsFrom(settings_),
                                sysInputsFrom(settings_), startError_);
    } else {
        SysRoute routes[2];
        sysRoutesFrom(settings_, routes);
        if (fallback > 0) fallbackRoutes(settings_, outputs, routes, fallback);
        ok = audio_.startSystem(api, routes, settings_.sampleRate, static_cast<unsigned>(settings_.bufferSize),
                                settings_.exclusive, settings_.driftCorrection, startError_);
    }
    if (ok) applyAll();
    return ok;
}

// Every 5 s (and at program start): the audio that should run and does not (client, 2026-11-05). DeviceRecovery says
// what to do.
std::wstring MainWindow::retryStatus(int fallback) const {
    if (!settings_.startAudio) return L"";
    if (audio_.deviceRunning()) return onFallback_ == fallback ? L"On fallback" : L""; // (also when Start went there)
    if (!recovery_.trying()) return L"";
    const double times[2] = {settings_.retryMinutes[0] * 60.0, settings_.retryMinutes[1] * 60.0};
    int next = 0;
    const int left = static_cast<int>(
        std::ceil(recovery_.secondsLeft(static_cast<double>(GetTickCount64()) * 1e-3, times, &next)));
    if (next != fallback) return L"";
    if (left <= 0) return L"Trying";
    wchar_t b[24];
    swprintf(b, 24, L"%d:%02d", left / 60, left % 60);
    return b;
}

void MainWindow::recoverAudio() {
    if (audio_.simulating()) return;
    AudioApi api = AudioApi::Asio;
    apiFromName(settings_.api, api);
    const bool system = api != AudioApi::Asio;
    if (settings_.startAudio && !system && settings_.driver.empty()) {
        if (message_.empty()) setMessage("audio not started: no ASIO driver chosen");
        return;
    }
    DeviceRecovery::Facts f;
    f.wanted = settings_.startAudio;
    f.running = audio_.deviceRunning();
    f.keepTrying = system;
    for (int i = 0; i < 2; ++i) f.retrySeconds[i] = settings_.retryMinutes[i] * 60.0;
    f.atStart = programStart_;
    f.secondFallback = system && !settings_.fallbackOutput[1].empty();
    SysRoute routes[2];
    sysRoutesFrom(settings_, routes);
    std::vector<SysDevice> inputs, outputs;
    std::string missing, fallbackNote;
    if (system && f.wanted) {
        for (int d = 0; d < 2; ++d)
            if (f.running && audio_.systemRunning() && audio_.sys().info(d).running &&
                audio_.sys().info(d).output != routes[d].output)
                f.onFallback = audio_.sys().info(d).output == settings_.fallbackOutput[1] ? 2 : 1;
        if (!f.running || f.onFallback) { // (not every 5 s while all is well)
            std::string err;
            SysAudio::devices(api, inputs, outputs, err);
            auto listed = [&](const std::string& name) {
                return std::any_of(outputs.begin(), outputs.end(), [&](const SysDevice& o) { return o.name == name; });
            };
            for (const SysRoute& r : routes)
                if (!r.output.empty() && !listed(r.output)) missing = r.output;
            f.chosenOutputsThere = missing.empty();
            for (int i = 0; i < 2; ++i) {
                const std::string& fb = settings_.fallbackOutput[i];
                bool usable = !fb.empty() && listed(fb) && !missing.empty();
                for (const SysRoute& r : routes)
                    if (fb == r.input) { // a virtual cable's two ends carry one name: DJAP would hear itself
                        if (usable) fallbackNote = "; fallback " + std::to_string(i + 1) + " is this input's own device: not used";
                        usable = false;
                    }
                f.fallbackUsable[i] = usable;
            }
        }
    }
    onFallback_ = f.onFallback;
    const double now = static_cast<double>(GetTickCount64()) * 1e-3;
    const std::string gone = missing.empty() ? std::string("audio not running") : "the output \"" + missing + "\" is gone";
    auto playing = [&](int n) {
        return gone + ": playing on fallback " + std::to_string(n) + " \"" + settings_.fallbackOutput[n - 1] +
               "\" until it is back";
    };
    auto startFallback = [&](int n) {
        if (startChosen(n, outputs)) {
            onFallback_ = n; // the countdown says so at once
            setMessage(playing(n));
            return true;
        }
        return false;
    };
    const DeviceRecovery::Action action = recovery_.tick(now, f);
    switch (action) {
    case DeviceRecovery::Action::None:
        if (f.onFallback) {
            const std::string text = playing(f.onFallback);
            if (message_ != text) setMessage(text);
        }
        break;
    case DeviceRecovery::Action::Retry:
        if (startChosen(0, outputs)) {
            setMessage("");
        } else {
            const double times[2] = {f.retrySeconds[0], f.retrySeconds[1]};
            int next = 0;
            const int left = static_cast<int>(std::ceil(recovery_.secondsLeft(now, times, &next)));
            std::string text = gone + ", trying again";
            if (left > 0 && next >= 1 && f.fallbackUsable[next - 1])
                text += " for " + std::to_string(left / 60) + ":" + (left % 60 < 10 ? "0" : "") + std::to_string(left % 60) +
                        ", then on fallback " + std::to_string(next) + " \"" + settings_.fallbackOutput[next - 1] + "\"";
            setMessage(text + ": " + startError_ + fallbackNote);
        }
        break;
    case DeviceRecovery::Action::StartFallback1:
    case DeviceRecovery::Action::StartFallback2: {
        const int n = action == DeviceRecovery::Action::StartFallback1 ? 1 : 2;
        if (!startFallback(n))
            setMessage(gone + "; fallback " + std::to_string(n) + " did not start either: " + startError_);
        break;
    }
    case DeviceRecovery::Action::StepUp: // on fallback 2, fallback 1 is there again
        if (!startFallback(1)) { // listed, but it cannot be opened yet: fallback 2 goes on
            recovery_.returnFailed(now);
            startFallback(2);
        }
        break;
    case DeviceRecovery::Action::ReturnToChosen:
        if (startChosen(0, outputs)) {
            setMessage("");
        } else { // listed, but it cannot be opened yet: the fallback goes on
            recovery_.returnFailed(now);
            for (const SysRoute& r : routes)
                if (!r.output.empty()) outputs.erase(std::remove_if(outputs.begin(), outputs.end(), [&](const SysDevice& o) { return o.name == r.output; }), outputs.end());
            startChosen(f.onFallback > 0 ? f.onFallback : 1, outputs);
        }
        break;
    case DeviceRecovery::Action::GiveUp:
        setMessage("audio not started: " + startError_);
        break;
    }
}

LRESULT CALLBACK MainWindow::proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    MainWindow* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        self = static_cast<MainWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    }
    return self ? self->handle(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MainWindow::handle(UINT msg, WPARAM wp, LPARAM lp) {
    if (tray_.taskbarCreated(msg)) return 0; // Explorer restarted: the icon is back
    if (msg == showMessage() && msg != 0) { // a second start of the program
        fromTray();
        return 0;
    }
    if (msg == Updater::message() && msg != 0) {
        updateEvent(wp);
        return 0;
    }
    LRESULT themed = 0;
    if (metal_.handle(hwnd_, msg, wp, lp, themed)) return themed; // brushed aluminium, 3D buttons
    switch (msg) {
    case WM_CREATE:
        dpi_ = GetDpiForWindow(hwnd_);
        createControls();
        setFonts();
        return 0;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) toTray(); // minimised = into the notification area
        else layout();
        return 0;
    case TrayIcon::kMessage:
        switch (LOWORD(lp)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            fromTray();
            break;
        case NIN_BALLOONUSERCLICK: // the message about a new version: About, where Install update is
            if (updater_.state() == Updater::State::Available) about_.show(hwnd_, ini_);
            break;
        case WM_CONTEXTMENU:
            trayMenu(GET_X_LPARAM(wp), GET_Y_LPARAM(wp));
            break;
        default:
            break;
        }
        return 0;
    case WM_GETMINMAXINFO: {
        // the smallest window that still shows every stage row and a readable spectrum (client, 2026-10-26); one
        // channel narrower than two decks; larger is always allowed
        MINMAXINFO* mm = reinterpret_cast<MINMAXINFO*>(lp);
        int statusH = px(22);
        if (status_) {
            RECT sr;
            GetWindowRect(status_, &sr);
            statusH = sr.bottom - sr.top;
        }
        RECT r{0, 0, settings_.decks == 1 ? px(kMinWidthOne) : px(kMinWidthTwo),
               meterTop() + meterViewMinHeight(dpi_) + px(12) + statusH};
        AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi_);
        mm->ptMinTrackSize = {r.right - r.left, r.bottom - r.top};
        return 0;
    }
    case WM_DPICHANGED: {
        dpi_ = HIWORD(wp);
        setFonts();
        tips_.setDpi(dpi_);
        const RECT* r = reinterpret_cast<const RECT*>(lp);
        SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        layout();
        return 0;
    }
    case WM_COMMAND:
        command(LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_TIMER:
        applog::beat(); // the GUI thread is alive (applog's watchdog notices when this stops)
        if (wp == kStartTimer) {
            recoverAudio();
            return 0;
        }
        if (wp == kVolumeTimer) {
            // (not followed: the volume is only shown in the status bar - every fourth look is enough for that)
            static unsigned looks = 0;
            if (settings_.followsVolume() || looks++ % 4 == 0) updateVolume();
            return 0;
        }
        if (wp == kTimer) {
            audio_.poll();
            updateMeters();
            analysisWindow_.refresh();
            spectrumWindow_.refresh();
            editor_.tick(); // the tabs' graphs
            colourEditor_.tick();
            sampleHealth();
            if (ticks_++ % 10 == 0) {
                measureCpu();
                updateStatus();
                audioWindow_.refresh();
                about_.refresh(); // the download's percentage
                // the daily update check (a test run asks only a test server of its own settings)
                if (settings_.checkUpdates && GetTickCount64() >= nextCheck_ && !updater_.busy() &&
                    (!testRun_ || !settings_.updateUrl.empty()))
                    checkForUpdate();
            }
        }
        return 0;
    case WM_CLOSE: // the close box hides the window, the audio goes on; Shutdown really closes
        if (quitting_) DestroyWindow(hwnd_);
        else toTray();
        return 0;
    case WM_CONTEXTMENU: { // a right-click anywhere on the window (its controls pass it up): Setup, Shutdown
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (pt.x == -1 && pt.y == -1) { // from the keyboard: at the window's top left
            pt = {px(40), px(40)};
            ClientToScreen(hwnd_, &pt);
        }
        windowMenu(pt.x, pt.y);
        return 0;
    }
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_ENDSESSION: // Windows logs off or shuts down, or setup replaces the program: save and end
        if (wp) {
            quitting_ = true;
            DestroyWindow(hwnd_);
        }
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd_, kTimer);
        KillTimer(hwnd_, kStartTimer);
        KillTimer(hwnd_, kVolumeTimer);
        tray_.remove();
        if (iconSmall_) DestroyIcon(iconSmall_);
        iconSmall_ = nullptr;
        winVolume_.close(); // COM objects go before the apartment ends (main)
        // StartAudio keeps the user's last Start / Stop: a device that was not there (yet) when Windows started does
        // not switch the start at program start off
        save();
        if (font_) DeleteObject(font_);
        if (bold_) DeleteObject(bold_);
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

void MainWindow::createControls() {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    auto make = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int id) {
        return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, hwnd_,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    };
    for (int d = 0; d < 2; ++d) {
        Strip& s = strips_[d];
        s.title = make(L"STATIC", deckName(d).c_str(), SS_LEFT, 0);
        s.route = make(L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS | SS_NOPREFIX | SS_NOTIFY, 0);
        s.routeOut = make(L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS | SS_NOPREFIX | SS_NOTIFY, 0);
        // checked = bypassed: "Bypass On", red (theme::setBypass)
        s.processing = make(L"BUTTON", L"Bypass Off",BS_OWNERDRAW | WS_TABSTOP, idOf(d, iProcessing));
        // "Analysis", the window's name (client, 2026-10-30; was "Graphs")
        s.graphs = make(L"BUTTON", L"Analysis", BS_OWNERDRAW | WS_TABSTOP, idOf(d, iGraphs));
        s.soundLabel = make(L"STATIC", L"Sound", SS_LEFT | SS_CENTERIMAGE, 0);
        s.sound = make(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, idOf(d, iSound));
        s.edit = make(L"BUTTON", L"Edit...", BS_OWNERDRAW | WS_TABSTOP, idOf(d, iEdit));
        s.parts = make(L"STATIC", L"", SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX | SS_NOTIFY, 0);
        for (HWND b : {s.processing, s.graphs, s.edit}) theme::makeButton(b);
        theme::makeCombo(s.sound);
        s.meter = createMeterView(hwnd_, idOf(d, iMeter));
        fillSounds(d);
    }
    // (its own tooltip shows the whole line when it does not fit - tenth outside review: a message at its end was cut)
    status_ = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP | SBARS_TOOLTIPS, 0, 0,
                              0, 0, hwnd_, nullptr, inst, nullptr);

    tips_.create(hwnd_);
    for (int d = 0; d < 2; ++d) {
        Strip& s = strips_[d];
        for (HWND h : {s.route, s.routeOut})
            tips_.add(h, L"Where this deck's audio comes from (In) and where it goes (Out). Change it in Setup (right-click "
                         L"the window). With linked presets (Setup) deck A's controls count for both decks.");
        tips_.add(s.sound,
                  L"The sound this deck plays: a loudness preset (the target loudness and every stage's values) with an "
                  L"EQ, under one name. Shipped, from quiet to loud: Leeuwarden (DAB+, Neutral), Den Haag (Gentle, "
                  L"Warm), Middelburg (Gentle, Quiet), Haarlem (Light, Vocal), Maastricht (Light, Oldies), Assen (Web "
                  L"Stream, Less mid), Zwolle (Medium, Auto), Lelystad (Medium, Neutral), Arnhem (FM Station, Bright), "
                  L"Utrecht (Loud, Bass+), 's-Hertogenbosch (Loud, Warm), Groningen (Very Loud, Bass+); your own follow. A "
                  L"new choice is heard at once, without a click. With linked presets (Setup) both decks change.");
        tips_.add(s.parts, L"The sound's loudness preset and EQ. Edit... sets them apart, and opens their windows.");
        tips_.add(s.processing,
                  L"Bypass Off (green): the deck runs through its chain.\nBypass On (red): the input goes out "
                  L"unchanged (bit-exact), delayed by the same limiter look-ahead, so switching never shifts the sound "
                  L"in time. Saved per deck; with linked presets deck A's switch counts for both.");
        tips_.add(s.graphs,
                  L"Opens the analysis window: for each deck the signal chain step "
                  L"by step, the compressor's curve, loudness and gains of the last 60 s, the goniometer with "
                  L"correlation and stereo width.");
        tips_.add(s.edit, L"Opens the Sound window: this deck's sound with its loudness preset and EQ, each with its "
                          L"list and an Edit button (the loudness window: the stage switches and every value; the EQ "
                          L"window); Save as, Rename, Delete and Reset of the sound.");
    }
}

void MainWindow::setFonts() {
    if (font_) DeleteObject(font_);
    if (bold_) DeleteObject(bold_);
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0, dpi_);
    font_ = CreateFontIndirectW(&ncm.lfMessageFont);
    LOGFONTW lf = ncm.lfMessageFont;
    lf.lfWeight = FW_SEMIBOLD;
    lf.lfHeight = lf.lfHeight * 13 / 10;
    bold_ = CreateFontIndirectW(&lf);
    auto set = [&](HWND h, HFONT f) {
        if (h) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
    };
    for (Strip& s : strips_) {
        set(s.title, bold_);
        for (HWND h : {s.route, s.routeOut, s.soundLabel, s.sound, s.parts, s.processing, s.graphs, s.edit}) set(h, font_);
    }
    set(status_, font_);
}

void MainWindow::layout() {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    SendMessageW(status_, WM_SIZE, 0, 0);
    RECT sr;
    GetWindowRect(status_, &sr);
    const int statusH = sr.bottom - sr.top;
    const int m = px(12), gap = px(6), rowH = px(28);
    const int strips = settings_.decks; // one channel: deck A's strip over the whole width
    const int stripW = strips == 1 ? rc.right - 2 * m : (rc.right - 3 * m) / 2;
    layoutDecks_ = strips;
    for (int d = 0; d < strips; ++d) {
        Strip& s = strips_[d];
        const int x0 = m + d * (stripW + m);
        int y = m;
        // Deck A  route .......... [Analysis] [Bypass]
        const int bypassW = px(90), graphsW = px(90);
        // the route as two lines, In and Out, right after the title (client, 2026-10-27: "in and out on 2 lines, on a
        // small screen it does not fit - and more to the left")
        int titleW = 0; // the widest title, so both strips' routes start at the same place
        for (const wchar_t* t : {L"Deck A", L"Deck B", L"Channel"})
            titleW = std::max(titleW, static_cast<int>(textSize(hwnd_, bold_, t).cx) + px(4));
        const int routeX = x0 + titleW + px(10), lineH = textSize(hwnd_, font_, L"").cy;
        const int routeW = std::max(0, x0 + stripW - bypassW - graphsW - 2 * gap - routeX);
        const int routeY = y + (rowH - 2 * lineH) / 2;
        MoveWindow(s.title, x0, y - px(5), titleW, rowH, TRUE); // a little higher (client: "Deck A and B a bit up")
        MoveWindow(s.route, routeX, routeY, routeW, lineH, TRUE);
        MoveWindow(s.routeOut, routeX, routeY + lineH, routeW, lineH, TRUE);
        MoveWindow(s.graphs, x0 + stripW - bypassW - gap - graphsW, y, graphsW, rowH, TRUE);
        MoveWindow(s.processing, x0 + stripW - bypassW, y, bypassW, rowH, TRUE);
        y += rowH + gap;
        // Sound [....] [Edit...]  Loudness preset, EQ
        const int labelW = px(48), editW = px(70);
        const int soundW = std::max(px(140), (stripW - labelW - editW - 3 * gap) * 11 / 20);
        int x = x0;
        MoveWindow(s.soundLabel, x, y, labelW, rowH, TRUE);
        x += labelW + gap;
        MoveWindow(s.sound, x, y, soundW, px(400), TRUE);
        x += soundW + gap;
        MoveWindow(s.edit, x, y, editW, rowH, TRUE);
        x += editW + gap + px(4);
        MoveWindow(s.parts, x, y, std::max(0, x0 + stripW - x), rowH, TRUE);
        y += rowH + gap; // = meterTop()
        MoveWindow(s.meter, x0, y, stripW, rc.bottom - statusH - m - y, TRUE);
    }
    const int parts[1] = {-1};
    SendMessageW(status_, SB_SETPARTS, 1, reinterpret_cast<LPARAM>(parts));
    // the whole window again: the metal is drawn for the new size, and a moved button leaves no piece of itself
    // behind (client, 2026-10-26: after a resize part of the old Bypass button stayed beside the new one)
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

// The sounds, and - for a deck whose two parts no sound holds - one more entry with those two, chosen.
void MainWindow::fillSounds(int d) {
    HWND c = strips_[d].sound;
    if (!c) return;
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    for (const Sound& s : settings_.sounds) SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(fromUtf8(s.name).c_str()));
    const DeckSettings& k = settings_.deck[d];
    if (!settings_.findSound(k.sound)) {
        const std::wstring none = L"(" + fromUtf8(k.preset) + L", " + fromUtf8(k.colour) + L")";
        SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(none.c_str()));
    }
}

void MainWindow::command(int id, int code) {
    if (id == mExit) {
        quitting_ = true;
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        return;
    }
    if (id == mOpen) {
        fromTray();
        return;
    }
    if (id == mAbout) {
        about_.show(hwnd_, ini_);
        return;
    }

    if (id == mAudio) {
        audioWindow_.show(hwnd_);
        return;
    }
    if (id == mHealth) {
        healthWindow_.show(hwnd_);
        return;
    }
    if (id == mAnalysis) {
        analysisWindow_.show(hwnd_);
        return;
    }
    if (id == mSpectrum) {
        spectrumWindow_.show(hwnd_, 0);
        return;
    }
    if (id < 1000) return;
    const int d = (id - 1000) / 100, item = (id - 1000) % 100;
    if (d < 0 || d > 1) return;
    Strip& s = strips_[d];
    if (item == iSound && code == CBN_SELCHANGE) {
        const LRESULT sel = SendMessageW(s.sound, CB_GETCURSEL, 0, 0);
        if (sel >= 0 && static_cast<size_t>(sel) < settings_.sounds.size()) {
            chooseSound(d, settings_.sounds[static_cast<size_t>(sel)].name);
            fillSounds(0); // a deck that had no sound has one now: its extra entry goes
            fillSounds(1);
            refreshStrip(0);
            refreshStrip(1);
        }
    } else if (item == iGraphs && code == BN_CLICKED) { // the analysis window
        analysisWindow_.show(hwnd_);
    } else if (item == iProcessing && code == BN_CLICKED) {
        settings_.deck[d].processing = !settings_.deck[d].processing; // red "Bypass On" = bypassed
        save();
        applyAll(); // linked: deck A's switch counts for both decks
    } else if (item == iMeter && code == kMeterOpenRow + kMeterSpectrum) { // the spectrum: the spectrum window
        spectrumWindow_.show(hwnd_, d);
    } else if (item == iMeter && code >= kMeterOpenRow && code < kMeterOpenRow + kMeterTargets) { // a row or bar clicked
        editor_.show(hwnd_, settings_.deck[d].preset, d, meterStage(code - kMeterOpenRow));
    } else if (item == iMeter && (code == kMeterGainMoved || code == kMeterGainSet)) { // the L and R faders
        double left = 0, right = 0;
        meterViewGain(s.meter, left, right);
        setDeckGain(d, left, right, code == kMeterGainSet);
    } else if (item == iMeter && code == kMeterGainLink) { // their Link box
        settings_.deck[d].gainLink = meterViewLink(s.meter);
        save();
    } else if (item == iMeter && code == kMeterMono) { // the Mono box under it: heard at once (a 20 ms ramp)
        settings_.deck[d].mono = meterViewMono(s.meter);
        save();
        applyDeck(d);
    } else if (item == iEdit && code == BN_CLICKED) { // the Sound window
        soundWindow_.show(hwnd_, settings_.deck[d].sound, d);
    }
}

void MainWindow::applyAll() {
    if (layoutDecks_ != settings_.decks) { // two decks <-> one channel: the minimum size changed too
        RECT w;
        GetWindowRect(hwnd_, &w);
        if (!IsZoomed(hwnd_))
            SetWindowPos(hwnd_, nullptr, 0, 0, w.right - w.left, w.bottom - w.top,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
    }
    if (linked()) { // one set of controls, deck A's: deck B follows its sound and processing switch
        settings_.deck[1].sound = settings_.deck[0].sound;
        settings_.deck[1].preset = settings_.deck[0].preset;
        settings_.deck[1].colour = settings_.deck[0].colour;
        settings_.deck[1].processing = settings_.deck[0].processing;
    }
    applyDeck(0);
    applyDeck(1);
    updateStatus();
}

void MainWindow::applyDeck(int d) {
    DeckControl c;
    c.lookMs = settings_.lookAheadMs;
    c.oversampling = settings_.oversampling;
    c.mono = settings_.deck[d].mono;
    c.processing = settings_.deck[d].processing;
    c.gainL = settings_.deck[d].gainL; // the deck's L and R faders
    c.gainR = settings_.deck[d].gainR;
    audio_.setDeck(d, settings_.deckValues(d), c); // its preset with its colour
    refreshStrip(d);
}

void MainWindow::refreshStrip(int d) {
    Strip& s = strips_[d];
    const DeckSettings& k = settings_.deck[d];
    // its sound - or the extra last entry, its two parts, when no sound holds them
    int sel = -1;
    for (size_t i = 0; i < settings_.sounds.size(); ++i)
        if (settings_.sounds[i].name == k.sound) sel = static_cast<int>(i);
    const bool extra = SendMessageW(s.sound, CB_GETCOUNT, 0, 0) != static_cast<LRESULT>(settings_.sounds.size());
    if (sel < 0 || extra) fillSounds(d); // the extra entry comes, goes, or shows the parts as they are now
    if (sel < 0) sel = static_cast<int>(SendMessageW(s.sound, CB_GETCOUNT, 0, 0) - 1);
    if (SendMessageW(s.sound, CB_GETCURSEL, 0, 0) != sel) SendMessageW(s.sound, CB_SETCURSEL, static_cast<WPARAM>(sel), 0);
    std::wstring parts = fromUtf8(k.preset) + L", " + fromUtf8(k.colour);
    // an EQ with a count of its own says so ("MB": as many as the loudness preset's MB Compressor, nothing to add)
    const Preset* eq = settings_.find(k.colour, PresetKind::Colour);
    if (eq && eq->values[pToneBands] >= kToneMbRule + 0.5)
        parts += L" (" + std::to_wstring(tonePointCount(eq->values)) + L" bands)";
    wchar_t now[256] = {};
    GetWindowTextW(s.parts, now, 256);
    if (parts != now) SetWindowTextW(s.parts, parts.c_str());
    theme::setBypass(s.processing, !k.processing);
    // one channel: deck B's strip is not there; linked presets: one set of controls, on deck A
    const bool gone = d == 1 && settings_.decks == 1, single = gone || (d == 1 && linked());
    for (HWND h : {s.soundLabel, s.sound, s.parts, s.edit, s.processing, s.graphs})
        ShowWindow(h, single ? SW_HIDE : SW_SHOW);
    for (HWND h : {s.title, s.route, s.routeOut, s.meter}) ShowWindow(h, gone ? SW_HIDE : SW_SHOW);
    if (d == 0) SetWindowTextW(s.title, settings_.decks == 1 ? L"Channel" : L"Deck A");
    std::wstring in, out; // each side names its API
    if (settings_.api == "ASIO") {
        const int inPair = d == 0 ? settings_.inputA : settings_.inputB;
        const int outPair = d == 0 ? settings_.outputA : settings_.outputB;
        const SysInputs sysIn = sysInputsFrom(settings_);
        if (!sysIn.device[d].empty()) // an input device of another API (drift-corrected)
            in = fromUtf8(std::string(apiName(sysIn.api)) + ": " + sysIn.device[d]);
        else
            in = L"ASIO: inputs " + std::to_wstring(inPair) + L"-" + std::to_wstring(inPair + 1);
        out = L"ASIO: outputs " + std::to_wstring(outPair) + L"-" + std::to_wstring(outPair + 1);
    } else if (settings_.inDevice[d].empty() || settings_.outDevice[d].empty()) {
        in = fromUtf8(settings_.api) + L": no devices (not used)";
    } else {
        in = fromUtf8(settings_.api + ": " + settings_.inDevice[d]);
        // what runs: on the fallback output that one
        const bool other = audio_.systemRunning() && audio_.sys().info(d).running && audio_.sys().info(d).output != settings_.outDevice[d];
        out = fromUtf8(settings_.api + ": " + (other ? audio_.sys().info(d).output + " (fallback)" : settings_.outDevice[d]));
    }
    if (d == 1 && linked()) (out.empty() ? in : out) += L"   (linked to deck A)"; // deck B has no controls: say why
    SetWindowTextW(s.route, out.empty() ? in.c_str() : (L"In:  " + in).c_str());
    SetWindowTextW(s.routeOut, out.empty() ? L"" : (L"Out: " + out).c_str());
}

void MainWindow::updateMeters() {
    for (int d = 0; d < 2; ++d) {
        MeterViewData data;
        data.m = audio_.meters(d);
        const PresetValues v = settings_.valuesOf(settings_.deck[d].preset);
        data.target = v[pTarget];
        data.ceiling = v[pLimCeiling];
        data.levRange = v[pLevRange];
        data.inputGain = settings_.deck[d].processing ? v[pInputGain] : 0.0; // bypassed: nothing is applied
        data.gainFaders = true;
        data.gainL = settings_.deck[d].gainL;
        data.gainR = settings_.deck[d].gainR;
        data.gainLink = settings_.deck[d].gainLink;
        data.mono = settings_.deck[d].mono;
        if (data.m.bands == 0) data.m.bands = static_cast<int>(v[pDensBands]); // before the first meter record
        for (int k = 0; k < kStageCount; ++k) data.stageOn[k] = v[kStageParam[k]] >= 0.5;
        data.processing = settings_.deck[d].processing;
        data.audio = audio_.audioActive();
        const DeckAnalysis& an = audio_.analysis(d);
        data.spectrum = data.audio && data.m.live && an.specOut.frames() > 0;
        data.specIn = an.specIn.points();
        data.specOut = an.specOut.points();
        for (int k = 0; k < kMaxSplits; ++k) data.splits[k] = v[static_cast<size_t>(pDensSplit1 + k)];
        data.colourValues = settings_.deckValues(d);
        for (int k = 0; k < kTonePoints; ++k) data.autoDb[k] = data.m.autoToneDb[k];
        data.fs = audio_.sampleRate() > 0 ? audio_.sampleRate() : 48000.0;
        setMeterView(strips_[d].meter, data);
    }
}

// Once a second: the audio's health into the history of the Health window's graphs.
void MainWindow::sampleHealth() {
    const ULONGLONG now = GetTickCount64();
    if (healthLast_ != 0 && now - healthLast_ < 1000) return;
    const double seconds = healthLast_ != 0 ? static_cast<double>(now - healthLast_) * 1e-3 : 1.0;
    healthLast_ = now;
    HealthReading r;
    r.running = audio_.audioActive();
    r.probeOn = latencyProbe_.running();
    r.probeMs = latencyProbe_.takePeakMs();
    if (r.running) {
        const EngineHealth h = audio_.health();
        r.peakPercent = audio_.takePeakPercent();
        r.lateMs = std::max(0.0, audio_.takeLateMs());
        r.periodMs = audio_.periodMs();
        r.busySeconds = h.busySeconds;
        r.overHalf = h.overHalf;
        r.late = h.late;
        r.refused = h.refused;
#if AP_HAVE_ASIO
        r.resyncs = audio_.host().resyncs();
        r.overloads = audio_.host().overloads();
#endif
        for (int d = 0; d < 2; ++d) {
            if (!audio_.asyncInput(d)) continue;
            const AsyncInputState a = audio_.asyncState(d);
            r.input[d].on = a.active; // (filling up after the start or an underrun: no drift or fill to speak of)
            r.input[d].driftPpm = a.driftPpm;
            r.input[d].fillMs = a.fillMs;
            r.input[d].targetMs = a.targetMs;
            r.input[d].underruns = a.underruns;
            r.input[d].overruns = a.overruns;
        }
    }
    healthHistory_.add(r, seconds);
    healthWindow_.refresh();
    tickReport(); // a report asked for: write it once its device lists are in
}

// ---- System report... (sysreport.h) ----

// Reading the device lists of every API takes a few hundred milliseconds each, so a thread does it; the file is
// written in tickReport when they are in. Nothing slow on the window thread (design 6.2).
void MainWindow::startReport(HWND owner) {
    if (reportDevices_.valid()) return; // one at a time
    reportOwner_ = owner ? owner : hwnd_;
    applog::write("a system report was asked for");
    reportDevices_ = std::async(std::launch::async, [] {
        std::vector<ReportApi> apis;
#if AP_HAVE_ASIO
        ReportApi asio;
        asio.name = "ASIO drivers (read from the registry; no driver is opened)";
        for (const AsioDriverEntry& d : AsioHost::drivers()) asio.in.push_back({d.name, false, toUtf8(d.path)});
        apis.push_back(asio);
#endif
        for (AudioApi api : {AudioApi::Wasapi, AudioApi::DirectSound, AudioApi::Mme}) {
            ReportApi a;
            a.name = apiName(api);
            std::vector<SysDevice> ins, outs;
            std::string err;
            if (!SysAudio::devices(api, ins, outs, err)) {
                a.error = err.empty() ? "the devices could not be read" : err;
                apis.push_back(a);
                continue;
            }
            for (const SysDevice& d : ins) {
                std::string note;
                if (api == AudioApi::Wasapi) {
                    const SysAudio::EnginePeriods p = SysAudio::inputPeriods(d.name);
                    char b[200];
                    if (p.known)
                        std::snprintf(b, sizeof b,
                                      "shared periods at %u Hz: default %u, step %u, shortest %u, longest %u frames "
                                      "(%.2f .. %.2f ms)",
                                      p.rate, p.defaultFrames, p.stepFrames, p.minFrames, p.maxFrames,
                                      1000.0 * p.minFrames / p.rate, 1000.0 * p.maxFrames / p.rate);
                    else
                        std::snprintf(b, sizeof b, "shared periods: not given (no low-latency mode)");
                    note = b;
                }
                a.in.push_back({d.name, d.isDefault, note});
            }
            for (const SysDevice& d : outs) a.out.push_back({d.name, d.isDefault, {}});
            apis.push_back(a);
        }
        return apis;
    });
}

void MainWindow::tickReport() {
    if (!reportDevices_.valid() || reportDevices_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    ReportInput in;
    in.apis = reportDevices_.get();
    SYSTEMTIME t;
    GetLocalTime(&t);
    char when[64], stamp[32];
    std::snprintf(when, sizeof when, "%04d-%02d-%02d %02d:%02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                  t.wSecond);
    std::snprintf(stamp, sizeof stamp, "%04d%02d%02d-%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                  t.wSecond);
    in.madeAt = when;
    in.version = AP_VERSION_STRING;
    in.who = "program";
    in.windows = windowsVersion();
    in.computer = computerDescription();
    const std::filesystem::path& ini = ini_; // the file in use, so a test run writes beside its own
    in.settingsFile = ini.string();
    in.logFile = applog::isOpen() ? applog::file().string() : std::string();
    in.state = audioWindow_.healthState();
    in.counters = audioWindow_.healthCounters();
    in.history = historyLines(healthHistory_);
    if (!in.logFile.empty()) in.logTail = tailOf(applog::file(), 400);
    in.settingsText = textOf(ini, 512 * 1024);
    const std::filesystem::path file = reportFile(ini, stamp);
    const std::string text = systemReport(in);
    HWND owner = reportOwner_ ? reportOwner_ : hwnd_;
    reportOwner_ = nullptr;
    std::ofstream out(file, std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) {
        applog::write("the system report could not be written: " + file.string());
        placement::messageBox(owner, L"The report could not be written. Is the folder full or read-only?",
                              L"System report", MB_OK | MB_ICONWARNING);
        return;
    }
    out.close();
    applog::write("system report written: " + file.string());
    const std::wstring message = L"The report is written:\n\n" + file.wstring() +
                                 L"\n\nIt holds this computer's audio devices, what DJAP did and its settings. "
                                 L"Send this file when something went wrong.\n\nShall I show it in Explorer?";
    if (placement::messageBox(owner, message.c_str(), L"System report", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
        const std::wstring arg = L"/select,\"" + file.wstring() + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
    }
}

void MainWindow::fillHealthDemo() {
    HealthReading r;
    r.running = true;
    r.probeOn = true;
    r.periodMs = 2.9;
    for (int t = 0; t < 900; ++t) {
        r.probeMs = 0.15 + 0.05 * std::sin(t * 0.2) + (t % 131 == 0 ? 0.9 : 0.0);
        r.lateMs = 0.1 + 0.05 * std::sin(t * 0.3) + (t == 640 ? 3.4 : 0.0);
        r.peakPercent = 18.0 + 6.0 * std::sin(t * 0.05) + (t % 97 == 0 ? 25.0 : 0.0);
        r.busySeconds += 0.06 + 0.01 * std::sin(t * 0.03);
        r.overHalf += t == 400 || t == 640 ? 1 : 0;
        r.late += t == 640 ? 1 : 0;
        for (int d = 0; d < 2; ++d) {
            r.input[d].on = true;
            r.input[d].driftPpm = (d == 0 ? -29.0 : 12.0) + 1.5 * std::sin(t * 0.01 + d);
            r.input[d].targetMs = d == 0 ? 13.2 : 9.5;
            r.input[d].fillMs = r.input[d].targetMs + 0.6 * std::sin(t * 0.04 + d);
            r.input[d].underruns += d == 1 && t == 640 ? 1 : 0;
        }
        healthHistory_.add(r, 1.0);
    }
}

// The program's CPU use (all its threads, the audio included) as a share of the whole computer, as Task Manager shows
// it: the process's kernel + user time against the wall time and the number of logical processors, over at least 1 s.
void MainWindow::measureCpu() {
    FILETIME created, exited, kernel, user, now;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return;
    GetSystemTimeAsFileTime(&now);
    auto u64 = [](const FILETIME& f) { return (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    const unsigned long long busy = u64(kernel) + u64(user), wall = u64(now);
    if (cpuLastWall_ != 0 && wall - cpuLastWall_ < 10000000ull) return; // 100 ns units: a second at least
    // the audio thread on its own (client, 2026-10-28: "can you show the core DJAP runs on"): its processing time
    // against the wall time - the share of the one core it runs on - and that core (it may move between cores)
    const bool running = audio_.deviceRunning() || audio_.systemRunning();
    const EngineHealth h = audio_.health();
    if (running && cpuLastWall_ != 0 && wall > cpuLastWall_ && audioLastBusy_ >= 0.0 && h.busySeconds >= audioLastBusy_)
        audioPercent_ = 100.0 * (h.busySeconds - audioLastBusy_) / (static_cast<double>(wall - cpuLastWall_) * 1e-7);
    else if (!running)
        audioPercent_ = -1.0;
    audioLastBusy_ = running ? h.busySeconds : -1.0;
    audioCore_ = running ? h.core : -1;
    if (cpuLastWall_ != 0 && wall > cpuLastWall_) {
        const DWORD cpus = std::max<DWORD>(1, GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
        cpuPercent_ = 100.0 * static_cast<double>(busy - cpuLastBusy_) / static_cast<double>(wall - cpuLastWall_) / cpus;
    }
    cpuLastBusy_ = busy;
    cpuLastWall_ = wall;
}

// The status bar (client, 2026-10-27): the Windows volume and the program's CPU use; the audio's state is in the
// Setup window. A message that needs attention (an error, a start that is retried, a new version) comes after them.
void MainWindow::updateStatus() {
    if (!status_) return;
    // the audio runs (however it was started): a message that it did not start is past
    if (!message_.empty() && (audio_.deviceRunning() || audio_.systemRunning())) message_.clear();
    std::wstring notes; // also shown in the Setup window
    if (!message_.empty()) notes += fromUtf8(message_);
    if (!saveError_.empty()) notes += (notes.empty() ? L"" : L"\n") + fromUtf8(saveError_);
    audioWindow_.setNotes(notes);
    wchar_t b[160];
    if (!winVolume_.valid()) swprintf(b, 160, L"Windows volume: unknown");
    else if (winVolume_.muted()) swprintf(b, 160, L"Windows volume: muted");
    else swprintf(b, 160, L"Windows volume %.0f %%", winVolume_.percent());
    std::wstring line = b;
    if (cpuPercent_ >= 0.0) {
        swprintf(b, 160, L"   |   CPU %.1f %%", cpuPercent_);
        line += b;
    }
    if (audioPercent_ >= 0.0 && audioCore_ >= 0) { // the audio thread: its share of the core it runs on
        swprintf(b, 160, L"   |   audio %.1f %% of core %d%s", audioPercent_, audioCore_, coreKind(audioCore_));
        line += b;
    }
    if (!audio_.deviceError().empty()) line += L"   |   " + fromUtf8(audio_.deviceError());
    if (!message_.empty()) line += L"   |   " + fromUtf8(message_);
    if (updater_.state() == Updater::State::Available)
        line += L"   |   DJAP " + fromUtf8(updater_.release().version) + L" is available (right-click: About DJAP)";
    if (!saveError_.empty()) line += L"   |   " + fromUtf8(saveError_);
    // ten minutes of silence on every deck while the audio runs
    const ULONGLONG now = GetTickCount64();
    bool silent = audio_.deviceRunning() || audio_.systemRunning();
    for (int d = 0; d < settings_.decks && silent; ++d)
        silent = audio_.meters(d).inM < -70.0 && audio_.meters(d).outM < -70.0;
    if (!silent) quietSince_ = now;
    if (silent && now - quietSince_ >= 10ull * 60 * 1000) line += L"   |   Is the party over?";
    SendMessageW(status_, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(line.c_str()));
    SendMessageW(status_, SB_SETTIPTEXTW, 0, reinterpret_cast<LPARAM>(line.c_str())); // shown only when cut off
    updateTrayTip();
    // the title bar: the version, and a newer one when GitHub has it (client, 2026-11-14)
    const std::wstring title = L"DJAP (DJ Audio Processor) " + fromUtf8(AP_VERSION_STRING) + updateTitleNote(updater_);
    if (title != title_) {
        title_ = title;
        SetWindowTextW(hwnd_, title_.c_str());
    }
}

// The tray icon's tooltip: whether the audio runs and what each deck uses.
void MainWindow::updateTrayTip() {
    const bool running = audio_.simulating() || audio_.systemRunning() || audio_.deviceRunning();
    std::wstring t = running ? L"DJAP - audio running" : L"DJAP - audio stopped";
    const int decks = settings_.decks == 1 ? 1 : 2;
    for (int d = 0; d < decks; ++d) {
        const DeckSettings& k = settings_.deck[d];
        t += L"\n" + (decks == 1 ? std::wstring(L"Sound") : deckName(d)) + L": ";
        if (!k.processing) t += L"bypass";
        else if (!k.sound.empty()) t += fromUtf8(k.sound);
        else t += fromUtf8(k.preset) + L", " + fromUtf8(k.colour);
    }
    tray_.setTip(t);
}

void MainWindow::toTray() {
    ShowOwnedPopups(hwnd_, FALSE); // the Audio, preset and analysis windows go too
    ShowWindow(hwnd_, SW_HIDE);
    if (!settings_.trayHintShown) { // once: where the program went
        tray_.balloon(L"DJAP keeps running",
                      L"The audio goes on. Click the icon here to open the window; right-click it to shut DJAP down.");
        settings_.trayHintShown = true;
        save();
    }
}

void MainWindow::fromTray() {
    ShowWindow(hwnd_, placement::showCommand(hwnd_));
    ShowOwnedPopups(hwnd_, TRUE);
    SetForegroundWindow(hwnd_);
}

void MainWindow::checkForUpdate() {
    nextCheck_ = GetTickCount64() + 24ull * 3600 * 1000; // once a day
    // [Updates] Url (a local test server) counts only in a test run (--ini / --simulate): in the user's own settings it
    // would let anything that can edit the file point the updater at a server of its own (outside review)
    updater_.check(hwnd_, testRun_ ? settings_.updateUrl : std::string(), AP_VERSION_STRING);
    audioWindow_.refresh();
    about_.refresh();
}

void MainWindow::installUpdate() {
    HWND owner = about_.hwnd() ? about_.hwnd() : hwnd_;
    if (audio_.simulating()) { // a test's simulation is never ended by an update
        placement::messageBox(owner, L"End the simulation first: the update closes DJAP.", L"Update",
                              MB_OK | MB_ICONINFORMATION);
        return;
    }
    // while the audio runs (client, 2026-10-26: "after the online update, start the audio again automatically"): it
    // stops when the setup starts and the new version starts it again (StartAudio stays on, startSavedAudio)
    if (audio_.deviceRunning() &&
        placement::messageBox(owner,
                              L"The audio stops while DJAP updates - usually less than half a minute - and starts again "
                              L"by itself with the new version.\n\nInstall the update now?",
                              L"Update", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    updater_.download(hwnd_);
}

void MainWindow::updateEvent(WPARAM what) {
    audioWindow_.refresh();
    about_.refresh();
    updateStatus();
    if (what == 0 && updater_.state() == Updater::State::Available) { // once per new version
        const std::string v = updater_.release().version;
        if (v != notified_) {
            notified_ = v;
            tray_.balloon(L"DJAP " + fromUtf8(v) + L" is available",
                          L"Click here (or right-click the window: About DJAP) to install it. Nothing is installed "
                          L"until you click Install update.");
        }
    }
    if (what == 1 && updater_.state() == Updater::State::Ready) {
        // running audio stops when the program ends (fade-out); StartAudio stays on, so the new version starts it
        std::string err;
        if (updater_.launch(testRun_ ? ini_ : std::filesystem::path(), err)) { // the setup waits for this program to end, installs, starts it again
            quitting_ = true;
            DestroyWindow(hwnd_);
            return;
        }
        placement::messageBox(about_.hwnd() ? about_.hwnd() : hwnd_, fromUtf8(err).c_str(), L"Update",
                              MB_OK | MB_ICONWARNING);
    }
    // a download that failed while About was closed: said in a balloon (seventh outside review: nothing showed it)
    if (what == 1 && updater_.state() == Updater::State::Failed && !about_.hwnd())
        tray_.balloon(L"The DJAP update could not be downloaded",
                      fromUtf8(updater_.error()) + L"\nRight-click the window: About DJAP to try again.");
}

// The main window's right-click menu (client, 2026-10-25: no menu bar; "Exit and Setup"; 2026-10-26: Exit is
// called Shutdown; 2026-10-27: About moved here from a button in the Setup window).
void MainWindow::windowMenu(int x, int y) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, mAudio, L"&Setup...");
    AppendMenuW(m, MF_STRING, mHealth, L"&Health...");
    AppendMenuW(m, MF_STRING, mAbout, L"&About DJAP...");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, mExit, L"Shut&down");
    TrackPopupMenuEx(m, TPM_RIGHTBUTTON, x, y, hwnd_, nullptr);
    DestroyMenu(m);
}

void MainWindow::trayMenu(int x, int y) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, mOpen, L"&Open DJAP");
    AppendMenuW(m, MF_STRING, mAudio, L"&Setup...");
    AppendMenuW(m, MF_STRING, mHealth, L"&Health...");
    AppendMenuW(m, MF_STRING, mAbout, L"&About DJAP...");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, mExit, L"Shut&down");
    SetMenuDefaultItem(m, mOpen, FALSE);
    SetForegroundWindow(hwnd_); // else the menu does not close when clicked elsewhere
    const UINT align = GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    TrackPopupMenuEx(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | align, x, y, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(m);
}

// The outputs follow Windows' volume (the volume keys) when chosen - through the decks' Volume faders (client,
// 2026-11-17: "the Windows volume changes the DJAP volume fader"; until then a volume of its own after the chain that
// the faders and the meters did not show; its slider's position as the faders' position: windowsVolume - every press of
// a volume key moves them as far): a change of the Windows volume, and its first look (at the start, or when
// the choice is switched on), moves the faders of both decks (masterVolume: the louder one to it, the other one as
// far); by hand they move as before, until the next change. Its mute silences the outputs after the chain
// (DeckProcessor::setVolume) and leaves the faders as they are. A deck whose input is the default playback device
// itself - a virtual cable that Windows turns down in software - gets that volume undone at its input, so the
// processing sees the music's own level and the volume counts once.
void MainWindow::updateVolume() {
    const bool follow = settings_.followsVolume();
    winVolume_.poll(); // also when the outputs do not follow it: the status bar shows it (client, 2026-10-27)
    const bool on = follow && winVolume_.valid();
    if (on) {
        const double db = windowsVolume(winVolume_.percent() / 100.0); // the slider's position, without the mute
        if (db != fadersAt_) { // (NaN: the first look)
            fadersAt_ = db;
            bool moved = false;
            for (int d = 0; d < 2; ++d) {
                double l = settings_.deck[d].gainL, r = settings_.deck[d].gainR;
                masterVolume(db, l, r);
                if (l != settings_.deck[d].gainL || r != settings_.deck[d].gainR) {
                    setDeckGain(d, l, r, false); // heard at once (the deck's glide), drawn at the next meters
                    moved = true;
                }
            }
            if (moved) fadersSaveAt_ = GetTickCount64() + 1000;
        }
    } else {
        fadersAt_ = std::numeric_limits<double>::quiet_NaN(); // switched on again: the faders take the volume at once
    }
    if (fadersSaveAt_ != 0 && GetTickCount64() >= fadersSaveAt_) { // (and in WM_DESTROY's save)
        fadersSaveAt_ = 0;
        save();
    }
    const SysInputs sysIn = sysInputsFrom(settings_);
    for (int d = 0; d < 2; ++d) {
        double out = 1.0, in = 1.0;
        bool inputMuted = false;
        if (on) {
            out = winVolume_.muted() ? 0.0 : 1.0; // the volume itself is in the faders
            const std::string& input = settings_.api == "ASIO" ? sysIn.device[d] : settings_.inDevice[d];
            if (winVolume_.software() && !input.empty() && input == winVolume_.device()) {
                // the volume the device is set to, also while it is muted: the factor stays what the music needs when
                // it comes back (it went to 1 for the mute and jumped back after it), and the deck is told that its
                // input is silent because of the mute - not because the music stopped (DeckProcessor::setVolume)
                const double level = winVolume_.level();
                if (level > 0.0) in = std::min(kMaxInputVolume, 1.0 / level);
                inputMuted = winVolume_.gain() <= 0.0; // muted, or at 0 %
            }
        }
        audio_.setVolume(d, out, in, inputMuted);
    }
    // the status bar shows the volume: updated at once when it changes
    const double shown = !winVolume_.valid() ? -2.0 : winVolume_.muted() ? -1.0 : std::round(winVolume_.percent());
    if (shown != shownVolume_) {
        shownVolume_ = shown;
        updateStatus();
    }
}

void MainWindow::setMessage(const std::string& text) {
    if (!text.empty() && text != message_) applog::write("status: " + text); // what the status bar tells the user
    message_ = text;
    updateStatus();
}

void MainWindow::holdSaves(const std::string& why) {
    holdSaves_ = why;
    save(); // shows it
}

void MainWindow::save() {
    if (!holdSaves_.empty()) {
        saveError_ = holdSaves_;
        updateStatus();
        return;
    }
    // merged with what a plug-in saved in the same file meanwhile (its own presets and colours)
    auto names = [this] {
        std::vector<std::string> n;
        for (const Preset& p : settings_.presets) n.push_back(p.name);
        for (const Preset& p : settings_.colours) n.push_back("\x01" + p.name);
        for (const Sound& s : settings_.sounds) n.push_back("\x02" + s.name + "\x03" + s.loudness + "\x03" + s.eq);
        for (const DeckSettings& k : settings_.deck) n.push_back("\x04" + k.sound + "\x03" + k.preset + "\x03" + k.colour);
        return n;
    };
    const std::vector<std::string> before = names();
    {
        const SettingsLock lock; // a plug-in saving at the same moment waits (settingslock.h)
        saveError_ = settings_.saveMerged(ini_, base_, Settings::SaveRole::Owner)
                         ? std::string()
                         : "settings not saved: " + toUtf8(ini_.wstring());
    }
    if (names() != before) { // a plug-in's new, renamed or deleted presets or sounds: the lists show them
        fillSounds(0);
        fillSounds(1);
        applyAll(); // a sound the plug-in changed: the decks playing it follow (Settings::saveMerged)
        editor_.refresh();
        colourEditor_.refresh();
        soundWindow_.refresh();
    }
    updateStatus();
}

} // namespace ap
