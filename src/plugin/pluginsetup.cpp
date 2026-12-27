// SPDX-License-Identifier: GPL-3.0-or-later
#include "pluginsetup.h"

#include "appstate.h"
#include "deck.h"
#include "placement.h"
#include "plugin.h"
#include "pluginids.h"
#include "applog.h"
#include "resource.h"
#include "sysreport.h"
#include "version.h"

#include <commctrl.h>
#include <shellapi.h>

#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

namespace ap::plugin {

namespace {

const wchar_t* const kClass = L"DJAPPluginSetup";
HINSTANCE g_module = nullptr;
bool g_registered = false;
enum Id { idLook = 1, idOversampling, idTooltips, idUpdates, idClose, idLink, idFactory, idReport };

} // namespace

void SetupWindow::setModule(HINSTANCE instance) { g_module = instance; }

void SetupWindow::unregisterClass() {
    if (g_registered) UnregisterClassW(kClass, g_module);
    g_registered = false;
}

void SetupWindow::close() {
    if (hwnd_) DestroyWindow(hwnd_);
}

void SetupWindow::show(HWND owner) {
    if (!plugin_) return;
    if (!hwnd_) {
        if (!g_registered) {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof wc;
            wc.lpfnWndProc = proc;
            wc.hInstance = g_module;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.hIcon = LoadIconW(g_module, MAKEINTRESOURCEW(IDI_APP));
            wc.lpszClassName = kClass;
            g_registered = RegisterClassExW(&wc) != 0;
        }
        const DWORD style = WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
        dpi_ = owner ? GetDpiForWindow(owner) : 96;
        if (dpi_ == 0) dpi_ = 96;
        RECT r{0, 0, px(540), px(336)};
        AdjustWindowRectExForDpi(&r, style, FALSE, 0, dpi_);
        hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, kClass, L"Setup (DJAP plug-in)", style, CW_USEDEFAULT, CW_USEDEFAULT,
                                r.right - r.left, r.bottom - r.top, owner, nullptr, g_module, this);
        if (!hwnd_) return;
        create();
        placement::remember(hwnd_, "Setup", owner); // "PluginSetup": the program's Setup keeps its own place
    }
    refresh();
    ShowWindow(hwnd_, placement::showCommand(hwnd_));
    SetForegroundWindow(hwnd_);
}

LRESULT CALLBACK SetupWindow::proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE)
        SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* w = reinterpret_cast<SetupWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!w) return DefWindowProcW(hwnd, msg, wp, lp);
    if (!w->hwnd_) w->hwnd_ = hwnd; // during CreateWindowExW
    const LRESULT r = w->handle(msg, wp, lp);
    if (msg == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        w->hwnd_ = w->look_ = w->oversampling_ = w->link_ = w->tooltips_ = w->updates_ = w->factory_ = w->close_ = nullptr;
    }
    return r;
}

