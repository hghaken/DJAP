// SPDX-License-Identifier: GPL-3.0-or-later
#include "tooltips.h"

#include <commctrl.h>

#include <algorithm>
#include <utility>
#include <vector>

namespace ap {

namespace {
bool g_enabled = true;
std::vector<HWND> g_tips; // the tooltip controls created so far (the destroyed ones are dropped on the next switch)

#ifdef DJAP_TIPS_ALONE
// Without an owner Windows does not end it with the window it is for: this does.
LRESULT CALLBACK endWith(HWND wnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR tip) {
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(wnd, endWith, id);
        DestroyWindow(reinterpret_cast<HWND>(tip));
    }
    return DefSubclassProc(wnd, msg, wp, lp);
}
#endif
} // namespace

void Tooltips::setEnabled(bool on) {
    g_enabled = on;
    g_tips.erase(std::remove_if(g_tips.begin(), g_tips.end(), [](HWND h) { return !IsWindow(h); }), g_tips.end());
    for (HWND h : g_tips) SendMessageW(h, TTM_ACTIVATE, on ? TRUE : FALSE, 0);
}

bool Tooltips::enabled() { return g_enabled; }

void Tooltips::create(HWND owner) {
    owner_ = owner;
    added_.clear(); // a new tooltip control: no tools yet
    rects_.clear();
    tip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                           CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, owner, nullptr,
                           GetModuleHandleW(nullptr), nullptr);
    if (!tip_) return;
#ifdef DJAP_TIPS_ALONE
    // In the VirtualDJ plug-in the windows of the decks belong to VirtualDJ's main window. A tooltip is always on top,
    // and with one in each of those chains Windows sorts them wrongly: a click on the main window left one of two decks
    // behind it (a probe with plain windows did the same, and did not once the tooltips had no owner).
    SetWindowLongPtrW(tip_, GWLP_HWNDPARENT, 0);
    SetWindowSubclass(owner, endWith, 1, reinterpret_cast<DWORD_PTR>(tip_));
#endif
    SendMessageW(tip_, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
    SendMessageW(tip_, TTM_SETDELAYTIME, TTDT_INITIAL, 600);
    setDpi(GetDpiForWindow(owner));
    g_tips.erase(std::remove_if(g_tips.begin(), g_tips.end(), [](HWND h) { return !IsWindow(h); }), g_tips.end());
    g_tips.push_back(tip_);
    if (!g_enabled) SendMessageW(tip_, TTM_ACTIVATE, FALSE, 0);
}

void Tooltips::setDpi(UINT dpi) {
    if (tip_) SendMessageW(tip_, TTM_SETMAXTIPWIDTH, 0, MulDiv(440, static_cast<int>(dpi), 96)); // wraps the lines
}

void Tooltips::add(HWND control, const wchar_t* text) {
    if (!tip_ || !control) return;
    TTTOOLINFOW ti{};
    ti.cbSize = sizeof ti;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = owner_;
    ti.uId = reinterpret_cast<UINT_PTR>(control);
    ti.lpszText = const_cast<wchar_t*>(text);
    // controls gone first, with their tools (tenth outside review: purged only after the lookup below, a handle
    // Windows gave to a new control matched the old one's entry and got no tool of its own)
    added_.erase(std::remove_if(added_.begin(), added_.end(),
                                [this](HWND h) {
                                    if (IsWindow(h)) return false;
                                    TTTOOLINFOW gone{};
                                    gone.cbSize = sizeof gone;
                                    gone.hwnd = owner_;
                                    gone.uId = reinterpret_cast<UINT_PTR>(h);
                                    SendMessageW(tip_, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&gone));
                                    return true;
                                }),
                 added_.end());
    // again for the same control: its text updated in place (eighth outside review: TTM_ADDTOOL does not refuse a
    // second tool for the same control, so the first text stayed in front; ninth: deleting and adding it again hid
    // a tip that was showing)
    if (std::find(added_.begin(), added_.end(), control) != added_.end()) {
        SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&ti));
        return;
    }
    if (SendMessageW(tip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti))) added_.push_back(control);
}

void Tooltips::addRect(HWND window, UINT_PTR id, const wchar_t* text) {
    if (!tip_) return;
    TTTOOLINFOW ti{};
    ti.cbSize = sizeof ti;
    ti.uFlags = TTF_SUBCLASS;
    ti.hwnd = window;
    ti.uId = id;
    ti.lpszText = const_cast<wchar_t*>(text);
    rects_.erase(std::remove_if(rects_.begin(), rects_.end(),
                                [this](const std::pair<HWND, UINT_PTR>& r) { // windows gone first, with their tools
                                    if (IsWindow(r.first)) return false;
                                    TTTOOLINFOW gone{};
                                    gone.cbSize = sizeof gone;
                                    gone.hwnd = r.first;
                                    gone.uId = r.second;
                                    SendMessageW(tip_, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&gone));
                                    return true;
                                }),
                 rects_.end());
    // again for the same rectangle: its text updated in place, as for a control
    if (std::find(rects_.begin(), rects_.end(), std::make_pair(window, id)) != rects_.end()) {
        SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&ti));
        return;
    }
    if (SendMessageW(tip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti))) rects_.emplace_back(window, id);
}

void Tooltips::setRect(HWND window, UINT_PTR id, const RECT& r) {
    if (!tip_) return;
    TTTOOLINFOW ti{};
    ti.cbSize = sizeof ti;
    ti.hwnd = window;
    ti.uId = id;
    ti.rect = r;
    SendMessageW(tip_, TTM_NEWTOOLRECTW, 0, reinterpret_cast<LPARAM>(&ti));
}

} // namespace ap
