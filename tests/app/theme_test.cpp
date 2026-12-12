// SPDX-License-Identifier: GPL-3.0-or-later
// theme_test: the deck colours of the title bars (client, 2026-12-12: "deck 1 a blue and deck 2 a red background,
// the same as the VDJ decks" - "keep a strong contrast with the title text"; then "all windows of a deck"):
// the DJ program's deck colours, white title text that reads on both, and theme::setDeckColour taken by Windows.
#include "check.h"
#include "theme.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace ap;

namespace {

// WCAG 2 relative luminance of an sRGB colour (COLORREF 0x00BBGGRR; shifted by hand - GetRValue & co. on a constant
// warn under /WX)
double luminance(COLORREF c) {
    auto lin = [](unsigned v) {
        const double s = v / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * lin(c & 0xFF) + 0.7152 * lin((c >> 8) & 0xFF) + 0.0722 * lin((c >> 16) & 0xFF);
}

double contrast(COLORREF a, COLORREF b) {
    const double la = luminance(a), lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

DWORD windowsBuild() {
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    const auto get = reinterpret_cast<RtlGetVersionFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
    OSVERSIONINFOW v{};
    v.dwOSVersionInfoSize = sizeof v;
    return get && get(&v) == 0 ? v.dwBuildNumber : 0;
}

} // namespace

int main() {
    // the DJ program's deck colours, measured on its deck effect slots in the client's screenshot
    CHECK(theme::kDeckCaption[0] == RGB(21, 108, 137)); // deck 1: blue
    CHECK(theme::kDeckCaption[1] == RGB(172, 47, 55));  // deck 2: red
    CHECK(theme::kDeckCaptionText == RGB(255, 255, 255));
    // the title reads: WCAG AA for normal text (4.5 : 1) on both
    for (const COLORREF c : theme::kDeckCaption) {
        const double k = contrast(theme::kDeckCaptionText, c);
        std::printf("-- white on %06lX: %.2f : 1\n", static_cast<unsigned long>(c), k);
        CHECK(k >= 4.5);
    }
    // what each deck gets (Windows does not tell a caption colour back: the rule is checked here, its effect on the
    // screen by plugin_test --frames): deck 0 and 1 their colours with white text, any other deck - a third plug-in,
    // no deck - Windows' own (DWMWA_COLOR_DEFAULT) for both
    CHECK(theme::deckCaption(0) == theme::kDeckCaption[0] && theme::deckCaptionText(0) == theme::kDeckCaptionText);
    CHECK(theme::deckCaption(1) == theme::kDeckCaption[1] && theme::deckCaptionText(1) == theme::kDeckCaptionText);
    for (const int other : {2, 3, -1}) {
        CHECK(theme::deckCaption(other) == theme::kWindowsColour);
        CHECK(theme::deckCaptionText(other) == theme::kWindowsColour);
    }
    CHECK(theme::kWindowsColour == 0xFFFFFFFF);

    // Windows takes the colours (Windows 11, build 22000 and later; before it the call fails and changes nothing)
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"APThemeTest";
    RegisterClassW(&wc);
    HWND h = CreateWindowExW(0, wc.lpszClassName, L"theme_test", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, nullptr, nullptr,
                             wc.hInstance, nullptr);
    CHECK(h != nullptr);
    const DWORD build = windowsBuild();
    std::printf("-- Windows build %lu\n", static_cast<unsigned long>(build));
    const bool deck1 = theme::setDeckColour(h, 0), deck2 = theme::setDeckColour(h, 1);
    const bool deck3 = theme::setDeckColour(h, 2), none = theme::setDeckColour(h, -1); // Windows' own colours
    if (build >= 22000) {
        CHECK(deck1);
        CHECK(deck2);
        CHECK(deck3);
        CHECK(none);
    }
    DestroyWindow(h);
    return test::finish("theme_test");
}
