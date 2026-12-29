// SPDX-License-Identifier: GPL-3.0-or-later
// The native VirtualDJ plug-in, loaded the way their host loads it: the DLL's DllGetClassObject, our own
// IVdjCallbacks8, OnLoad / OnStart / OnProcessSamples / OnGetUserInterface. What it checks:
//   1. the class comes out for their GUIDs only; the parameters have the ids, types and labels we promise;
//   2. the audio is the program's own deck, sample for sample - interleaved in, interleaved out, also for a block
//      larger than the plug-in's scratch buffers, with Bypass and with another sound; a second OnStart in the middle
//      of the music makes no jump;
//   3. the choices come back from DJAP's settings file, not from what the host kept; linked decks share them, Bypass
//      apart; a parameter set on another thread arrives;
//   4. the window: made, taken into a frame of the host's as VirtualDJ does, ended by the host, by the plug-in's
//      Release, and made again; and left on its own with its title bar, moved, closed by its box and shown again.
// It cannot prove that VirtualDJ itself takes the DLL: both sides are built from the same two headers.
// It never touches the user's settings: DJAP_PLUGIN_INI points at a scratch file in %TEMP%, and DJAP_NO_UPDATE_CHECK
// is set. A window shows for about two seconds; with --window [file.bmp] longer, and pictures of them.
#include "check.h"
#include "deck.h"
#include "params.h"
#include "settings.h"
#include "signals.h"

#pragma warning(push, 0)
#include "vdjDsp8.h"
#pragma warning(pop)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace ap;

namespace {

// What the host remembers of a declared parameter.
struct Declared {
    void* parameter = nullptr;
    int type = 0, id = 0;
    std::string name, shortName;
    float def = 0.0f;
};

// The host's side: enough of it for a DSP plug-in (no song buffer, no VDJScript).
struct Host : IVdjCallbacks8 {
    std::vector<Declared> params;
    std::vector<std::pair<int, float>> kept; // values this host kept from an earlier set (sliders)
    HRESULT SendCommand(const char*) override { return S_OK; }
    HRESULT GetInfo(const char*, double*) override { return E_NOTIMPL; }
    HRESULT GetStringInfo(const char*, void*, int) override { return E_NOTIMPL; }
    HRESULT DeclareParameter(void* parameter, int type, int id, const char* name, const char* shortName,
                             float defaultvalue) override {
        params.push_back({parameter, type, id, name ? name : "", shortName ? shortName : "", defaultvalue});
        if (type == VDJPARAM_SLIDER) *static_cast<float*>(parameter) = defaultvalue;
        for (const auto& [k, v] : kept)
            if (k == id && type == VDJPARAM_SLIDER) *static_cast<float*>(parameter) = v;
            else if (k == id && type == VDJPARAM_SWITCH) *static_cast<int*>(parameter) = v != 0.0f;
        return S_OK;
    }
    HRESULT GetSongBuffer(int, int, short**) override { return E_NOTIMPL; }

