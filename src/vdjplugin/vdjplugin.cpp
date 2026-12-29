// SPDX-License-Identifier: GPL-3.0-or-later
#include "vdjplugin.h"

#include "applog.h"
#include "pluginids.h"
#include "resource.h"
#include "version.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

extern HINSTANCE ghInst; // this DLL (vdjentry.cpp)

using namespace Steinberg;

namespace ap::vdj {
namespace {

using namespace ap::plugin; // the core's parameter ids

// The most frames one call is split into; their own example assumes at most 4096. A longer block is processed in
// pieces of this size, so nothing is allocated while the audio runs.
constexpr int kMaxBlock = 8192;
constexpr UINT kApply = WM_APP + 1; // bell_: a parameter set on another thread (wp: its id, lp: its value's bits)
constexpr UINT kTickMs = 100;
const wchar_t* const kClass = L"DJAPVdjWindow";
constexpr DWORD kStyle = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, kExStyle = WS_EX_CONTROLPARENT;

int g_alive = 0; // instances loaded: the window class and the log live while there is one (their GUI thread)

// VirtualDJ's main window: the one with its name (it can have others, a video output); else where the user clicked;
// else the front-most of this thread's windows that stand on their own.
HWND mainWindow() {
    struct Seen {
        HWND named = nullptr, front = nullptr;
    } seen;
    EnumWindows([](HWND w, LPARAM l) -> BOOL { // the front one first
        Seen& s = *reinterpret_cast<Seen*>(l);
        wchar_t text[64] = {};
        if (GetWindowThreadProcessId(w, nullptr) != GetCurrentThreadId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER))
            return TRUE;
        if (GetClassNameW(w, text, 64) && wcscmp(text, kClass) == 0) return TRUE; // the other deck's
        if (!s.front && !(GetWindowLongPtrW(w, GWL_EXSTYLE) & (WS_EX_TOPMOST | WS_EX_TOOLWINDOW))) s.front = w;
        text[0] = 0;
        GetWindowTextW(w, text, 64);
        if (!s.named && wcscmp(text, L"VirtualDJ") == 0) s.named = w;
        return TRUE;
    }, reinterpret_cast<LPARAM>(&seen));
    if (seen.named) return seen.named;
    const HWND clicked = GetForegroundWindow();
    if (clicked && GetWindowThreadProcessId(clicked, nullptr) == GetCurrentThreadId()) {
        const HWND root = GetAncestor(clicked, GA_ROOTOWNER);
        wchar_t cls[64] = {};
        if (root && GetClassNameW(root, cls, 64) && wcscmp(cls, kClass) != 0) return root;
    }
    return seen.front;
}

int placeOf(double v, int count) { // a slider's place in a list of `count`
    const double c = v >= 0.0 ? std::min(v, 1.0) : 0.0;
    return static_cast<int>(std::lround(c * (count - 1)));
}

} // namespace

Plugin::Plugin() {
    SampleRate = 44100; // until the host says otherwise (OnStart)
    SongBpm = 0;
    SongPosBeats = 0.0;
}

Plugin::~Plugin() {
    if (!core_) return;
    running_ = false;
    if (GetCurrentThreadId() != thread_) note("ended on another thread than it was loaded on");
    if (holder_) DestroyWindow(holder_); // the core's window goes with it (proc)
    if (bell_) DestroyWindow(bell_);
    core_->setActive(false);
    core_->terminate();
    core_ = nullptr;
    if (--g_alive == 0) {
        UnregisterClassW(kClass, ghInst); // a class left after the DLL is unloaded points into freed code
        applog::close();
    }
}

void Plugin::note(const std::string& text) const { applog::write("instance " + std::to_string(slot_) + " " + text); }

HRESULT VDJ_API Plugin::OnLoad() {
    if (core_) return S_OK;
    thread_ = GetCurrentThreadId();
    core_ = owned(new ap::plugin::Plugin);
    if (core_->initialize(nullptr) != kResultOk) {
        core_ = nullptr;
        return E_FAIL;
    }
    slot_ = core_->slot();
    if (g_alive++ == 0) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = proc;
        wc.hInstance = ghInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(ghInst, MAKEINTRESOURCEW(IDI_APP));
        wc.lpszClassName = kClass;
        RegisterClassW(&wc);
    }
    pull();
    // in the order VirtualDJ shows them; it may put its kept values into them here
    DeclareParameterSwitch(&bypass_, kIdBypass, "Bypass", "Byp", false);
    DeclareParameterSlider(&sound_, kIdSound, "Sound", "Sound", sound_);
    DeclareParameterSlider(&look_, kIdLook, "Look-ahead", "Look", look_);
    DeclareParameterSwitch(&mono_, kIdMono, "Mono", "Mono", mono_ != 0);
    pull(); // the settings file's choices win
    bell_ = CreateWindowExW(0, kClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, ghInst, this);
    if (bell_) SetTimer(bell_, 1, kTickMs, nullptr);
    double deck = -99;
    const bool known = GetInfo("get_plugindeck", &deck) == S_OK;
    note("plays " + soundText_ + ", look-ahead " + lookText_ + (mono_ ? ", mono" : "") + "; the host's deck: " +
         (known ? std::to_string(static_cast<int>(deck)) : std::string("not told")) + "; thread " +
         std::to_string(thread_));
    return S_OK;
}

