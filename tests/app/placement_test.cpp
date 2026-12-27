// SPDX-License-Identifier: GPL-3.0-or-later
// placement_test: where the DJ program's window around the plug-in's opens (placement::frameSpot) - the decks' windows
// side by side in the middle of the DJ program's main window, on whichever monitor that is (client, 2026-12-12: "it
// opens outside the main screen where VDJ runs - let it always open in the middle of the screen where VDJ runs", then
// "both decks side by side in the middle of the VDJ application window") - and which window is the DJ program's main
// one (placement::programWindowOf). Pure rules: no window is made.
#include "check.h"
#include "placement.h"

#include <cstdio>

using namespace ap;

namespace {

bool same(const RECT& a, const RECT& b) {
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

void print(const char* what, const RECT& r) {
    std::printf("-- %s: %ld,%ld .. %ld,%ld\n", what, r.left, r.top, r.right, r.bottom);
}

} // namespace

// What a click on a path hands Explorer (About's two links and the system report's box).
void explorerArguments() {
    std::printf("-- Explorer gets /select for a file that is there, its folder for one that is not\n");
    const std::wstring file = L"C:\\Users\\X\\AppData\\Roaming\\DJAP\\DJAP.ini";
    CHECK(ap::placement::explorerArgument(file, true) == L"/select,\"" + file + L"\"");
    CHECK(ap::placement::explorerArgument(file, false) == L"\"C:\\Users\\X\\AppData\\Roaming\\DJAP\"");
    // a path with a space is quoted whole, so Explorer takes it as one argument
    const std::wstring spaced = L"D:\\Some Folder\\DJAP-report-20261227-140311.txt";
    CHECK(ap::placement::explorerArgument(spaced, true) == L"/select,\"" + spaced + L"\"");
}

int main() {
    const int cx = 768, cy = 656; // the plug-in's window with the DJ program's frame, at 125 %
    const RECT laptop{0, 0, 1920, 1040}, wide{0, 0, 4096, 1104};

    // one deck, the DJ program filling its screen: in the middle - also on a monitor left of the main one, or above
    // and right of it
    {
        const RECT r = placement::frameSpot(laptop, laptop, cx, cy, 1, {1}, {});
        print("alone on 1920 x 1040", r);
        CHECK(same(r, RECT{576, 192, 1344, 848}));
        const RECT leftScreen{-1920, 0, 0, 1040};
        CHECK(same(placement::frameSpot(leftScreen, leftScreen, cx, cy, 1, {1}, {}), RECT{-1344, 192, -576, 848}));
        const RECT other{1920, -200, 4480, 1240};
        CHECK(same(placement::frameSpot(other, other, cx, cy, 2, {2}, {}), RECT{2816, 192, 3584, 848}));
        // an instance without a number (none in the list): alone in the middle
        CHECK(same(placement::frameSpot(wide, wide, cx, cy, 0, {1, 2}, {}), RECT{1664, 224, 2432, 880}));
    }
    // larger than the screen: the top left stays on it (the title bar can be reached)
    {
        const RECT small{0, 0, 700, 600}, smallLeft{-1000, 50, -300, 650};
        CHECK(same(placement::frameSpot(small, small, cx, cy, 1, {1}, {}), RECT{0, 0, 768, 656}));
        CHECK(same(placement::frameSpot(smallLeft, smallLeft, cx, cy, 1, {1}, {}), RECT{-1000, 50, -232, 706}));
    }

    // the DJ program's window on part of a wide screen (client, 2026-12-12: "both decks side by side in the middle of
    // the VDJ application window"): in the middle of that window, not of the screen
    {
        const RECT vdj{0, 0, 2200, 1104};
        const RECT alone = placement::frameSpot(wide, vdj, cx, cy, 1, {1}, {});
        print("alone on the DJ program's window", alone);
        CHECK(same(alone, RECT{716, 224, 1484, 880}));
        // two decks loaded: deck 1 left of its middle, deck 2 right of it - whichever opens first
        const RECT deck1 = placement::frameSpot(wide, vdj, cx, cy, 1, {1, 2}, {});
        const RECT deck2 = placement::frameSpot(wide, vdj, cx, cy, 2, {1, 2}, {});
        print("deck 1 of two", deck1);
        print("deck 2 of two", deck2);
        CHECK(same(deck1, RECT{332, 224, 1100, 880}));
        CHECK(same(deck2, RECT{1100, 224, 1868, 880}));
        CHECK(same(placement::frameSpot(wide, vdj, cx, cy, 2, {1, 2}, {{deck1, 1}}), deck2));
        CHECK(same(placement::frameSpot(wide, vdj, cx, cy, 1, {1, 2}, {{deck2, 2}}), deck1));
        // a smaller window of the DJ program: its middle, also in height
        CHECK(same(placement::frameSpot(wide, RECT{500, 300, 1700, 900}, cx, cy, 1, {1, 2}, {}),
                   RECT{332, 272, 1100, 928}));
        // near the screen's right edge: the pair pushed into the screen
        const RECT edge{3000, 0, 4096, 1104};
        CHECK(same(placement::frameSpot(wide, edge, cx, cy, 1, {1, 2}, {}), RECT{2560, 224, 3328, 880}));
        CHECK(same(placement::frameSpot(wide, edge, cx, cy, 2, {1, 2}, {}), RECT{3328, 224, 4096, 880}));
    }
    // the client's DJ computer (2026-12-12: "one full HD screen, 1920 x 1080"): the DJ program filling it, the plug-in
    // at 100 % (600 px and the frame: 616 x 528), the work area above a 40 px taskbar - the pair side by side, centred
    {
        const RECT fullHd{0, 0, 1920, 1040};
        const RECT deck1 = placement::frameSpot(fullHd, fullHd, 616, 528, 1, {1, 2}, {});
        const RECT deck2 = placement::frameSpot(fullHd, fullHd, 616, 528, 2, {1, 2}, {});
        print("full HD, deck 1", deck1);
        print("full HD, deck 2", deck2);
        CHECK(same(deck1, RECT{344, 256, 960, 784}));
        CHECK(same(deck2, RECT{960, 256, 1576, 784}));
    }
    // the DJ program filling a laptop's screen at 125 %: the pair side by side in its middle
    {
        CHECK(same(placement::frameSpot(laptop, laptop, cx, cy, 1, {1, 2}, {}), RECT{192, 192, 960, 848}));
        CHECK(same(placement::frameSpot(laptop, laptop, cx, cy, 2, {1, 2}, {}), RECT{960, 192, 1728, 848}));
        // a screen narrower than the pair: squeezed onto it, the two overlap
        const RECT narrow{0, 0, 1280, 1040};
        CHECK(same(placement::frameSpot(narrow, narrow, cx, cy, 1, {1, 2}, {}), RECT{0, 192, 768, 848}));
        CHECK(same(placement::frameSpot(narrow, narrow, cx, cy, 2, {1, 2}, {}), RECT{512, 192, 1280, 848}));
    }
    // three decks loaded: a row of three; numbers with a gap (instance 2 gone): the seats of those loaded
    {
        CHECK(same(placement::frameSpot(wide, wide, cx, cy, 2, {1, 2, 3}, {}), RECT{1664, 224, 2432, 880}));
        CHECK(same(placement::frameSpot(wide, wide, cx, cy, 3, {1, 2, 3}, {}), RECT{2432, 224, 3200, 880}));
        CHECK(same(placement::frameSpot(wide, wide, cx, cy, 3, {1, 3}, {}), RECT{2048, 224, 2816, 880}));
    }
    // the other deck's window moved by the user onto this one's seat: beside it where that is free
    {
        const RECT moved{960, 192, 1728, 848};
        const RECT r = placement::frameSpot(laptop, laptop, cx, cy, 2, {1, 2}, {{moved, 1}});
        print("deck 2 when deck 1 stands on its seat", r);
        CHECK(same(r, RECT{192, 192, 960, 848}));
        // out of the way (or on another monitor): the seat
        const RECT seat{960, 192, 1728, 848};
        CHECK(same(placement::frameSpot(laptop, laptop, cx, cy, 2, {1, 2}, {{RECT{0, 0, 500, 150}, 1}}), seat));
        CHECK(same(placement::frameSpot(laptop, laptop, cx, cy, 2, {1, 2}, {{RECT{-1344, 192, -576, 848}, 1}}), seat));
        // touching is not covering
        CHECK(same(placement::frameSpot(laptop, laptop, cx, cy, 2, {1, 2}, {{RECT{192, 192, 960, 848}, 1}}), seat));
    }
    // the DJ program's main window, when its frame has no owner (client, 2026-12-12: "the best way is to find out on
    // which monitor VDJ runs") - in Z order, the front one first
    {
        using H = placement::HostWindow;
        const H main{true, false, true, false, false};
        const H video{true, false, true, true, false};   // its video output on a second screen, kept on top
        const H tool{true, false, false, false, false};  // a floating tool window: no taskbar button
        const H dialog{true, true, true, false, false};  // a dialog of the main window
        const H hidden{false, false, true, false, false}; // hidden or minimised
        const H plugin{true, false, true, false, true};  // the plug-in's own (or a frame around one)
        CHECK(placement::programWindowOf({main}) == 0);
        CHECK(placement::programWindowOf({video, main}) == 1);
        CHECK(placement::programWindowOf({plugin, tool, dialog, hidden, main, video}) == 4);
        CHECK(placement::programWindowOf({hidden, main}) == 1);
        CHECK(placement::programWindowOf({main, H{true, false, true, false, false}}) == 0); // two: the front one
        CHECK(placement::programWindowOf({video, tool, plugin}) == -1);
        CHECK(placement::programWindowOf({}) == -1);
    }
    explorerArguments();
    return test::finish("placement_test");
}