    const Declared* find(int id) const {
        for (const Declared& d : params)
            if (d.id == id) return &d;
        return nullptr;
    }
    void setSlider(IVdjPluginDsp8* p, int id, float v) const {
        const Declared* d = find(id);
        if (!d || !d->parameter) return;
        *static_cast<float*>(d->parameter) = v; // VirtualDJ writes into the plug-in's own variable, then calls it
        p->OnParameter(id);
    }
    void setSwitch(IVdjPluginDsp8* p, int id, bool on) const {
        const Declared* d = find(id);
        if (!d || !d->parameter) return;
        *static_cast<int*>(d->parameter) = on ? 1 : 0;
        p->OnParameter(id);
    }
    float slider(int id) const {
        const Declared* d = find(id);
        return d && d->parameter ? *static_cast<float*>(d->parameter) : -1.0f;
    }
};

using GetClassObject = HRESULT(VDJ_API*)(const GUID&, const GUID&, void**);

std::string label(IVdjPluginDsp8* p, int id) {
    char buf[256] = {};
    if (p->OnGetParameterString(id, buf, static_cast<int>(sizeof buf)) != S_OK) return "(none)";
    return buf;
}

// The deck the plug-in must equal, with the same values and control.
PresetValues shippedSoundValues(const std::string& sound) {
    Settings s; // the shipped lists
    s.decks = 1;
    s.linkPresets = false;
    s.deck[0] = DeckSettings();
    if (!sound.empty()) s.chooseSound(0, sound);
    return s.deckValues(0);
}

// Runs the reference deck over the same blocks and returns the two channels.
void reference(const PresetValues& values, const DeckControl& ctl, double fs, const std::vector<float>& inL,
               const std::vector<float>& inR, const std::vector<int>& blocks, std::vector<float>& outL,
               std::vector<float>& outR) {
    DeckProcessor deck;
    deck.prepare(fs);
    deck.publish(makeDeckConfig(values, ctl, fs));
    deck.startFadeIn();
    outL = inL;
    outR = inR;
    int at = 0;
    for (int n : blocks) {
        deck.process(outL.data() + at, outR.data() + at, n);
        at += n;
    }
}

// The window messages for a while: the plug-in's timers, values posted to its thread.
void pump(int ms) {
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(ms);
    do {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        Sleep(5);
    } while (GetTickCount64() < end);
}

// The picture of a window as a 24-bit BMP.
void savePicture(HWND w, const char* file) {
    RECT r{};
    GetWindowRect(w, &r);
    const int W = r.right - r.left, H = r.bottom - r.top;
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, W, H);
    HGDIOBJ old = SelectObject(dc, bmp);
    PrintWindow(w, dc, 2);
    SelectObject(dc, old);
    BITMAPINFOHEADER h{};
    h.biSize = sizeof h;
    h.biWidth = W;
    h.biHeight = H;
    h.biPlanes = 1;
    h.biBitCount = 24;
    std::vector<char> bits(static_cast<size_t>((W * 3 + 3) / 4 * 4) * static_cast<size_t>(H));
    BITMAPINFO bi{};
    bi.bmiHeader = h;
    GetDIBits(dc, bmp, 0, static_cast<UINT>(H), bits.data(), &bi, DIB_RGB_COLORS);
    BITMAPFILEHEADER f{};
    f.bfType = 0x4D42;
    f.bfOffBits = sizeof f + sizeof h;
    f.bfSize = f.bfOffBits + static_cast<DWORD>(bits.size());
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&f), sizeof f);
    out.write(reinterpret_cast<const char*>(&h), sizeof h);
    out.write(bits.data(), static_cast<std::streamsize>(bits.size()));
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
}

int countSame(const std::vector<float>& a, const std::vector<float>& b) {
    int same = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
        if (a[i] == b[i]) ++same;
    return same;
}

} // namespace