HRESULT VDJ_API Plugin::OnGetPluginInfo(TVdjPluginInfo8* info) {
    if (!info) return E_FAIL;
    info->PluginName = "DJAP-VDJ";
    info->Author = "hghaken";
    info->Description = "Loudness and dynamics for a deck: leveller, compressor, MB compressor, de-esser, width, "
                        "bass and a true-peak limiter. Free software (GPL-3.0-or-later).";
    info->Version = AP_VERSION_STRING;
    info->Bitmap = nullptr;
    // last in the deck's chain, where a loudness processor belongs, and still running after the deck stops, so the
    // look-ahead and the release tails flush instead of being cut off
    info->Flags = VDJFLAG_PROCESSLAST | VDJFLAG_PROCESSAFTERSTOP;
    return S_OK;
}

ULONG VDJ_API Plugin::Release() {
    delete this;
    return 0;
}

// ---- the audio ----

HRESULT VDJ_API Plugin::OnStart() {
    if (!core_) return E_FAIL;
    const double fs = SampleRate > 0 ? static_cast<double>(SampleRate) : 48000.0;
    if (!running_ || fs != fs_) {
        running_ = false;
        left_.assign(kMaxBlock, 0.0f); // allocates: the host is not processing yet
        right_.assign(kMaxBlock, 0.0f);
        core_->setActive(false);
        Vst::ProcessSetup setup{Vst::kRealtime, Vst::kSample32, kMaxBlock, fs};
        core_->setupProcessing(setup);
        core_->setActive(true); // prepares the deck, which fades in
        fs_ = fs;
        running_ = true;
        note("started at " + std::to_string(SampleRate) + " Hz");
    } else {
        core_->setProcessing(true); // on again, perhaps in the middle of the music: the deck fades in
    }
    return S_OK;
}

HRESULT VDJ_API Plugin::OnStop() { return S_OK; } // the tail may still be asked for (PROCESSAFTERSTOP)

HRESULT VDJ_API Plugin::OnProcessSamples(float* buffer, int nb) {
    if (!buffer || nb <= 0 || !running_) return S_OK; // never before OnStart: the audio passes untouched
    float* channels[2] = {left_.data(), right_.data()};
    for (int done = 0; done < nb;) {
        const int n = std::min(nb - done, kMaxBlock);
        float* io = buffer + 2 * static_cast<size_t>(done);
        for (int i = 0; i < n; ++i) {
            channels[0][i] = io[2 * i];
            channels[1][i] = io[2 * i + 1];
        }
        Vst::AudioBusBuffers in, out;
        in.numChannels = out.numChannels = 2;
        in.channelBuffers32 = out.channelBuffers32 = channels; // in place
        Vst::ProcessData data;
        data.processMode = Vst::kRealtime;
        data.symbolicSampleSize = Vst::kSample32;
        data.numSamples = n;
        data.numInputs = data.numOutputs = 1;
        data.inputs = &in;
        data.outputs = &out;
        core_->process(data);
        for (int i = 0; i < n; ++i) {
            io[2 * i] = channels[0][i];
            io[2 * i + 1] = channels[1][i];
        }
        done += n;
    }
    return S_OK;
}

// ---- the parameters ----

double Plugin::variable(int id) const {
    switch (id) {
    case kIdBypass: return bypass_ ? 1.0 : 0.0;
    case kIdSound: return static_cast<double>(sound_);
    case kIdLook: return static_cast<double>(look_);
    case kIdMono: return mono_ ? 1.0 : 0.0;
    default: return 0.0;
    }
}

HRESULT VDJ_API Plugin::OnParameter(int id) {
    if (!core_) return S_OK;
    if (GetCurrentThreadId() == thread_) {
        apply(id, variable(id));
    } else if (bell_) { // the value goes along: the timer's pull() may write the variable before this arrives
        PostMessageW(bell_, kApply, static_cast<WPARAM>(id), static_cast<LPARAM>(std::lround(variable(id) * 1e6)));
    }
    return S_OK;
}

