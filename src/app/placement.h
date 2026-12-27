// SPDX-License-Identifier: GPL-3.0-or-later
// Where the program's own windows and message boxes appear. A message box (and a small prompt) is centred on the
// window it belongs to (the client), kept inside that window's monitor work area. A window remembers its place
// (client, 2026-10-26: "when no position is known: centre it in the middle of the screen; after that remember every
// change of every window - position and size - and write it into the ini file").
#pragma once

#include "settings.h"

#include <windows.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ap::placement {

// Moves the top-level window `wnd` (keeping its size) so that its centre is on the centre of `owner` - also when the
// owner is minimised or hidden in the notification area (its normal position counts) - within the work area of the
// owner's monitor. Without an owner nothing moves.
void centreOn(HWND wnd, HWND owner);

// MessageBoxW, centred on `owner` the same way (a CBT hook moves the box when it is first activated).
int messageBox(HWND owner, const wchar_t* text, const wchar_t* caption, UINT type);

// Opens the file's folder in Explorer with the file selected; when it is not there (yet), the folder itself. The one
// rule for every place DJAP names a file the user may want to reach (client, 2026-12-27: "maak twee links zodat we
// er direct naar toe springen via file explorer").
void revealInExplorer(const std::wstring& file);
// What that hands Explorer: `/select,"<file>"` when the file is there, else the folder in quotes. A pure rule, so
// placement_test checks it without opening a window.
std::wstring explorerArgument(const std::wstring& file, bool fileIsThere);

// A box that names a file just written: the path in it is a link, and a button does the same - a message box cannot
// hold a link, so this is a task dialog (comctl32 v6), centred on its owner like messageBox.
void fileBox(HWND owner, const wchar_t* caption, const wchar_t* instruction, const std::wstring& file,
             const wchar_t* body);

// The remembered places: the program sets them once, before its first window (its Settings' windows and the
// function that saves the settings file); the plug-in while a window of its DLL is open, with the prefix "Plugin" -
// its windows' names in the store (PluginSpectrum, ...), so the program's places stay the program's (client,
// 2026-10-29: "the plug-in does not remember the windows' places and sizes"). Without a store a window is only
// centred on the screen and nothing is remembered. `ownersScreen` (the plug-in): a remembered place counts only on
// its owner's monitor - the DJ program's screen, where the plug-in's window opens - else the window is centred there
// (client, 2026-12-12: the plug-in's windows opened outside the screen where the DJ program runs).
void setStore(std::map<std::string, WindowPlace>* places, std::function<void()> save, const std::string& prefix = {},
              bool ownersScreen = false);

// Called once after creating a window, with its name (the ini key: Main, Setup, Loudness, Colour, Analysis,
// Spectrum, About) and its owner: the window goes to its remembered place - the size too when it can be resized -
// if that place is still on a monitor (in the plug-in: on its owner's); else it is centred on the screen (the owner's
// monitor, or the main one).
// From then on every move, resize, maximise or restore is remembered and saved (a drag once, when it ends).
void remember(HWND wnd, const char* name, HWND owner);

// The DJ program's window around the plug-in's (client, 2026-12-12: "it opens outside the main screen where VDJ runs,
// so I cannot adjust it - let it always open in the middle of the screen where VDJ runs", then "both decks side by
// side in the middle of the VDJ application window"): where it goes when it opens. The instances loaded now (`slots`,
// their numbers from low to high; deck 1, deck 2, ...) have a seat each in one row of `cx` x `cy` windows, side by
// side, centred on `program` - the DJ program's main window, or the work area without one - and pushed into `work`,
// the work area of its monitor, the top left first; a row wider than `work` is squeezed into it (the windows then
// overlap). This instance (`slot`; one not in `slots` sits alone) takes its seat. When that covers the window of
// another instance open at that moment (`others`: their windows now, and their slots - one the user moved there), it
// goes beside that one at the same height: a higher slot to its right, a lower one to its left, the other side when
// that covers more, pushed into `work`. Of all the places tried, the one that covers the least of the others.
struct Spot {
    RECT rect;
    int slot;
};
RECT frameSpot(const RECT& work, const RECT& program, int cx, int cy, int slot, const std::vector<int>& slots,
               const std::vector<Spot>& others);

// What the plug-in sees of a top-level window of the DJ program's process - for finding the DJ program's main window,
// whose screen the plug-in's window opens on, when the host gives its frame no owner (client, 2026-12-12: "the best
// way is to find out on which monitor VDJ runs").
struct HostWindow {
    bool shown;   // visible and not minimised
    bool owned;   // it has an owner (a dialog, a tool window of another)
    bool taskbar; // it has a button on the taskbar (WS_EX_APPWINDOW, or no WS_EX_TOOLWINDOW)
    bool topmost; // it keeps itself in front of every other (WS_EX_TOPMOST): a video output on a second screen
    bool ours;    // the plug-in's own window, or a frame around one
};
// The DJ program's main window among `windows` (in Z order, the front one first): the front-most that is shown, has
// no owner, has a taskbar button, does not keep itself on top and is not the plug-in's. -1 when there is none.
int programWindowOf(const std::vector<HostWindow>& windows);

// The ShowWindow command that shows the window as remembered: restored when minimised, maximised the first time
// when it was maximised last, else normal (a window already shown stays as it is).
int showCommand(HWND wnd);

} // namespace ap::placement