LRESULT SetupWindow::handle(UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT result = 0;
    if (metal_.handle(hwnd_, msg, wp, lp, result)) return result;
    switch (msg) {
    case WM_COMMAND:
        command(LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd_);
        return 0;
    case WM_DESTROY:
        if (font_) DeleteObject(font_);
        font_ = nullptr;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

void SetupWindow::create() {
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0, dpi_);
    font_ = CreateFontIndirectW(&ncm.lfMessageFont);
    auto make = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w), px(h), hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_module, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_), FALSE);
        return c;
    };
    HWND lookLabel = make(L"STATIC", L"Look-ahead", SS_LEFT | SS_CENTERIMAGE | SS_NOTIFY, 0, 14, 14, 110, 26);
    look_ = make(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, idLook, 130, 14, 396, 300);
    HWND osLabel = make(L"STATIC", L"Oversampling", SS_LEFT | SS_CENTERIMAGE | SS_NOTIFY, 0, 14, 48, 110, 26);
    oversampling_ = make(WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, idOversampling, 130, 48, 396, 300);
    // (Mono was here until 0.1.410: now a box under the Link box of the plug-in's window - client, 2026-11-17). The
    // window 540 wide (470 until 2026-12-04: the link box's text was cut off at 120 dpi)
    link_ = make(L"BUTTON", L"Deck 1 and deck 2 keep the same settings (deck 1 leads; a change on either sets both)",
                 BS_AUTOCHECKBOX | WS_TABSTOP, idLink, 14, 86, 512, 24);
    tooltips_ = make(L"BUTTON", L"Show tooltips", BS_AUTOCHECKBOX | WS_TABSTOP, idTooltips, 14, 112, 512, 24);
    updates_ = make(L"BUTTON", L"Look for a newer DJAP each time the DJ software loads the plug-in", BS_AUTOCHECKBOX | WS_TABSTOP,
                    idUpdates, 14, 138, 512, 24);
    // Factory reset... with what it does beside it, as in the program's Setup window (client, 2026-12-04)
    factory_ = make(L"BUTTON", L"Factory reset...", BS_OWNERDRAW | WS_TABSTOP, idFactory, 14, 172, 130, 28);
    HWND factoryText = make(L"STATIC", L"Every loudness preset, EQ and sound back as shipped; your own ones are deleted "
                                       L"(asks first)",
                            SS_LEFT, 0, 154, 170, 372, 36);
    // the plug-in has no Health window: this is its snapshot to send (client, 2026-12-27)
    report_ = make(L"BUTTON", L"System report...", BS_OWNERDRAW | WS_TABSTOP, idReport, 14, 206, 130, 28);
    HWND reportText = make(L"STATIC", L"Writes what this computer and this plug-in are doing into one text file, with "
                                      L"the log, to send when something went wrong",
                           SS_LEFT, 0, 154, 204, 372, 36);
    make(L"STATIC",
         L"The audio devices are the DJ software's. These settings, sounds and presets are the plug-in's own, apart "
         L"from the DJAP program's.",
         SS_LEFT, 0, 14, 248, 512, 44);
    close_ = make(L"BUTTON", L"Close", BS_OWNERDRAW | WS_TABSTOP, idClose, 440, 298, 86, 28);
    theme::makeButton(report_);
    theme::makeButton(factory_);
    theme::makeButton(close_);
    theme::makeCombo(look_);
    theme::makeCombo(oversampling_);
    for (double l : kLookChoicesMs) {
        wchar_t t[48];
        swprintf(t, 48, l == 0.0 ? L"0 ms (sample peak, no delay)" : l == 1.5 ? L"%.1f ms (default)" : L"%.1f ms", l);
        SendMessageW(look_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));
    }
    for (const wchar_t* t : {L"2x", L"4x (default)", L"8x"}) SendMessageW(oversampling_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));

    tips_.create(hwnd_);
    const wchar_t* lookTip = L"The limiter's look-ahead: the only delay the processing adds (the DJ software is told, so it "
                             L"keeps this channel in time with the others). Longer handles peaks more gently; every "
                             L"choice above 0 limits the true peak; 0 ms = no delay, sample peaks only. The same list "
                             L"as in the plug-in's window.";
    const wchar_t* osTip = L"How many times the sample rate the soft clipper and the exciter work at: 2x leaves a rest of "
                           L"folded-back overtones on hard-driven high tones, 4x and 8x take it away at a little more CPU. "
                           L"Adds no latency.";
    tips_.add(lookLabel, lookTip);
    tips_.add(look_, lookTip);
    tips_.add(osLabel, osTip);
    tips_.add(oversampling_, osTip);
    tips_.add(link_, L"Linked: the plug-ins open in the DJ software (deck 1 = the first one opened, deck 2 = the second) "
                     L"keep the same settings - loudness preset, EQ, every value, look-ahead, oversampling and Mono. "
                     L"Switched on, deck 2 takes deck 1's; after that a change in either plug-in's windows sets both. "
                     L"Bypass stays each deck's own. As \"Deck A and deck B use the same loudness preset and EQ\" in "
                     L"the program's Setup window.");
    tips_.add(tooltips_, L"The explanations that appear when the mouse rests on a control of the plug-in's windows. "
                         L"The DJAP program has its own switch.");
    tips_.add(updates_, L"Asks GitHub for a newer DJAP each time the DJ software loads the plug-in (the program has its "
                        L"own switch and asks once a day). A newer version is named on the plug-in's version line; "
                        L"About DJAP has the details.");
    const wchar_t* factoryTip = L"Asks first, then: every shipped loudness preset and EQ gets its shipped values back, and "
                                L"every shipped sound its shipped loudness preset and EQ. Your own loudness presets, EQs "
                                L"and sounds are deleted; a plug-in that plays one of your own sounds goes to Lelystad - "
                                L"every DJAP plug-in open in the DJ software. Look-ahead, oversampling, volume, Mono and "
                                L"Bypass stay, and the DJAP program keeps its own settings. A copy of the plug-in's "
                                L"settings file as it was is kept next to it.";
    const wchar_t* reportTip = L"Writes one text file beside the plug-in's settings: the version, Windows and this "
                               L"computer, what the DJ software gives the plug-in, the end of the log and the "
                               L"settings. Send that file when something went wrong.";
    tips_.add(report_, reportTip);
    tips_.add(reportText, reportTip);
    tips_.add(factory_, factoryTip);
    tips_.add(factoryText, factoryTip);
}

