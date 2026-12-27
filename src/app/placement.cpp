// SPDX-License-Identifier: GPL-3.0-or-later
#include "placement.h"

#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <filesystem>

namespace ap::placement {
namespace {

// A window's normal rectangle on screen: as shown, or - minimised or maximised - its normal position, which Windows
// reports in workspace coordinates (relative to the work area of its monitor), turned into screen coordinates here.
RECT normalRect(HWND wnd) {
    RECT r{};
    if (!IsIconic(wnd) && !IsZoomed(wnd)) {
        GetWindowRect(wnd, &r);
        return r;
    }
    WINDOWPLACEMENT wp{};
    wp.length = sizeof wp;
    GetWindowPlacement(wnd, &wp);
    r = wp.rcNormalPosition;
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi) &&
        !(GetWindowLongW(wnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
        OffsetRect(&r, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top);
    return r;
}

thread_local HHOOK g_hook = nullptr;
thread_local HWND g_owner = nullptr;

LRESULT CALLBACK cbtProc(int code, WPARAM wp, LPARAM lp) {
    const HHOOK hook = g_hook;
    if (code == HCBT_ACTIVATE && hook) {
        // the message box's own window: the first one activated while the hook is set
        UnhookWindowsHookEx(hook);
        g_hook = nullptr;
        centreOn(reinterpret_cast<HWND>(wp), g_owner);
    }
    return CallNextHookEx(hook, code, wp, lp);
}

// ---- remembered places ----
std::map<std::string, WindowPlace>* g_places = nullptr;
std::function<void()> g_save;
std::string g_prefix; // the plug-in's: "Plugin"
bool g_ownersScreen = false; // the plug-in's: a remembered place counts on the owner's monitor only
const UINT_PTR kSubclass = 0x4A50; // the tracking subclass's id

struct Tracked {
    std::string name;
    bool maximiseFirst = false; // shown maximised the first time (it was maximised last)
    bool moving = false;        // the user drags or sizes it now: saved when that ends
};

// The window's place now into the store, and the file saved when it changed. A hidden or minimised window is not
// remembered (hiding into the notification area changes nothing).
void store(HWND wnd, const Tracked& t) {
    if (!g_places || !IsWindowVisible(wnd) || IsIconic(wnd)) return;
    const RECT r = normalRect(wnd);
    const WindowPlace p{r.left, r.top, r.right - r.left, r.bottom - r.top, IsZoomed(wnd) != FALSE};
    WindowPlace& slot = (*g_places)[t.name];
    if (slot.x == p.x && slot.y == p.y && slot.w == p.w && slot.h == p.h && slot.maximised == p.maximised) return;
    slot = p;
    if (g_save) g_save();
}

LRESULT CALLBACK trackProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR ref) {
    Tracked* t = reinterpret_cast<Tracked*>(ref);
    const LRESULT result = DefSubclassProc(wnd, msg, wp, lp);
    switch (msg) {
    case WM_ENTERSIZEMOVE:
        t->moving = true;
        break;
    case WM_EXITSIZEMOVE:
        t->moving = false;
        store(wnd, *t);
        break;
    case WM_WINDOWPOSCHANGED: { // maximise, restore, snap, Win + arrow keys, a window that fits its content
        const WINDOWPOS* p = reinterpret_cast<const WINDOWPOS*>(lp);
        if (!t->moving && (p->flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE)) store(wnd, *t);
        break;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(wnd, trackProc, kSubclass);
        delete t;
        break;
    default:
        break;
    }
    return result;
}

// Centred on the work area of the owner's monitor (the main monitor without an owner).
void centreOnScreen(HWND wnd, HWND owner) {
    HMONITOR mon = nullptr;
    if (owner && IsWindow(owner)) {
        const RECT o = normalRect(owner);
        mon = MonitorFromRect(&o, MONITOR_DEFAULTTONEAREST);
    } else {
        mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoW(mon, &mi)) return;
    const RECT& a = mi.rcWork;
    RECT w;
    GetWindowRect(wnd, &w);
    const int cx = w.right - w.left, cy = w.bottom - w.top;
    const int x = std::max<int>(a.left, (a.left + a.right - cx) / 2), y = std::max<int>(a.top, (a.top + a.bottom - cy) / 2);
    SetWindowPos(wnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// The remembered place, if its title bar is still on a monitor (the screens may have changed since) - in the plug-in
// on the owner's (the DJ program's screen).
bool restore(HWND wnd, const WindowPlace& p, HWND owner) {
    RECT w;
    GetWindowRect(wnd, &w);
    const bool sizable = (GetWindowLongW(wnd, GWL_STYLE) & WS_THICKFRAME) != 0;
    const int cx = sizable && p.w > 0 ? p.w : w.right - w.left, cy = sizable && p.h > 0 ? p.h : w.bottom - w.top;
    const POINT title{p.x + cx / 2, p.y + GetSystemMetricsForDpi(SM_CYCAPTION, GetDpiForWindow(wnd)) / 2 + 4};
    HMONITOR mon = MonitorFromPoint(title, MONITOR_DEFAULTTONULL);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (!mon || !GetMonitorInfoW(mon, &mi)) return false;
    if (g_ownersScreen && owner && IsWindow(owner)) {
        const RECT o = normalRect(owner);
        if (mon != MonitorFromRect(&o, MONITOR_DEFAULTTONEAREST)) return false;
    }
    const int y = std::max<int>(p.y, mi.rcWork.top); // the title bar stays reachable
    SetWindowPos(wnd, nullptr, p.x, y, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE);
    // on a monitor of another scale the window got that monitor's DPI on the way (and a scaled size): once more
    SetWindowPos(wnd, nullptr, p.x, y, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE);
    return true;
}

} // namespace

void centreOn(HWND wnd, HWND owner) {
    if (!wnd || !owner || !IsWindow(owner)) return;
    const RECT o = normalRect(owner);
    RECT w;
    GetWindowRect(wnd, &w);
    const int cx = w.right - w.left, cy = w.bottom - w.top;
    int x = (o.left + o.right - cx) / 2, y = (o.top + o.bottom - cy) / 2;
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoW(MonitorFromRect(&o, MONITOR_DEFAULTTONEAREST), &mi)) {
        const RECT& a = mi.rcWork;
        x = std::max<int>(a.left, std::min<int>(x, a.right - cx));
        y = std::max<int>(a.top, std::min<int>(y, a.bottom - cy)); // the title bar stays reachable
    }
    SetWindowPos(wnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

int messageBox(HWND owner, const wchar_t* text, const wchar_t* caption, UINT type) {
    if (owner && !g_hook) {
        g_owner = owner;
        g_hook = SetWindowsHookExW(WH_CBT, cbtProc, nullptr, GetCurrentThreadId());
    }
    const int result = MessageBoxW(owner, text, caption, type);
    if (g_hook) { // the box never became active
        UnhookWindowsHookEx(g_hook);
        g_hook = nullptr;
    }
    return result;
}

std::wstring explorerArgument(const std::wstring& file, bool fileIsThere) {
    if (fileIsThere) return L"/select,\"" + file + L"\"";
    return L"\"" + std::filesystem::path(file).parent_path().wstring() + L"\""; // not there (yet): its folder
}

void revealInExplorer(const std::wstring& file) {
    if (file.empty()) return;
    std::error_code ec;
    const std::wstring arg = explorerArgument(file, std::filesystem::exists(file, ec));
    ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
}

namespace {

// The task dialog's own callback: the link in its text, and the box centred on its owner (a task dialog has no CBT
// hook of ours - it is not a message box).
HRESULT CALLBACK fileBoxProc(HWND hwnd, UINT msg, WPARAM, LPARAM lp, LONG_PTR data) {
    if (msg == TDN_HYPERLINK_CLICKED) {
        revealInExplorer(reinterpret_cast<const wchar_t*>(lp));
        return S_OK;
    }
    if (msg == TDN_CREATED) {
        HWND owner = reinterpret_cast<HWND>(data);
        RECT b{}, o{};
        if (owner && IsWindow(owner) && GetWindowRect(hwnd, &b) && GetWindowRect(owner, &o)) {
            const int x = o.left + ((o.right - o.left) - (b.right - b.left)) / 2;
            const int y = o.top + ((o.bottom - o.top) - (b.bottom - b.top)) / 2;
            SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        }
    }
    return S_OK;
}

} // namespace

void fileBox(HWND owner, const wchar_t* caption, const wchar_t* instruction, const std::wstring& file,
             const wchar_t* body) {
    const std::wstring content = L"<a href=\"" + file + L"\">" + file + L"</a>\n\n" + body;
    const TASKDIALOG_BUTTON buttons[] = {{101, L"Show in Explorer"}};
    TASKDIALOGCONFIG c{};
    c.cbSize = sizeof c;
    c.hwndParent = owner;
    c.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
    c.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    c.pszWindowTitle = caption;
    c.pszMainIcon = TD_INFORMATION_ICON;
    c.pszMainInstruction = instruction;
    c.pszContent = content.c_str();
    c.pButtons = buttons;
    c.cButtons = 1;
    c.pfCallback = fileBoxProc;
    c.lpCallbackData = reinterpret_cast<LONG_PTR>(owner);
    int pressed = 0;
    if (FAILED(TaskDialogIndirect(&c, &pressed, nullptr, nullptr))) { // no task dialog: the plain box, as before
        const std::wstring text = std::wstring(instruction) + L"\n\n" + file + L"\n\n" + body +
                                  L"\n\nShall I show it in Explorer?";
        if (messageBox(owner, text.c_str(), caption, MB_YESNO | MB_ICONINFORMATION) == IDYES) revealInExplorer(file);
        return;
    }
    if (pressed == 101) revealInExplorer(file);
}

void setStore(std::map<std::string, WindowPlace>* places, std::function<void()> save, const std::string& prefix,
              bool ownersScreen) {
    g_places = places;
    g_save = std::move(save);
    g_prefix = prefix;
    g_ownersScreen = ownersScreen;
}

namespace {

// the store's name: with the plug-in's prefix ("PluginAbout" has it already)
std::string keyOf(const char* name) {
    return std::string(name).compare(0, g_prefix.size(), g_prefix) == 0 ? name : g_prefix + name;
}

} // namespace

namespace {

// how much of the others `r` covers (touching is not covering)
long long covered(const RECT& r, const std::vector<Spot>& others) {
    long long area = 0;
    for (const Spot& o : others) {
        const long long w = std::min(r.right, o.rect.right) - std::max(r.left, o.rect.left);
        const long long h = std::min(r.bottom, o.rect.bottom) - std::max(r.top, o.rect.top);
        if (w > 0 && h > 0) area += w * h;
    }
    return area;
}

} // namespace

int programWindowOf(const std::vector<HostWindow>& windows) {
    for (size_t i = 0; i < windows.size(); ++i) {
        const HostWindow& w = windows[i];
        if (w.shown && !w.owned && w.taskbar && !w.topmost && !w.ours) return static_cast<int>(i);
    }
    return -1;
}

RECT frameSpot(const RECT& work, const RECT& program, int cx, int cy, int slot, const std::vector<int>& slots,
               const std::vector<Spot>& others) {
    // inside the screen, the top left first (the title bar can be reached)
    const auto inside = [](int v, int lo, int hi) { return std::max<int>(lo, std::min<int>(v, hi)); };
    const int y = inside((program.top + program.bottom - cy) / 2, work.top, work.bottom - cy);
    const auto at = [&](int x) {
        x = inside(x, work.left, work.right - cx);
        return RECT{x, y, x + cx, y + cy};
    };
    // this instance's seat in the row of those loaded, the row centred on the DJ program's window
    const auto found = std::find(slots.begin(), slots.end(), slot);
    const int seats = found == slots.end() ? 1 : static_cast<int>(slots.size());
    const int seat = found == slots.end() ? 0 : static_cast<int>(found - slots.begin());
    const int width = seats * cx, room = work.right - work.left;
    int row = 0, step = cx; // the row's left edge, and from seat to seat
    if (width <= room) {
        row = inside((program.left + program.right - width) / 2, work.left, work.right - width);
    } else { // wider than the screen: squeezed onto it
        row = work.left;
        step = seats > 1 ? std::max(0, (room - cx) / (seats - 1)) : 0;
    }
    RECT best = at(row + seat * step);
    long long least = covered(best, others);
    if (least == 0) return best;
    const RECT middle = best;
    for (const Spot& o : others) {
        if (covered(middle, {o}) == 0) continue;
        const int right = o.rect.right, left = o.rect.left - cx;
        for (const int x : slot > o.slot ? std::vector<int>{right, left} : std::vector<int>{left, right}) {
            const RECT r = at(x);
            const long long c = covered(r, others);
            if (c < least) {
                best = r;
                least = c;
            }
        }
    }
    return best;
}

void remember(HWND wnd, const char* name, HWND owner) {
    if (!wnd) return;
    const std::string key = keyOf(name);
    const WindowPlace* p = nullptr;
    if (g_places) {
        auto it = g_places->find(key);
        if (it != g_places->end()) p = &it->second;
    }
    if (!p || !restore(wnd, *p, owner)) centreOnScreen(wnd, owner);
    if (!g_places) return;
    Tracked* t = new Tracked{key, p && p->maximised, false};
    if (!SetWindowSubclass(wnd, trackProc, kSubclass, reinterpret_cast<DWORD_PTR>(t))) delete t;
}

int showCommand(HWND wnd) {
    if (IsIconic(wnd)) return SW_RESTORE;
    if (IsWindowVisible(wnd)) return SW_SHOW;
    if (IsZoomed(wnd)) return SW_SHOWMAXIMIZED; // hidden while maximised
    DWORD_PTR ref = 0;
    if (GetWindowSubclass(wnd, trackProc, kSubclass, &ref) && ref) {
        Tracked* t = reinterpret_cast<Tracked*>(ref);
        if (t->maximiseFirst && (GetWindowLongW(wnd, GWL_STYLE) & WS_MAXIMIZEBOX)) {
            t->maximiseFirst = false;
            return SW_SHOWMAXIMIZED;
        }
    }
    return SW_SHOWNORMAL;
}

} // namespace ap::placement
