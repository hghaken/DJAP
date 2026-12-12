// SPDX-License-Identifier: GPL-3.0-or-later
// placement_test: where the DJ program's window around the plug-in's opens (placement::frameSpot) - in the middle of
// the DJ program's screen, whichever monitor that is, and beside the window of another deck open at that moment
// (client, 2026-12-12: "it opens outside the main screen where VDJ runs - let it always open in the middle of the
// screen where VDJ runs"). Pure geometry: no window is made.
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

int main() {
    const int cx = 768, cy = 656; // the plug-in's window with the DJ program's frame, at 125 %
    const RECT laptop{0, 0, 1920, 1040}, wide{0, 0, 4096, 1104};

    // alone: in the middle of the DJ program's screen - also on a monitor left of the main one, or above and right of it
    {
        const RECT r = placement::frameSpot(laptop, cx, cy, 1, {});
        print("alone on 1920 x 1040", r);
        CHECK(same(r, RECT{576, 192, 1344, 848}));
        const RECT left = placement::frameSpot(RECT{-1920, 0, 0, 1040}, cx, cy, 1, {});
        CHECK(same(left, RECT{-1344, 192, -576, 848}));
        const RECT other = placement::frameSpot(RECT{1920, -200, 4480, 1240}, cx, cy, 2, {});
        CHECK(same(other, RECT{2816, 192, 3584, 848}));
    }
    // larger than the screen: the top left stays on it (the title bar can be reached)
    CHECK(same(placement::frameSpot(RECT{0, 0, 700, 600}, cx, cy, 1, {}), RECT{0, 0, 768, 656}));
    CHECK(same(placement::frameSpot(RECT{-1000, 50, -300, 650}, cx, cy, 1, {}), RECT{-1000, 50, -232, 706}));

    // two decks on a wide screen: deck 1 in the middle, deck 2 beside it on the right - and the other way round
    {
        const RECT deck1{1664, 224, 2432, 880};
        CHECK(same(placement::frameSpot(wide, cx, cy, 1, {}), deck1));
        const RECT deck2 = placement::frameSpot(wide, cx, cy, 2, {{deck1, 1}});
        print("deck 2 beside deck 1", deck2);
        CHECK(same(deck2, RECT{2432, 224, 3200, 880}));
        const RECT first = placement::frameSpot(wide, cx, cy, 1, {{deck1, 2}}); // deck 2 opened first, in the middle
        CHECK(same(first, RECT{896, 224, 1664, 880}));
        // a third: right of deck 1 is deck 2's, so left of deck 1
        const RECT third = placement::frameSpot(wide, cx, cy, 3, {{deck1, 1}, {deck2, 2}});
        CHECK(same(third, RECT{896, 224, 1664, 880}));
    }
    // a laptop: beside deck 1 does not fit - pushed into the screen, the two overlap a little (right, as deck 2's side)
    {
        const RECT deck1{576, 192, 1344, 848};
        const RECT deck2 = placement::frameSpot(laptop, cx, cy, 2, {{deck1, 1}});
        print("deck 2 on a laptop", deck2);
        CHECK(same(deck2, RECT{1152, 192, 1920, 848}));
        const RECT back = placement::frameSpot(laptop, cx, cy, 1, {{deck1, 2}});
        CHECK(same(back, RECT{0, 192, 768, 848}));
    }
    // the other deck's window moved aside by the user: beside it where that is free
    {
        const RECT moved{100, 100, 868, 756};
        CHECK(same(placement::frameSpot(laptop, cx, cy, 2, {{moved, 1}}), RECT{868, 192, 1636, 848}));
        // out of the way altogether (or on another monitor): the middle
        CHECK(same(placement::frameSpot(laptop, cx, cy, 2, {{RECT{0, 0, 500, 150}, 1}}), RECT{576, 192, 1344, 848}));
        CHECK(same(placement::frameSpot(laptop, cx, cy, 2, {{RECT{-1344, 192, -576, 848}, 1}}),
                   RECT{576, 192, 1344, 848}));
        // touching is not covering
        CHECK(same(placement::frameSpot(laptop, cx, cy, 2, {{RECT{0, 192, 576, 848}, 1}}), RECT{576, 192, 1344, 848}));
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
    return test::finish("placement_test");
}
