// SPDX-License-Identifier: GPL-3.0-or-later
// The graphs of the EQ window's Auto tone tab (client, 2026-11-14: "make these graphical too"): four panels in one
// strip (graphstrip.h) -
//   the corrections of the last 60 s, a line per EQ point in use (bass .. air, params.h tonePointOn; the spectrum
//     window's colours, spectrumdraw.h nodeColour), with the maximum as lines above and under them; the points are
//     those of the EQ the deck plays - the corrections are its -, also while the window shows another EQ;
//   the amount: the correction against how far the song is from the reference at that point - a slope, cut off
//     at the maximum (treble and air: half) -, with each point in use where it is now;
//   the time: how fast the correction follows a change in the song's balance;
//   the correction now as an EQ curve.
#pragma once

#include "graphstrip.h"

namespace ap {

class AutoToneGraphs : public GraphStrip {
public:
    const char* stage() const override { return "Auto tone"; }
    bool owns(int param) const override { return param == pAutoAmount || param == pAutoMax || param == pAutoTime; }

protected:
    int markCount() const override { return kMarks; }
    int markParam(int mark) const override;
    bool markUpDown(int mark) const override { return mark != mTime; }
    void measure(HDC dc) override;
    void layout(int w, int h) override;
    void fillTips(std::vector<Tip>& out) override;
    void renderStill(HDC dc, int w, int h) override;
    void renderLayer(Gdiplus::Graphics& g, int w, int h) override; // the maximum's lines over the corrections
    void paintLive(HDC dc) override;
    bool stillStale() const override; // the deck's points in use changed (the names under the corrections)
    int lineAt(POINT pt) const override;
    bool dragValue(int mark, POINT pt, double& value) const override;
    int wheelParam(POINT pt) const override;
    double stepped(int param, int steps) const override;

private:
    static constexpr int kPanels = 4; // corrections, amount, time, correction now
    enum Mark { mMax, mAmount, mTime, kMarks };
    std::wstring valueText(int j) const;
    // The values of the EQ the deck plays (its points in use, their frequencies): the corrections are its; the window
    // may show another EQ (its list). Without a deck: the values shown.
    PresetValues played() const;
    static unsigned pointsOf(const PresetValues& v); // the points in use, a bit each

    RECT panel_[kPanels] = {};
    Plot plot_[kPanels];
    Legend legend_; // amount, maximum, time: in the first panel's header
    int titleW_ = 120;
    std::vector<Label> layerNames_;
    unsigned drawnPoints_ = 0; // the points whose names the still picture holds
};

} // namespace ap
