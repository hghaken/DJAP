// SPDX-License-Identifier: GPL-3.0-or-later
// The look of the main, preset and Audio windows (docs/design.md section 8): a brushed aluminium background - a light
// to darker gradient under a random pattern of fine horizontal brush strokes - and dark 3D push buttons that light up
// green while checked, the Bypass button green or red (owner-drawn, anti-aliased with GDI+). The meter panel and the analysis graphs keep their own
// dark look; small prompts keep the system look. Edit fields, drop-down lists and tabs are a light grey in the
// metal's tint instead of white.
#pragma once

#include <windows.h>

namespace ap::theme {

void init(); // GDI+ start-up: before the first window is created
void shutdown();

// The background of one top-level window: its whole client area rendered once per size into a bitmap, painted from
// there and handed to the child controls as a pattern brush (aligned to each control), so the strokes run on behind
// labels, check boxes and sliders without a seam.
class Metal {
public:
    Metal() = default;
    ~Metal();
    Metal(const Metal&) = delete;
    Metal& operator=(const Metal&) = delete;

    // The messages of the top-level window `top` this look takes care of: WM_ERASEBKGND, WM_PRINTCLIENT,
    // WM_CTLCOLORSTATIC / BTN (labels, check boxes, sliders on the metal; edit fields stay white), WM_DRAWITEM of the
    // 3D buttons, and WM_SIZE (re-renders; returns false so the window lays itself out too). True = handled.
    bool handle(HWND top, UINT msg, WPARAM wp, LPARAM lp, LRESULT& result);
    // Fills `r` of `dc`, in client coordinates of `child` (the top-level window itself or a window inside it).
    void paint(HDC dc, const RECT& r, HWND child);
    // A tab control drawn on this metal: tabs with rounded tops, the chosen one in the field grey (the Metal must
    // outlive the control).
    void makeTabs(HWND tabs);

private:
    void render(HWND top);
    void release();
    HBRUSH controlBrush(HDC dc, HWND child);

    HWND top_ = nullptr;
    HDC mem_ = nullptr;
    HBITMAP bmp_ = nullptr, old_ = nullptr;
    HBRUSH brush_ = nullptr;
    int w_ = 0, h_ = 0;
};

// Makes a push button (created with BS_OWNERDRAW) a 3D button: hover, pressed, disabled and focus states; its parent
// window's Metal::handle draws it.
void makeButton(HWND button);
// A drop-down list (CBS_DROPDOWNLIST) with its field in light grey instead of white; the list itself is grey through
// WM_CTLCOLORLISTBOX.
void makeCombo(HWND combo);
// A tab of a tab control made by Metal::makeTabs drawn in orange instead of grey: its values differ from their reset
// values (client, 2026-11-14: "give a tab whose settings are not the default ones another colour"). Kept in the
// tab's item data (TCIF_PARAM); redrawn only when it changes.
void setTabMarked(HWND tabs, int index, bool marked);
// A toggle button (About with an update): checked = lit green.
void setChecked(HWND button, bool on);
bool isChecked(HWND button);
// The Bypass button (client, 2026-10-29): "Bypass Off" on green while the deck processes, "Bypass On" on red while
// it is bypassed; isChecked() is true while bypassed.
void setBypass(HWND button, bool bypassed);
// Turns the rectangle r of dc grey - each pixel its luminance, a little dimmed: what a window shows of a bypassed
// deck (client, 2026-12-04: "in bypass everything grey" - the processing runs on unheard, its output is the input).
// Call it on the finished picture, before it goes to the screen.
void greyOut(HDC dc, const RECT& r);

// The title bars of a deck's windows in its DJ program's deck colour (client, 2026-12-12: "deck 1 a blue and deck 2
// a red background, the same as the VDJ decks", "keep a strong contrast with the title text", "all windows of a
// deck"): the DJ program's blue and red, measured on its deck effect slots; white text (5.9 : 1 and 6.6 : 1 - black would give
// 3.5 and 3.2). Deck 0 blue, 1 red; any other (-1: no deck, 2: a third plug-in) Windows' own colours. Caption, text and
// border through DWM (Windows 11, build 22000 and later): true when Windows took all three; before Windows 11 the call
// fails and the title bar stays as it is. Nothing else of the window changes - it may be the host's frame.
constexpr COLORREF kDeckCaption[2] = {RGB(21, 108, 137), RGB(172, 47, 55)};
constexpr COLORREF kDeckCaptionText = RGB(255, 255, 255);
constexpr COLORREF kWindowsColour = 0xFFFFFFFF; // DWMWA_COLOR_DEFAULT: Windows' own colour
// What setDeckColour gives deck `deck`: the caption (also the border) and the title text.
constexpr bool hasDeckColour(int deck) { return deck == 0 || deck == 1; }
constexpr COLORREF deckCaption(int deck) { return hasDeckColour(deck) ? kDeckCaption[deck] : kWindowsColour; }
constexpr COLORREF deckCaptionText(int deck) { return hasDeckColour(deck) ? kDeckCaptionText : kWindowsColour; }
bool setDeckColour(HWND top, int deck);

} // namespace ap::theme