void Plugin::apply(int id, double value) {
    switch (id) {
    case kIdBypass:
    case kIdMono: {
        const Vst::ParamID p = id == kIdBypass ? kBypassId : kMonoId;
        if ((core_->plainOf(p) >= 0.5) != (value >= 0.5)) core_->edit(p, value >= 0.5 ? 1.0 : 0.0);
        break;
    }
    case kIdSound: {
        const int count = static_cast<int>(core_->sounds().size());
        const int i = placeOf(value, count);
        if (count > 0 && i != core_->soundIndex()) core_->chooseSound(i);
        break;
    }
    case kIdLook: {
        const int i = placeOf(value, kLookChoiceCount);
        if (kLookChoicesMs[i] != core_->plainOf(kLookId))
            core_->edit(kLookId, static_cast<double>(i) / (kLookChoiceCount - 1));
        break;
    }
    default:
        return;
    }
    pull();
}

// A variable is written only where it stands for something else than the core's choice: a slider VirtualDJ left between
// two places stays where it is.
void Plugin::pull() {
    bypass_ = core_->plainOf(kBypassId) >= 0.5 ? 1 : 0;
    mono_ = core_->plainOf(kMonoId) >= 0.5 ? 1 : 0;
    const int count = static_cast<int>(core_->sounds().size()), s = core_->soundIndex();
    if (count > 1 && s < count && placeOf(sound_, count) != s) sound_ = static_cast<float>(s) / static_cast<float>(count - 1);
    const double ms = core_->plainOf(kLookId);
    for (int i = 0; i < kLookChoiceCount; ++i)
        if (kLookChoicesMs[i] == ms && placeOf(look_, kLookChoiceCount) != i)
            look_ = static_cast<float>(i) / static_cast<float>(kLookChoiceCount - 1);
    char text[32];
    std::snprintf(text, sizeof text, "%.1f ms", ms);
    const std::string name = core_->soundName();
    const std::lock_guard<std::mutex> lock(labels_);
    lookText_ = text;
    soundText_ = name.empty() ? "(other)" : name; // as in the window's list
}

HRESULT VDJ_API Plugin::OnGetParameterString(int id, char* outParam, int outParamSize) {
    if (!core_ || !outParam || outParamSize <= 0) return E_FAIL;
    if (GetCurrentThreadId() == thread_) pull(); // the linked deck may have changed it a moment ago
    std::string text;
    if (id == kIdBypass || id == kIdMono) {
        text = variable(id) >= 0.5 ? "on" : "off";
    } else if (id == kIdSound || id == kIdLook) {
        const std::lock_guard<std::mutex> lock(labels_);
        text = id == kIdSound ? soundText_ : lookText_;
    } else {
        return E_NOTIMPL;
    }
    std::snprintf(outParam, static_cast<size_t>(outParamSize), "%s", text.c_str());
    return S_OK;
}

// ---- the window ----

HRESULT VDJ_API Plugin::OnGetUserInterface(TVdjPluginInterface8* ui) {
    if (!core_ || !ui) return E_FAIL;
    if (GetCurrentThreadId() != thread_) { // the core belongs to the other one: VirtualDJ draws the parameters
        note("window asked for on another thread: none given");
        return E_NOTIMPL;
    }
    if (!holder_) {
        // no parent and not shown: VirtualDJ titles and shows it
        holder_ = CreateWindowExW(kExStyle, kClass, L"DJAP (VDJ)", kStyle, 0, 0, 0, 0, nullptr, nullptr, ghInst, this);
        if (!holder_) {
            note("its window could not be made");
            return E_NOTIMPL;
        }
    }
    if (!open()) {
        note("its window could not be filled");
        DestroyWindow(holder_);
        return E_NOTIMPL;
    }
    ui->Type = VDJINTERFACE_DIALOG;
    ui->hWnd = holder_;
    return S_OK;
}

bool Plugin::open() {
    if (view_) return true;
    IPtr<IPlugView> view = owned(core_->createView(Vst::ViewType::kEditor));
    ViewRect size;
    if (!view || view->getSize(&size) != kResultTrue) return false;
    fit(size.getWidth(), size.getHeight());
    view->setFrame(this);
    if (view->attached(holder_, kPlatformTypeHWND) != kResultTrue) return false;
    view_ = view;
    ticks_ = 0;
    return true;
}

void Plugin::shut() {
    if (!view_) return;
    const IPtr<IPlugView> view = view_;
    view_ = nullptr;
    view->setFrame(nullptr);
    view->removed();
}

// VirtualDJ gives the window no owner: a click on its main window, or on the other deck's, put it behind that (client,
// 2026-12-28). Owned by the main window, Windows keeps it in front of it, and hides and shows it with it.
void Plugin::own() {
    if (GetAncestor(holder_, GA_PARENT) != GetDesktopWindow()) return; // in a frame of the host's: that one's matter
    const HWND main = mainWindow();
    if (main && main != GetWindow(holder_, GW_OWNER))
        SetWindowLongPtrW(holder_, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(main));
}