int main(int argc, char** argv) {
    const bool show = argc > 1 && std::strcmp(argv[1], "--window") == 0;
    const std::filesystem::path scratch =
        std::filesystem::temp_directory_path() / "DJAP-vdjtest" / "DJAP-Plugin.ini";
    std::error_code ec;
    std::filesystem::create_directories(scratch.parent_path(), ec);
    SetEnvironmentVariableW(L"DJAP_PLUGIN_INI", scratch.wstring().c_str());
    SetEnvironmentVariableW(L"DJAP_NO_UPDATE_CHECK", L"1");
    // the settings file of a test: none (the shipped lists and start), or one with the decks linked
    auto settings = [&](bool linked) {
        std::filesystem::remove(scratch, ec);
        if (linked) std::ofstream(scratch) << "[Plugin]\nLink=1\n";
    };
    settings(false);

    HMODULE dll = LoadLibraryW(L"" AP_VDJ_DLL);
    if (!dll) {
        std::printf("FAIL: the plug-in DLL did not load (%lu): %s\n", GetLastError(), AP_VDJ_DLL);
        return 1;
    }
    auto getClass = reinterpret_cast<GetClassObject>(GetProcAddress(dll, "DllGetClassObject"));
    CHECK(getClass != nullptr);
    if (!getClass) return test::finish("vdjplugin_test");

    const double fs = 48000.0;
    struct Deck {
        Host h;
        IVdjPluginDsp8* p = nullptr;
    };
    auto load = [&](Deck& d) {
        void* o = nullptr;
        CHECK(getClass(CLSID_VdjPlugin8, IID_IVdjPluginDsp8, &o) == NO_ERROR);
        d.p = static_cast<IVdjPluginDsp8*>(o);
        d.p->cb = &d.h;
        d.p->hInstance = dll;
        d.p->SampleRate = static_cast<int>(fs);
        CHECK(d.p->OnLoad() == S_OK);
    };

    // 1. only their class and their DSP interface
    {
        void* obj = nullptr;
        const GUID other = {0x11111111, 0x2222, 0x3333, {0, 1, 2, 3, 4, 5, 6, 7}};
        CHECK(getClass(other, IID_IVdjPluginDsp8, &obj) == CLASS_E_CLASSNOTAVAILABLE);
        CHECK(obj == nullptr);
        CHECK(getClass(CLSID_VdjPlugin8, other, &obj) == CLASS_E_CLASSNOTAVAILABLE);
        CHECK(obj == nullptr);
    }

    // 2. what it tells the host about itself, its parameters and their labels
    const std::string startSound = Settings().deck[0].sound; // the shipped start: Lelystad
    {
        Deck d;
        load(d);
        TVdjPluginInfo8 info = {};
        CHECK(d.p->OnGetPluginInfo(&info) == S_OK);
        CHECK(info.PluginName && std::string(info.PluginName) == "DJAP-VDJ");
        CHECK(info.Description != nullptr && std::strstr(info.Description, "GPL") != nullptr);
        CHECK((info.Flags & VDJFLAG_PROCESSLAST) != 0);      // last in the deck's chain
        CHECK((info.Flags & VDJFLAG_PROCESSAFTERSTOP) != 0); // the look-ahead and the tails flush
        CHECK(d.h.params.size() == 4);
        const Declared *bypass = d.h.find(1), *sound = d.h.find(2), *look = d.h.find(4), *mono = d.h.find(5);
        CHECK(bypass && bypass->type == VDJPARAM_SWITCH && bypass->name == "Bypass");
        CHECK(sound && sound->type == VDJPARAM_SLIDER && sound->name == "Sound");
        CHECK(look && look->type == VDJPARAM_SLIDER);
        CHECK(mono && mono->type == VDJPARAM_SWITCH && mono->name == "Mono");
        for (const Declared& p : d.h.params) CHECK(p.parameter != nullptr);
        CHECK(label(d.p, 1) == "off");
        CHECK(label(d.p, 2) == startSound);
        CHECK(label(d.p, 4) == "1.5 ms");
        CHECK(label(d.p, 5) == "off");
        CHECK(label(d.p, 3) == "(none)"); // retired
        d.p->Release();
    }

    // 3. the audio: the program's deck, sample for sample
    DeckControl ctl;
    ctl.lookMs = 1.5;
    ctl.oversampling = kOversamplingDefault;
    auto equal = [&](Deck& d, const std::vector<int>& blocks, const std::vector<int>& refBlocks, const PresetValues& v,
                     const DeckControl& c, unsigned seed) {
        int total = 0;
        for (const int n : blocks) total += n;
        sig::Buffer music = sig::beatMusic(fs, static_cast<double>(total) / fs + 0.5, 124.0, seed);
        music.resize(static_cast<size_t>(total));
        const std::vector<float> l(music.begin(), music.end());
        std::vector<float> r = l;
        for (float& x : r) x *= 0.84f; // not the same on both channels
        std::vector<float> buf(static_cast<size_t>(total) * 2);
        for (size_t i = 0; i < l.size(); ++i) buf[2 * i] = l[i], buf[2 * i + 1] = r[i];
        int at = 0;
        for (const int n : blocks) {
            CHECK(d.p->OnProcessSamples(buf.data() + 2 * static_cast<size_t>(at), n) == S_OK);
            at += n;
        }
        std::vector<float> rl, rr;
        reference(v, c, fs, l, r, refBlocks, rl, rr);
        int same = 0;
        for (size_t i = 0; i < l.size(); ++i)
            if (buf[2 * i] == rl[i] && buf[2 * i + 1] == rr[i]) ++same;
        if (same != total) std::printf("  (%d of %d frames equal the deck)\n", same, total);
        return same == total;
    };
    {
        const std::vector<int> blocks = {512, 512, 1024, 127, 2048, 64, 4096};
        Deck d;
        load(d);
        CHECK(d.p->OnStart() == S_OK);
        CHECK(equal(d, blocks, blocks, shippedSoundValues(startSound), ctl, 7));
        d.p->Release();
    }
    { // larger than the scratch buffers: split the same way
        Deck d;
        load(d);
        d.p->OnStart();
        CHECK(equal(d, {9000}, {8192, 808}, shippedSoundValues(startSound), ctl, 11));
        d.p->Release();
    }
    { // Bypass from the host: the input, delayed by the look-ahead
        Deck d;
        load(d);
        d.h.setSwitch(d.p, 1, true);
        CHECK(label(d.p, 1) == "on");
        d.p->OnStart();
        DeckControl off = ctl;
        off.processing = false;
        CHECK(equal(d, {4096}, {4096}, shippedSoundValues(startSound), off, 13));
        d.p->Release();
    }

    // 4. another sound chosen in the host: heard, and there again at the next start - from DJAP's settings file, also
    // when the host puts other kept values in
    {
        const Settings s;
        const int count = static_cast<int>(s.sounds.size());
        int pick = -1;
        for (int i = 0; i < count && pick < 0; ++i)
            if (shippedSoundValues(s.sounds[static_cast<size_t>(i)].name)[pTarget] != shippedSoundValues(startSound)[pTarget])
                pick = i;
        CHECK(pick >= 0);
        if (pick >= 0) {
            const std::string name = s.sounds[static_cast<size_t>(pick)].name;
            Deck d;
            load(d);
            d.h.setSlider(d.p, 2, static_cast<float>(pick) / static_cast<float>(count - 1));
            CHECK(label(d.p, 2) == name);
            d.p->OnStart();
            CHECK(equal(d, {4096}, {4096}, shippedSoundValues(name), ctl, 17));
            d.h.setSlider(d.p, 4, 0.5f);
            CHECK(label(d.p, 4) == "2.0 ms");
            d.p->Release();
            Deck next;
            next.h.kept = {{1, 1.0f}, {2, pick == 0 ? 1.0f : 0.0f}, {4, 1.0f}, {5, 1.0f}};
            load(next);
            CHECK(label(next.p, 1) == "off"); // kept once for all decks: one left bypassed must not come back as two
            CHECK(label(next.p, 2) == name);
            CHECK(label(next.p, 4) == "2.0 ms");
            CHECK(label(next.p, 5) == "off");
            next.p->Release();
        }
        settings(false);
    }

    // 5. a buffer the host hands before OnStart, and nothing at all, are left alone
    {
        Deck d;
        load(d);
        std::vector<float> buf(64, 0.25f);
        const std::vector<float> before = buf;
        CHECK(d.p->OnProcessSamples(buf.data(), 32) == S_OK);
        CHECK(countSame(buf, before) == static_cast<int>(buf.size())); // untouched: not started
        CHECK(d.p->OnProcessSamples(nullptr, 32) == S_OK);
        CHECK(d.p->OnProcessSamples(buf.data(), 0) == S_OK);
        d.p->Release();
    }

    // 6. stopped and started again in the middle of the music (VirtualDJ keeps the instance): 5 ms of fade from
    // silence, no step
    {
        Deck d;
        load(d);
        d.p->OnStart();
        const sig::Buffer tone = sig::sine(fs, 100.0, -12.0, 2.0);
        std::vector<float> buf(tone.size() * 2);
        for (size_t i = 0; i < tone.size(); ++i) buf[2 * i] = buf[2 * i + 1] = tone[i];
        const int half = static_cast<int>(tone.size() / 2);
        d.p->OnProcessSamples(buf.data(), half);
        d.p->OnStop();
        d.p->OnStart();
        d.p->OnProcessSamples(buf.data() + 2 * static_cast<size_t>(half), half);
        float first = 0.0f, later = 0.0f;
        for (int i = half; i < half + 24; ++i) first = std::max(first, std::fabs(buf[2 * static_cast<size_t>(i)]));
        for (int i = half + 2400; i < half + 4800; ++i) later = std::max(later, std::fabs(buf[2 * static_cast<size_t>(i)]));
        CHECK(later > 0.05f);
        CHECK(first < 0.1f * later);
        d.p->Release();
    }

    // 7. linked decks (client, 2026-12-28: two different settings per deck are not wanted)
    {
        settings(true);
        Deck one, two;
        load(one);
        load(two);
        one.p->OnStart();
        two.p->OnStart();
        auto same = [&] {
            for (const int id : {2, 4, 5})
                if (label(one.p, id) != label(two.p, id)) return false;
            return one.h.slider(2) == two.h.slider(2) && one.h.slider(4) == two.h.slider(4);
        };
        CHECK(same());
        one.h.setSlider(one.p, 2, 0.0f);
        CHECK(same());
        CHECK(two.h.slider(2) == 0.0f);
        two.h.setSlider(two.p, 4, 0.5f);
        two.h.setSwitch(two.p, 5, true);
        CHECK(same());
        CHECK(label(one.p, 4) == "2.0 ms");
        CHECK(label(one.p, 5) == "on");
        two.h.setSwitch(two.p, 1, true); // Bypass is each deck's own
        CHECK(label(two.p, 1) == "on");
        CHECK(label(one.p, 1) == "off");
        two.h.setSwitch(two.p, 1, false);
        { // heard, too: deck 1 plays what was chosen on deck 2 (left only in, Mono on: the right channel sounds)
            const int n = 9600;
            const sig::Buffer m = sig::beatMusic(fs, static_cast<double>(n) / fs + 0.5, 124.0, 19);
            std::vector<float> a(static_cast<size_t>(n) * 2), b;
            for (int i = 0; i < n; ++i) a[2 * static_cast<size_t>(i)] = m[static_cast<size_t>(i)];
            b = a;
            one.p->OnProcessSamples(a.data(), n);
            two.p->OnProcessSamples(b.data(), n);
            float right = 0.0f;
            for (int i = 0; i < n; ++i) right = std::max(right, std::fabs(a[2 * static_cast<size_t>(i) + 1]));
            CHECK(right > 0.01f);
            CHECK(countSame(a, b) == 2 * n);
        }
        // a deck loaded later, the host putting old values in: it takes the playing decks', and they keep theirs
        Deck late;
        late.h.kept = {{2, 1.0f}, {4, 1.0f}, {5, 0.0f}};
        load(late);
        CHECK(label(late.p, 2) == label(one.p, 2));
        CHECK(label(late.p, 4) == "2.0 ms");
        CHECK(label(late.p, 5) == "on");
        CHECK(same());
        late.p->Release();
        // a parameter set on another thread (a controller's mapping) arrives on the plug-in's own
        std::thread([&] { one.h.setSlider(one.p, 4, 1.0f); }).join();
        pump(250);
        CHECK(label(one.p, 4) == "5.0 ms");
        CHECK(same());
        one.p->Release();
        two.p->Release();
    }

    // 8. the window, taken into a frame of the host's as VirtualDJ does (SetParent), and its ends
    {
        settings(true);
        auto frame = [&](int w, int h) {
            RECT r{0, 0, w, h};
            AdjustWindowRectEx(&r, WS_CAPTION | WS_SYSMENU, FALSE, 0);
            return CreateWindowExW(0, L"STATIC", L"Deck 1", WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, 100, 100,
                                   r.right - r.left, r.bottom - r.top, nullptr, nullptr, nullptr, nullptr);
        };
        Deck d;
        load(d);
        d.p->OnStart();
        for (int end = 0; end < 3; ++end) { // 0: the host ends its frame, 1: the window itself, 2: Release does
            TVdjPluginInterface8 ui = {};
            CHECK(d.p->OnGetUserInterface(&ui) == S_OK);
            CHECK(ui.Type == VDJINTERFACE_DIALOG);
            CHECK(ui.hWnd != nullptr && IsWindow(ui.hWnd));
            if (!ui.hWnd) break;
            TVdjPluginInterface8 again = {};
            CHECK(d.p->OnGetUserInterface(&again) == S_OK);
            CHECK(again.hWnd == ui.hWnd); // asked twice: the same window
            RECT r{};
            GetWindowRect(ui.hWnd, &r);
            CHECK(r.right - r.left >= 600 && r.bottom - r.top >= 300);
            const HWND host = frame(r.right - r.left, r.bottom - r.top);
            SetParent(ui.hWnd, host);
            SetWindowPos(ui.hWnd, nullptr, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
            const HWND inner = GetWindow(ui.hWnd, GW_CHILD);
            CHECK(inner != nullptr);
            CHECK(FindWindowExW(inner, nullptr, L"ComboBox", nullptr) != nullptr); // the Sound list
            if (show && end == 0) ShowWindow(host, SW_SHOWNOACTIVATE);
            // the audio goes on while the window lives, its timer drawing the meters
            const sig::Buffer m = sig::beatMusic(fs, show && end == 0 ? 6.0 : 0.6, 124.0, 23);
            for (size_t at = 0; at + 512 <= m.size(); at += 512) {
                std::vector<float> buf(1024);
                for (size_t i = 0; i < 512; ++i) buf[2 * i] = buf[2 * i + 1] = m[at + i];
                d.p->OnProcessSamples(buf.data(), 512);
                if (show || at % 4096 == 0) pump(show ? 10 : 1);
            }
            // a sound chosen in the window reaches the host's variable
            const HWND list = FindWindowExW(inner, nullptr, L"ComboBox", nullptr);
            SendMessageW(list, CB_SETCURSEL, static_cast<WPARAM>(end), 0);
            SendMessageW(inner, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(list), CBN_SELCHANGE), reinterpret_cast<LPARAM>(list));
            pump(250);
            CHECK(label(d.p, 2) == Settings().sounds[static_cast<size_t>(end)].name);
            CHECK(d.h.slider(2) == static_cast<float>(end) / static_cast<float>(Settings().sounds.size() - 1));
            if (show && end == 0 && argc > 2) savePicture(host, argv[2]);
            if (show && end == 0) { // every window behind it opens, and all of them go with it
                auto press = [&](const wchar_t* text) {
                    const HWND b = FindWindowExW(inner, nullptr, L"Button", text);
                    CHECK(b != nullptr);
                    SendMessageW(inner, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(b), BN_CLICKED), reinterpret_cast<LPARAM>(b));
                    pump(700);
                };
                auto owned = [&](std::vector<HWND>* out) {
                    struct Seen {
                        HWND host;
                        std::vector<HWND> w;
                    } seen{host, {}};
                    EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM l) -> BOOL {
                        auto& v = *reinterpret_cast<Seen*>(l);
                        wchar_t t[128] = {};
                        GetWindowTextW(w, t, 128);
                        if (w != v.host && IsWindowVisible(w) && t[0] && GetWindow(w, GW_OWNER) == v.host) v.w.push_back(w);
                        return TRUE;
                    }, reinterpret_cast<LPARAM>(&seen));
                    if (out) *out = seen.w;
                    return static_cast<int>(seen.w.size());
                };
                press(L"Edit...");
                press(L"Analysis");
                const HWND meter = GetDlgItem(inner, 20); // the meter panel: a click on the spectrum
                RECT m2{};
                GetClientRect(meter, &m2);
                const LPARAM at = MAKELPARAM(m2.right * 3 / 4, m2.bottom * 4 / 5);
                SendMessageW(meter, WM_LBUTTONDOWN, MK_LBUTTON, at);
                SendMessageW(meter, WM_LBUTTONUP, 0, at);
                pump(700);
                std::vector<HWND> open;
                CHECK(owned(&open) == 3);
                for (size_t i = 0; i < open.size(); ++i) {
                    wchar_t t[128] = {};
                    GetWindowTextW(open[i], t, 128);
                    std::printf("  opened: %ls\n", t);
                    if (argc > 2) savePicture(open[i], (std::string(argv[2]) + std::to_string(i) + ".bmp").c_str());
                }
                TVdjPluginInterface8 last = {};
                d.p->OnGetUserInterface(&last);
                DestroyWindow(last.hWnd);
                pump(50);
                CHECK(owned(nullptr) == 0);
            }
            if (end == 0) DestroyWindow(host);
            else if (end == 1) DestroyWindow(ui.hWnd);
            else d.p->Release();
            CHECK(!IsWindow(ui.hWnd));
            CHECK(!IsWindow(inner));
            if (end != 0) DestroyWindow(host);
            pump(20);
        }
        // asked for on another thread: none, VirtualDJ draws the parameters
        Deck e;
        load(e);
        TVdjPluginInterface8 ui = {};
        HRESULT r = S_OK;
        std::thread([&] { r = e.p->OnGetUserInterface(&ui); }).join();
        CHECK(r == E_NOTIMPL && ui.hWnd == nullptr);
        e.p->Release();
    }

    // 9. the window as VirtualDJ really leaves it (seen 2026-12-28): on its own, titled and shown by the host. It has a
    // title bar to move it by; its close box hides it, with all of the core's windows, and the host can show it again
    {
        settings(true);
        Deck d;
        load(d);
        d.p->OnStart();
        TVdjPluginInterface8 ui = {};
        CHECK(d.p->OnGetUserInterface(&ui) == S_OK);
        const HWND w = ui.hWnd;
        SetWindowTextW(w, L"DJAP-VDJ - Deck 1"); // as VirtualDJ does, from the plug-in's name
        wchar_t title[64] = {};
        GetWindowTextW(w, title, 64);
        CHECK(std::wcscmp(title, L"DJAP (VDJ) - Deck 1") == 0);
        for (int round = 0; round < 3; ++round) {
            ShowWindow(w, round == 1 ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE);
            pump(200); // seated in the middle by the core
            const HWND inner = GetWindow(w, GW_CHILD);
            CHECK(inner != nullptr && IsWindowVisible(inner));
            RECT o{}, client{}, in{};
            GetWindowRect(w, &o);
            GetClientRect(w, &client);
            GetClientRect(inner, &in);
            CHECK(client.right == in.right && client.bottom == in.bottom); // the title bar takes nothing of it
            CHECK(client.right >= 600 && client.bottom >= 300);
            // the title bar is one: Windows drags the window by it
            POINT top{0, 0};
            ClientToScreen(w, &top);
            CHECK(top.y > o.top + 10);
            CHECK(SendMessageW(w, WM_NCHITTEST, 0, MAKELPARAM((o.left + o.right) / 2, (o.top + top.y) / 2)) == HTCAPTION);
            // moved, it stays there
            SetWindowPos(w, nullptr, o.left + 40, o.top + 30, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            pump(300);
            RECT now{};
            GetWindowRect(w, &now);
            CHECK(now.left == o.left + 40 && now.top == o.top + 30);
            if (show && round == 0 && argc > 2) savePicture(w, (std::string(argv[2]) + "own.bmp").c_str());
            const HWND analysis = FindWindowExW(inner, nullptr, L"Button", L"Analysis");
            SendMessageW(inner, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(analysis), BN_CLICKED), reinterpret_cast<LPARAM>(analysis));
            PostMessageW(w, WM_SYSCOMMAND, SC_CLOSE, 0); // the close box
            pump(200);
            CHECK(IsWindow(w)); // the host keeps the handle
            CHECK(!IsWindowVisible(w));
            CHECK(!IsWindow(inner));
            int left = 0; // windows of this thread still on the screen
            EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM l) -> BOOL {
                if (IsWindowVisible(h)) ++*reinterpret_cast<int*>(l);
                return TRUE;
            }, reinterpret_cast<LPARAM>(&left));
            CHECK(left == 0);
            if (round == 1) { // asked for again instead of only shown
                TVdjPluginInterface8 again = {};
                CHECK(d.p->OnGetUserInterface(&again) == S_OK);
                CHECK(again.hWnd == w);
            }
        }
        d.p->Release();
        CHECK(!IsWindow(w));
    }

    // 10. two decks and the host's main window (client, 2026-12-28: "deck 1 ... verdwijnt achter VDJ hoofdscherm"): both
    // stay in front of it, go with it when it is minimised and come back as they were; its end is not theirs to miss
    {
        settings(true);
        auto window = [](const wchar_t* title, int x) {
            const HWND w = CreateWindowExW(0, L"STATIC", title, WS_POPUP | WS_MINIMIZEBOX, x, 0, 1000, 700, nullptr, nullptr, nullptr, nullptr);
            ShowWindow(w, SW_SHOWNOACTIVATE);
            return w;
        };
        const HWND main = window(L"VirtualDJ", 0);
        const HWND video = window(L"Video", 200); // in front of it, and not the one
        auto inFront = [](HWND a, HWND b) { // a before b in the Z order
            for (HWND w = GetWindow(b, GW_HWNDPREV); w; w = GetWindow(w, GW_HWNDPREV))
                if (w == a) return true;
            return false;
        };
        Deck one, two;
        load(one);
        load(two);
        TVdjPluginInterface8 a = {}, b = {};
        CHECK(one.p->OnGetUserInterface(&a) == S_OK);
        ShowWindow(a.hWnd, SW_SHOWNOACTIVATE);
        pump(150);
        CHECK(two.p->OnGetUserInterface(&b) == S_OK);
        ShowWindow(b.hWnd, SW_SHOWNOACTIVATE);
        pump(150);
        SetWindowPos(main, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); // clicked
        CHECK(inFront(a.hWnd, main));
        CHECK(inFront(b.hWnd, main));
        for (int i = 0; i < 4; ++i) { // the other deck, the video window and the main one clicked in turn
            SetWindowPos(i % 2 ? a.hWnd : b.hWnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            CHECK(inFront(a.hWnd, main) && inFront(b.hWnd, main));
            SetWindowPos(i < 2 ? video : main, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            SetWindowPos(main, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            CHECK(inFront(a.hWnd, main) && inFront(b.hWnd, main));
        }
        CHECK(GetWindow(a.hWnd, GW_OWNER) == main && GetWindow(b.hWnd, GW_OWNER) == main);
        // moved, then the host minimised and back
        const HWND inner = GetWindow(a.hWnd, GW_CHILD);
        RECT before{}, after{};
        GetWindowRect(a.hWnd, &before);
        SetWindowPos(a.hWnd, nullptr, before.left + 25, before.top + 15, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        GetWindowRect(a.hWnd, &before);
        ShowWindow(main, SW_SHOWMINNOACTIVE);
        pump(400);
        CHECK(!IsWindowVisible(a.hWnd));
        ShowWindow(main, SW_SHOWNOACTIVATE);
        pump(400);
        CHECK(IsWindowVisible(a.hWnd) && IsWindow(inner));
        CHECK(GetWindow(a.hWnd, GW_CHILD) == inner);
        GetWindowRect(a.hWnd, &after);
        CHECK(EqualRect(&before, &after));
        // closed by its box and shown again: still in front
        PostMessageW(a.hWnd, WM_SYSCOMMAND, SC_CLOSE, 0);
        pump(150);
        CHECK(!IsWindowVisible(a.hWnd));
        ShowWindow(a.hWnd, SW_SHOWNOACTIVATE);
        SetWindowPos(main, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        CHECK(IsWindowVisible(a.hWnd) && inFront(a.hWnd, main));
        // the host's main window gone first, as when it ends; asked again, there is a new one
        DestroyWindow(main);
        pump(50);
        CHECK(!IsWindow(inner));
        CHECK(one.p->OnGetUserInterface(&a) == S_OK && IsWindow(a.hWnd));
        one.p->Release();
        two.p->Release();
        DestroyWindow(video);
    }

    int tips = 0; // the tooltips have no owner to end them: none may be left
    EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM l) -> BOOL {
        wchar_t cls[64] = {};
        GetClassNameW(h, cls, 64);
        if (std::wcscmp(cls, L"tooltips_class32") == 0) ++*reinterpret_cast<int*>(l);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&tips));
    CHECK(tips == 0);
    CHECK(FreeLibrary(dll));
    CHECK(GetModuleHandleW(L"DJAP-VDJ.dll") == nullptr); // unloaded, with nothing of it left running
    pump(100);
    std::filesystem::remove_all(scratch.parent_path(), ec);
    return test::finish("vdjplugin_test");
}
