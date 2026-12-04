// SPDX-License-Identifier: GPL-3.0-or-later
// The graph of the EQ window's Tone tab (client, 2026-11-14: "make these graphical too"): the EQ curve over the
// deck's spectrum, one panel in a strip (graphstrip.h) - the tone sections (bass shelf, low-mid bell, presence bell,
// treble shelf, and as many more of the low, body, mid, upper-mid, high and air bells as the EQ's count brings in:
// tonePointOn; client, 2026-12-04) each a thin line in its colour and a point to drag both ways (left / right its
// frequency, up / down its gain), together the thick line; the auto tone's corrections now dashed. The names and
// colours are the spectrum window's (spectrumdraw.h), which can drag the same points. Through each point an upright
// dashed line (its frequency, dragged left / right) and a level one (its gain, dragged up / down), and its name with
// both values beside it (client, 2026-11-14: "add horizontal and vertical drag lines, and add the values"). In the
// header, behind the title, the EQ's count (ToneBands): "MB (6)" or 4 .. 10, with - and + and its reset icon.
#pragma once

#include "graphstrip.h"

namespace ap {

class ToneGraphs : public GraphStrip {
public:
    const char* stage() const override { return "Tone"; }
    bool owns(int param) const override;

protected:
    // marks 0..9 the points (both ways; params.h kTonePointFreq order), 10..19 their upright lines (the frequency),
    // 20..29 their level lines (the gain); those of points out of use are not drawn and not taken
    int markCount() const override { return 3 * kTonePoints; }
    int markParam(int mark) const override;  // a point's or upright line's frequency, a level line's gain
    int markParam2(int mark) const override; // a point's gain
    bool markUpDown(int mark) const override { return mark >= 2 * kTonePoints; }
    int lineAt(POINT pt) const override;
    int partner(int param) const override;  // a point's gain <-> its frequency: one reset icon for both
    void measure(HDC dc) override;
    void layout(int w, int h) override;
    void fillTips(std::vector<Tip>& out) override;
    void renderStill(HDC dc, int w, int h) override;
    void renderLayer(Gdiplus::Graphics& g, int w, int h) override; // the curves and points over the spectrum
    void paintLive(HDC dc) override;
    bool dragValue(int mark, POINT pt, double& value) const override;
    bool dragValue2(int mark, POINT pt, double& value) const override;
    int wheelParam(POINT pt) const override;
    double stepped(int param, int steps) const override; // the count by its own rule (toneBandsStepped)

private:
    std::wstring valueText(int point) const;
    std::wstring bandsText() const; // "MB (6)" or "8"

    RECT panel_ = {};
    Plot plot_;
    Legend all_;    // every point: name, gain and frequency, measured once
    Legend legend_; // those in use (layout)
    int pointOf_[kTonePoints] = {}; // legend_ item -> point
    int titleW_ = 120;
    RECT bandsItem_ = {};  // "Bands MB (6)" with its steppers, behind the title (its icon: icons_[0])
    int bandsLabelW_ = 30, bandsValueW_ = 40;
    std::vector<Label> layerNames_;
    // where the lines were drawn (renderLayer): each upright line's x, each level line's y and its left and right end
    double lineX_[kTonePoints] = {}, lineY_[kTonePoints] = {}, lineL_[kTonePoints] = {}, lineR_[kTonePoints] = {};
};

} // namespace ap