void Plugin::fit(int width, int height) {
    RECT r{0, 0, width, height};
    AdjustWindowRectExForDpi(&r, kStyle, FALSE, kExStyle, GetDpiForWindow(holder_));
    SetWindowPos(holder_, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

tresult PLUGIN_API Plugin::resizeView(IPlugView* view, ViewRect* size) {
    if (!holder_ || !view || !size) return kInvalidArgument;
    fit(size->getWidth(), size->getHeight());
    return kResultTrue;
}

void Plugin::noteWindow() {
    wchar_t cls[64] = {}; // window classes are plain ASCII names here
    const HWND parent = GetAncestor(holder_, GA_PARENT), root = GetAncestor(holder_, GA_ROOT);
    auto name = [&cls](HWND w) {
        cls[0] = 0;
        GetClassNameW(w, cls, 64);
        std::string s;
        for (const wchar_t* c = cls; *c; ++c) s += *c < 128 ? static_cast<char>(*c) : '?';
        return s;
    };
    RECT r{}, f{};
    GetWindowRect(holder_, &r);
    GetWindowRect(root, &f);
    char text[256];
    std::snprintf(text, sizeof text, "window: parent %s, root %s %ldx%ld, own %ldx%ld, %s, %u dpi", name(parent).c_str(),
                  name(root).c_str(), f.right - f.left, f.bottom - f.top, r.right - r.left, r.bottom - r.top,
                  IsWindowVisible(holder_) ? "visible" : "not visible", GetDpiForWindow(holder_));
    note(text);
}

LRESULT CALLBACK Plugin::proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE)
        SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* p = reinterpret_cast<Plugin*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!p) return DefWindowProcW(hwnd, msg, wp, lp);
    if (hwnd == p->bell_) {
        if (msg == kApply) {
            p->apply(static_cast<int>(wp), static_cast<double>(lp) / 1e6);
            return 0;
        }
        if (msg == WM_TIMER) {
            p->pull();
            if (p->view_ && ++p->ticks_ == 20) p->noteWindow(); // two seconds: VirtualDJ has placed it
            return 0;
        }
    } else if (hwnd == p->holder_) {
        switch (msg) {
        case WM_ERASEBKGND:
            return 1; // the core's window covers it
        case WM_SETTEXT: { // VirtualDJ's title, "DJAP-VDJ - Deck 1": the name nicer (client, 2026-12-28). Not the plug-in's
            // name itself: mappings find it by that
            const wchar_t* text = reinterpret_cast<const wchar_t*>(lp);
            const std::wstring name = L"DJAP-VDJ";
            if (!text || std::wstring(text).compare(0, name.size(), name) != 0) break;
            const std::wstring title = L"DJAP (VDJ)" + std::wstring(text).substr(name.size());
            return DefWindowProcW(hwnd, msg, wp, reinterpret_cast<LPARAM>(title.c_str()));
        }
        case WM_CLOSE: // the close box: hidden, not ended - VirtualDJ keeps the handle, and shows it again
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        case WM_WINDOWPOSCHANGING:
            if (reinterpret_cast<const WINDOWPOS*>(lp)->flags & SWP_SHOWWINDOW) p->own();
            break;
        case WM_SHOWWINDOW: { // lp: going with its owner (DefWindowProc hides or shows it in here) - it stays as it is
            if (lp != SW_PARENTCLOSING && lp != SW_PARENTOPENING) break; // (one of these comes nested in it)
            p->withOwner_ = true;
            const LRESULT r = DefWindowProcW(hwnd, msg, wp, lp);
            p->withOwner_ = false;
            return r;
        }
        case WM_WINDOWPOSCHANGED: {
            // hidden, by its box or by VirtualDJ: the core's window ends with all it opened (Edit, Analysis, ...), and no
            // meters are drawn for nobody; shown again: a new one, which takes its seat in the middle
            const UINT flags = reinterpret_cast<const WINDOWPOS*>(lp)->flags;
            const LRESULT r = DefWindowProcW(hwnd, msg, wp, lp);
            if (p->withOwner_) return r;
            if (flags & SWP_HIDEWINDOW) p->shut();
            else if ((flags & SWP_SHOWWINDOW) && !p->open()) p->note("its window could not be filled");
            return r;
        }
        case WM_DESTROY: // by VirtualDJ or by us: the core's window ends before its parent is gone
            p->shut();
            p->holder_ = nullptr;
            break;
        default:
            break;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace ap::vdj