void SetupWindow::refresh() {
    if (!hwnd_ || !plugin_) return;
    const double look = plugin_->plainOf(kLookId);
    int li = 0;
    for (int i = 0; i < static_cast<int>(std::size(kLookChoicesMs)); ++i)
        if (std::fabs(kLookChoicesMs[i] - look) < std::fabs(kLookChoicesMs[li] - look)) li = i;
    if (SendMessageW(look_, CB_GETCURSEL, 0, 0) != li && !SendMessageW(look_, CB_GETDROPPEDSTATE, 0, 0))
        SendMessageW(look_, CB_SETCURSEL, static_cast<WPARAM>(li), 0);
    const int os = static_cast<int>(plugin_->plainOf(kOversamplingId)), oi = os == 8 ? 2 : os == 4 ? 1 : 0;
    if (SendMessageW(oversampling_, CB_GETCURSEL, 0, 0) != oi && !SendMessageW(oversampling_, CB_GETDROPPEDSTATE, 0, 0))
        SendMessageW(oversampling_, CB_SETCURSEL, static_cast<WPARAM>(oi), 0);
    SendMessageW(link_, BM_SETCHECK, plugin_->linked() ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(tooltips_, BM_SETCHECK, plugin_->tooltips() ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(updates_, BM_SETCHECK, plugin_->checkUpdates() ? BST_CHECKED : BST_UNCHECKED, 0);
}

// Factory reset...: the plug-in says what goes, which open plug-ins change sound and what stays; reset only after a yes
// (No is the default button), then where the copy of the old settings is.
// System report... (sysreport.h): the plug-in has no Health window - the DJ software owns the audio - so what it can
// say is what the host gives it, its own settings file and the log. No device lists: this DLL does not read devices.
void SetupWindow::writeReport() {
    if (!plugin_) return;
    ReportInput in;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char when[64], stamp[32];
    std::snprintf(when, sizeof when, "%04d-%02d-%02d %02d:%02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                  t.wSecond);
    std::snprintf(stamp, sizeof stamp, "%04d%02d%02d-%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                  t.wSecond);
    in.madeAt = when;
    in.version = AP_VERSION_STRING;
    in.who = "plug-in";
    in.windows = windowsVersion();
    in.computer = computerDescription();
    const std::filesystem::path ini = plugin_->iniFile();
    in.settingsFile = ini.string();
    in.logFile = applog::isOpen() ? applog::file().string() : std::string();
    // what runs: this instance, as the DJ software set it up
    wchar_t host[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, host, MAX_PATH);
    std::wstring state = L"Loaded by: " + std::wstring(host);
    wchar_t line[400];
    swprintf(line, 400, L"\nInstance %d of %zu open in this process; the plug-ins are %s", plugin_->slot(),
             Plugin::slotsInUse().size(), plugin_->linked() ? L"linked" : L"apart");
    state += line;
    swprintf(line, 400, L"\nSample rate %.0f Hz   look-ahead %.1f ms   oversampling %.0fx   %s",
             plugin_->sampleRate(), plugin_->plainOf(kLookId), plugin_->plainOf(kOversamplingId),
             plugin_->active() ? L"processing" : L"not processing");
    state += line;
    const std::string sound = plugin_->soundName();
    state += L"\nSound: ";
    for (char ch : (sound.empty() ? std::string("(other)") : sound)) state += static_cast<wchar_t>(ch & 0xFF);
    in.state = state;
    in.counters = L"The DJ software owns the audio: the plug-in counts no periods, dropouts or driver resyncs. For "
                  L"those, make a report from the DJAP program.";
    in.notes.push_back("the audio devices were not read: this is the plug-in, and the DJ software owns the audio");
    if (!in.logFile.empty()) in.logTail = tailOf(applog::file(), 400);
    in.settingsText = textOf(ini, 512 * 1024);
    const std::filesystem::path file = reportFile(ini, stamp);
    const std::string text = systemReport(in);
    std::ofstream out(file, std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) {
        applog::write("the system report could not be written: " + file.string());
        placement::messageBox(hwnd_, L"The report could not be written. Is the folder full or read-only?",
                              L"System report", MB_OK | MB_ICONWARNING);
        return;
    }
    out.close();
    applog::write("system report written: " + file.string());
    const std::wstring message = L"The report is written:\n\n" + file.wstring() +
                                 L"\n\nIt holds this computer, what the DJ software gives the plug-in, the end of "
                                 L"the log and the plug-in's settings. Send this file when something went "
                                 L"wrong.\n\nShall I show it in Explorer?";
    if (placement::messageBox(hwnd_, message.c_str(), L"System report", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
        const std::wstring arg = L"/select,\"" + file.wstring() + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
    }
}

void SetupWindow::factoryReset() {
    const std::wstring q = plugin_->factoryResetQuestion();
    const HWND self = hwnd_;
    if (placement::messageBox(hwnd_, q.c_str(), L"Factory reset", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    // the DJ software may have closed the plug-in's window - and this one with it - while the question was open
    if (!IsWindow(self) || !plugin_) return;
    const std::wstring error = plugin_->factoryReset();
    if (!error.empty()) {
        placement::messageBox(hwnd_, error.c_str(), L"Factory reset", MB_OK | MB_ICONERROR);
        return;
    }
    const std::wstring done = L"The plug-in's loudness presets, EQs and sounds are as shipped now.\n\nThe settings as "
                              L"they were are in:\n" + factoryResetCopy(plugin_->iniFile()).wstring();
    placement::messageBox(hwnd_, done.c_str(), L"Factory reset", MB_OK | MB_ICONINFORMATION);
}

void SetupWindow::command(int id, int code) {
    if (!plugin_) return;
    if (id == idLook && code == CBN_SELCHANGE) {
        const int sel = static_cast<int>(SendMessageW(look_, CB_GETCURSEL, 0, 0));
        if (sel >= 0 && sel < static_cast<int>(std::size(kLookChoicesMs))) // the parameter: a list of the same five
            plugin_->edit(kLookId, sel / static_cast<double>(std::size(kLookChoicesMs) - 1));
    } else if (id == idOversampling && code == CBN_SELCHANGE) {
        const int sel = static_cast<int>(SendMessageW(oversampling_, CB_GETCURSEL, 0, 0));
        if (sel >= 0 && sel <= 2) plugin_->edit(kOversamplingId, sel / 2.0);
    } else if (id == idLink && code == BN_CLICKED) {
        plugin_->setLinked(SendMessageW(link_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    } else if ((id == idTooltips || id == idUpdates) && code == BN_CLICKED) {
        const bool tips = SendMessageW(tooltips_, BM_GETCHECK, 0, 0) == BST_CHECKED;
        const bool updates = SendMessageW(updates_, BM_GETCHECK, 0, 0) == BST_CHECKED;
        plugin_->setSwitches(tips, updates);
        Tooltips::setEnabled(tips); // every window of this DLL, at once
    } else if (id == idReport && code == BN_CLICKED) {
        writeReport();
    } else if (id == idFactory && code == BN_CLICKED) { // (an owner-drawn button also sends its focus changes)
        factoryReset();
    } else if (id == idClose && code == BN_CLICKED) {
        DestroyWindow(hwnd_);
    }
}

} // namespace ap::plugin
