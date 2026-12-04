// SPDX-License-Identifier: GPL-3.0-or-later
#include "tonegraph.h"

#include "colour.h"
#include "graphgdi.h"
#include "spectrumdraw.h"

#include <cmath>
#include <cstdlib>

namespace ap {

using namespace graph;

namespace {

const double kLoHz = 20.0, kHiHz = 20000.0, kRangeDb = 15.0, kSpecRangeDb = 60.0, kFs = 48000.0;
constexpr int kPoints = kTonePoints;
// the spectrum window's names and colours (spectrumdraw.cpp): each point's own, the contour grey, the curve yellow
const COLORREF kContour = RGB(150, 155, 162), kCurve = RGB(250, 220, 90);

std::wstring hzText(double hz) { return hz >= 1000.0 ? number(hz / 1000.0, 1, L" kHz") : number(hz, 0, L" Hz"); }

} // namespace

bool ToneGraphs::owns(int param) const {
    if (param == pToneBands) return true;
    for (int n = 0; n < kPoints; ++n)
        if (param == kTonePointFreq[n] || param == kTonePointGain[n]) return true;
    return false;
}

int ToneGraphs::markParam(int mark) const {
    if (mark >= 0 && mark < 2 * kPoints) return kTonePointFreq[mark % kPoints];
    return mark >= 2 * kPoints && mark < 3 * kPoints ? kTonePointGain[mark - 2 * kPoints] : -1;
}

int ToneGraphs::markParam2(int mark) const { return mark >= 0 && mark < kPoints ? kTonePointGain[mark] : -1; }

int ToneGraphs::partner(int param) const {
    for (int n = 0; n < kPoints; ++n) {
        if (param == kTonePointGain[n]) return kTonePointFreq[n];
        if (param == kTonePointFreq[n]) return kTonePointGain[n];
    }
    return -1;
}

// Every point measured once (the font); layout picks those in use for the deck's band count.
void ToneGraphs::measure(HDC dc) {
    static const wchar_t* const kWidest[kPoints] = {
        L"+12.0 dB  250 Hz",  L"+12.0 dB  500 Hz",  L"+12.0 dB  1000 Hz", L"+12.0 dB  1.5 kHz",  L"+12.0 dB  2.5 kHz",
        L"+12.0 dB  4.0 kHz", L"+12.0 dB  6.0 kHz", L"+12.0 dB  12.0 kHz", L"+12.0 dB  16.0 kHz", L"+12.0 dB  18.0 kHz"};
    all_.count = kPoints;
    for (int n = 0; n < kPoints; ++n) {
        all_.param[n] = kTonePointGain[n];
        all_.name[n] = spectrum::nodeName(n);
        all_.widest[n] = kWidest[n];
    }
    measureLegend(dc, all_);
    titleW_ = textWidth(dc, L"Tone");
    bandsLabelW_ = textWidth(dc, L"Bands");
    bandsValueW_ = std::max(textWidth(dc, L"MB (7)"), textWidth(dc, L"10"));
}

std::wstring ToneGraphs::bandsText() const {
    const int n = tonePointCount(values_);
    return values_[pToneBands] < kToneMbRule + 0.5 ? L"MB (" + std::to_wstring(n) + L")" : std::to_wstring(n);
}

// One panel: behind the title the count with its - and + and reset icon, then the legend of the points in use in
// its header (on the title's line where it fits, else under it), the curve under them.
void ToneGraphs::layout(int w, int h) {
    const int pad = px(5);
    panel_ = {pad, pad, w - pad, h - pad};
    const int rowH = px(18), top = static_cast<int>(panel_.top) + px(3) - (rowH - textH_) / 2;
    const int left = static_cast<int>(panel_.left) + px(6), labelX = left + titleW_ + px(16);
    const int minusX = labelX + bandsLabelW_ + px(8) + bandsValueW_ + px(8), plusX = minusX + px(18) + px(4);
    const int iconX = plusX + px(18) + px(4);
    bandsItem_ = {labelX, top, minusX, top + rowH};
    steppers_.push_back({RECT{minusX, top + px(1), minusX + px(18), top + rowH - px(1)}, pToneBands, -1, L"\x2212"});
    steppers_.push_back({RECT{plusX, top + px(1), plusX + px(18), top + rowH - px(1)}, pToneBands, 1, L"+"});
    icons_.push_back({RECT{iconX, top, iconX + px(22), top + rowH}, pToneBands});
    legend_.count = 0;
    for (int n = 0; n < kPoints; ++n) {
        if (!tonePointOn(values_, n)) continue;
        const int j = legend_.count++;
        legend_.param[j] = all_.param[n];
        legend_.name[j] = all_.name[n];
        legend_.widest[j] = all_.widest[n];
        legend_.nameW[j] = all_.nameW[n];
        legend_.valueW[j] = all_.valueW[n];
        pointOf_[j] = n;
    }
    layoutLegend(legend_, panel_, iconX + px(22) - left, 0); // the legend behind the count's icon
}

// The same number of tools every time (the tooltip control keeps its tools by number): the header's - the curve's
// text left and right of the count, the count's name and its icon -, the rest of the panel's, and a tool per point
// for its name and its reset icon, in the points' order: a point out of use has an empty rectangle.
void ToneGraphs::fillTips(std::vector<Tip>& out) {
    static const wchar_t* const kCurveTip =
        L"The EQ's tone: four sections - the bass shelf, the low-mid bell, the presence bell and the treble shelf - "
        L"and as many more bells as Bands (in the top line) brings in: 5 the mid, 6 the low too, 7 the high, 8 the air, "
        L"9 the body, 10 the upper-mid. MB takes the count from the loudness preset's MB Compressor (as many as it "
        L"has bands, at least 4). Each section a thin line in its colour, together the thick yellow line (with the "
        L"contour when that is on, grey). A bell the count leaves out keeps its values and is silent. Behind: the deck's "
        L"spectrum, grey going in, the line coming out. Dashed: the curve with the auto tone's corrections of this "
        L"moment.\n\nDrag a point: left or right moves its frequency, up or down its gain. Or drag one of its dashed "
        L"lines: the upright one anywhere along it for the frequency alone, the level one for the gain alone. Each "
        L"point's name carries its gain and frequency. The mouse wheel over a point, its level line or its name in the "
        L"legend steps its gain by 0.5 dB, over its upright line its frequency. The arrow behind a value in the "
        L"legend sets the point back - its gain and its frequency.";
    const RECT& c = panel_;
    const RECT& lb = legend_.bounds;
    const RECT& bandsIcon = icons_[0].rect;
    const LONG hb = legend_.inLine ? legend_.headerBottom : lb.top; // the header: the title's line
    out.push_back({RECT{c.left, c.top, bandsItem_.left, hb}, kCurveTip, -1, -1});
    out.push_back({RECT{bandsItem_.left, c.top, bandsIcon.left, hb}, nullptr, pToneBands, -1});
    out.push_back({bandsIcon, nullptr, -1, pToneBands});
    out.push_back({RECT{bandsIcon.right, c.top, legend_.inLine ? lb.left : c.right, hb}, kCurveTip, -1, -1});
    if (legend_.inLine) {
        out.push_back({RECT{lb.right, c.top, c.right, hb}, kCurveTip, -1, -1});
        out.push_back({RECT{c.left, hb, c.right, c.bottom}, kCurveTip, -1, -1});
    } else {
        out.push_back({RECT{lb.right, lb.top, c.right, c.bottom}, kCurveTip, -1, -1});
        out.push_back({RECT{c.left, lb.bottom, lb.right, c.bottom}, kCurveTip, -1, -1});
    }
    RECT item[kPoints] = {}, icon[kPoints] = {};
    for (int j = 0; j < legend_.count; ++j) item[pointOf_[j]] = legend_.item[j];
    for (const Icon& i : icons_)
        for (int n = 0; n < kPoints; ++n)
            if (i.param == kTonePointGain[n]) icon[n] = i.rect;
    for (int n = 0; n < kPoints; ++n) out.push_back({item[n], nullptr, kTonePointGain[n], -1});
    for (int n = 0; n < kPoints; ++n) out.push_back({icon[n], nullptr, -1, kTonePointGain[n]});
}

std::wstring ToneGraphs::valueText(int n) const {
    return number(values_[static_cast<size_t>(kTonePointGain[n])], 1, L" dB", true) + L"  " +
           hzText(values_[static_cast<size_t>(kTonePointFreq[n])]);
}

void ToneGraphs::renderStill(HDC dc, int w, int h) {
    (void)w, (void)h;
    const int th = textH_;
    std::vector<Label> all;
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.Clear(col(kBack));
        drawPanels(g, &panel_, 1);
    }
    all.push_back({static_cast<int>(panel_.left) + px(6), static_cast<int>(panel_.top) + px(3), L"Tone", kDim, TA_LEFT});
    {
        const int y = static_cast<int>(bandsItem_.top + (bandsItem_.bottom - bandsItem_.top - th) / 2.0 + 0.5);
        all.push_back({static_cast<int>(bandsItem_.left), y, L"Bands", kDim, TA_LEFT});
        all.push_back({static_cast<int>(bandsItem_.left) + bandsLabelW_ + px(8), y, bandsText(), kOrange, TA_LEFT});
    }
    plot_.l = panel_.left + px(34);
    plot_.r = panel_.right - px(10);
    plot_.t = legend_.headerBottom + px(8);
    plot_.b = panel_.bottom - th - px(10);
    plot_.logX = true;
    plot_.x0 = kLoHz;
    plot_.x1 = kHiHz;
    plot_.y0 = -kRangeDb;
    plot_.y1 = kRangeDb;
    for (int j = 0; j < legend_.count; ++j) {
        const RECT& item = legend_.item[j];
        const int y = static_cast<int>(item.top + (item.bottom - item.top - th) / 2.0 + 0.5);
        all.push_back({static_cast<int>(item.left), y, legend_.name[j], spectrum::nodeColour(pointOf_[j]), TA_LEFT});
        all.push_back({static_cast<int>(item.right) - px(2), y, valueText(pointOf_[j]), kOrange, TA_RIGHT});
    }
    // the scales: dB at the left, Hz under the plot
    for (double db : {-12.0, -6.0, 0.0, 6.0, 12.0})
        all.push_back({static_cast<int>(plot_.l) - px(5), static_cast<int>(plot_.Y(db)) - th / 2, number(db, 0, L"", db > 0),
                       kDim, TA_RIGHT});
    for (double hz : {50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0})
        all.push_back({static_cast<int>(plot_.X(hz)), static_cast<int>(plot_.b) + px(3),
                       hz >= 1000.0 ? number(hz / 1000.0, 0, L" k") : number(hz, 0, L""), kDim, TA_CENTER});
    labels(dc, all);
}

// Over the spectrum: the grid, the sub bass's range, each section's line, the total, the points and their names.
void ToneGraphs::renderLayer(Gdiplus::Graphics& g, int w, int h) {
    (void)w, (void)h;
    using namespace Gdiplus;
    layerNames_.clear();
    const Plot& q = plot_;
    const int th = textH_;
    const float lw = static_cast<float>(std::max(1.0, dpi_ / 96.0));
    auto row = [](double y) { return std::floor(y) + 0.5; };
    Pen grid(col(kGrid), lw), dots(col(kGrid), lw);
    dots.SetDashStyle(DashStyleDot);
    for (double db : {-12.0, -6.0, 6.0, 12.0}) g.DrawLine(&dots, pt(q.l, row(q.Y(db))), pt(q.r, row(q.Y(db))));
    for (double hz : {100.0, 1000.0, 10000.0}) g.DrawLine(&dots, pt(row(q.X(hz)), q.t), pt(row(q.X(hz)), q.b));
    g.DrawLine(&grid, pt(q.l, row(q.Y(0))), pt(q.r, row(q.Y(0))));
    const double sub = values_[pSubAmount];
    if (sub > 0.0) { // an octave under the bass, as the spectrum window shows it
        const double xa = q.X(std::max(kLoHz, values_[pSubFreq] / 2.0)), xb = q.X(values_[pSubFreq]);
        SolidBrush fill(col(spectrum::nodeColour(0), static_cast<int>(60 + 120 * sub / 100.0)));
        g.FillRectangle(&fill, static_cast<REAL>(xa), static_cast<REAL>(q.Y(0) - px(6)), static_cast<REAL>(xb - xa),
                        static_cast<REAL>(px(6)));
        layerNames_.push_back({static_cast<int>((xa + xb) / 2), static_cast<int>(q.Y(0)) - px(6) - th, L"sub",
                               spectrum::nodeColour(0), TA_CENTER});
    }
    const int n = std::max(96, static_cast<int>(q.r - q.l) / 3);
    std::vector<PointF> total, section[ColourConfig::kSections];
    for (int i = 0; i <= n; ++i) {
        const double hz = kLoHz * std::pow(kHiHz / kLoHz, static_cast<double>(i) / n), x = q.X(hz);
        double sum = 0.0;
        for (int s = 0; s < ColourConfig::kSections; ++s) {
            const double one = colourSectionDb(values_, s, 0.0, kFs, hz);
            sum += one;
            section[s].push_back(pt(x, q.Y(one)));
        }
        total.push_back(pt(x, q.Y(sum)));
    }
    g.SetClip(RectF(static_cast<REAL>(q.l - 1), static_cast<REAL>(q.t - 1), static_cast<REAL>(q.r - q.l + 2),
                    static_cast<REAL>(q.b - q.t + 2)));
    for (int s = 0; s < ColourConfig::kSections; ++s) {
        const int p = tonePointOfSection(s); // -1: the loudness contour's
        const double gain = p < 0                     ? values_[pLoudness]
                            : tonePointOn(values_, p) ? values_[static_cast<size_t>(kTonePointGain[p])]
                                                      : 0.0;
        if (gain == 0.0) continue;
        Pen one(col(p >= 0 ? spectrum::nodeColour(p) : kContour, 200), 1.2f * lw);
        g.DrawLines(&one, section[s].data(), static_cast<INT>(section[s].size()));
    }
    Pen curve(col(kCurve), 3.0f * lw);
    curve.SetLineJoin(LineJoinRound);
    g.DrawLines(&curve, total.data(), static_cast<INT>(total.size()));
    g.ResetClip();
    // Each point's name with its gain and frequency (client, 2026-11-14: "add the values"), over the point - under
    // it where the plot's top is in the way, or the name of the point before it; kept inside the plot. Only the
    // points in use for the band count.
    const double mr = px(55) / 10.0;
    bool on[kPoints] = {};
    double x[kPoints] = {}, y[kPoints] = {};
    std::vector<RECT> names;
    for (int s = 0; s < kPoints; ++s) {
        on[s] = tonePointOn(values_, s);
        if (!on[s]) continue;
        x[s] = q.X(values_[static_cast<size_t>(kTonePointFreq[s])]);
        y[s] = q.Y(values_[static_cast<size_t>(kTonePointGain[s])]);
        const std::wstring text = std::wstring(spectrum::nodeName(s)) + L" " + valueText(s);
        const int tw = textWidth(text);
        auto place = [&](bool under) {
            const double top = under ? y[s] + mr + px(3) : y[s] - mr - th - px(3);
            double left = std::min(q.r - tw, std::max(q.l, x[s] - tw / 2.0));
            return RECT{static_cast<LONG>(left), static_cast<LONG>(top), static_cast<LONG>(left + tw), static_cast<LONG>(top + th)};
        };
        bool under = y[s] - mr - th - px(3) < q.t;
        RECT r = place(under), both;
        if (!names.empty() && IntersectRect(&both, &r, &names.back())) {
            under = !under;
            r = place(under);
        }
        names.push_back(r);
        layerNames_.push_back({static_cast<int>(r.left), static_cast<int>(r.top), text, spectrum::nodeColour(s), TA_LEFT});
    }
    // Through each point the lines it is dragged by (client, the same day: "add horizontal and vertical drag lines"):
    // upright over the whole height - its frequency -, level over at most half the way to the nearest other point -
    // its gain; dashed in its colour, giving way to the names. A point out of use has none (and no line to take).
    for (int s = 0; s < kPoints; ++s) {
        if (!on[s]) {
            lineX_[s] = lineY_[s] = -1e9;
            lineL_[s] = 1.0;
            lineR_[s] = 0.0;
            continue;
        }
        double half = px(90);
        for (int o = 0; o < kPoints; ++o)
            if (o != s && on[o]) half = std::min(half, std::fabs(x[o] - x[s]) / 2.0);
        half = std::max(half, static_cast<double>(px(18)));
        lineX_[s] = row(x[s]);
        lineY_[s] = row(y[s]);
        lineL_[s] = std::max(q.l, x[s] - half);
        lineR_[s] = std::min(q.r, x[s] + half);
        Pen dash(col(spectrum::nodeColour(s), 170), lw);
        dash.SetDashStyle(DashStyleDash);
        lineAround(g, dash, true, lineX_[s], q.t, q.b, names);
        lineAround(g, dash, false, lineY_[s], lineL_[s], lineR_[s], names);
    }
    // the points: in their own colours, a ring of the panel's colour around them
    for (int s = 0; s < kPoints; ++s) {
        mark_[static_cast<size_t>(s)] = {-10000, -10000};
        if (!on[s]) continue;
        SolidBrush ring(col(kPanel)), fill(col(spectrum::nodeColour(s)));
        g.FillEllipse(&ring, static_cast<REAL>(x[s] - mr - 2 * lw), static_cast<REAL>(y[s] - mr - 2 * lw),
                      static_cast<REAL>(2 * (mr + 2 * lw)), static_cast<REAL>(2 * (mr + 2 * lw)));
        g.FillEllipse(&fill, static_cast<REAL>(x[s] - mr), static_cast<REAL>(y[s] - mr), static_cast<REAL>(2 * mr),
                      static_cast<REAL>(2 * mr));
        mark_[static_cast<size_t>(s)] = {static_cast<LONG>(x[s] + 0.5), static_cast<LONG>(y[s] + 0.5)};
    }
    for (size_t m = kPoints; m < mark_.size(); ++m) mark_[m] = {-10000, -10000}; // the lines are taken by lineAt
}

// An upright line is taken anywhere along it (the frequency), a level line anywhere along it (the gain) - the
// nearest within a few pixels; the points themselves (markAt) come first.
int ToneGraphs::lineAt(POINT p) const {
    const Plot& q = plot_;
    if (p.x < q.l - 2 || p.x > q.r + 2 || p.y < q.t - 2 || p.y > q.b + 2) return -1;
    const double reach = px(5);
    int best = -1;
    double bestD = reach + 1;
    for (int s = 0; s < kPoints; ++s) {
        const double d = std::fabs(p.x - lineX_[s]);
        if (d < bestD) {
            bestD = d;
            best = kPoints + s;
        }
    }
    if (best >= 0) return best;
    for (int s = 0; s < kPoints; ++s) {
        if (p.x < lineL_[s] || p.x > lineR_[s]) continue;
        const double d = std::fabs(p.y - lineY_[s]);
        if (d < bestD) {
            bestD = d;
            best = 2 * kPoints + s;
        }
    }
    return best;
}

// The spectrum behind (input area, output line), the layer over it, the curve with the auto tone now (dashed).
void ToneGraphs::paintLive(HDC dc) {
    const DeckAnalysis* an = analysis();
    const DeckMeters* m = meters();
    const bool playing = live();
    const Plot& q = plot_;
    {
        const int saved = clip(dc, q);
        if (an && playing && an->specIn.frames() > 0) {
            double top = -70.0;
            for (float v : an->specIn.points()) top = std::max(top, static_cast<double>(v));
            for (float v : an->specOut.points()) top = std::max(top, static_cast<double>(v));
            const double y1 = top + 3.0, y0 = y1 - kSpecRangeDb;
            auto sy = [&](double db) { return q.b - std::min(1.0, std::max(0.0, (db - y0) / (y1 - y0))) * (q.b - q.t); };
            std::vector<POINT> in, out;
            in.push_back(ipt(q.l, q.b));
            for (int i = 0; i < SpectrumAnalyzer::kPoints; ++i) {
                const double hz = SpectrumAnalyzer::pointHz(i);
                in.push_back(ipt(q.X(hz), sy(an->specIn.points()[static_cast<size_t>(i)])));
                out.push_back(ipt(q.X(hz), sy(an->specOut.points()[static_cast<size_t>(i)])));
            }
            in.push_back(ipt(q.r, q.b));
            polygon(dc, in, blend(kInput, kPanel, 0.22));
            polyline(dc, out, blend(kTeal, kPanel, 0.6), 1);
        }
        RestoreDC(dc, saved);
    }
    blendLayer(dc, RECT{static_cast<LONG>(q.l) - px(12), static_cast<LONG>(q.t) - px(12) - textH_,
                        static_cast<LONG>(q.r) + px(12), static_cast<LONG>(q.b) + px(12)});
    bool moves = false;
    double autoDb[kTonePoints] = {}; // the auto tone corrects every point in use
    for (int n = 0; n < kTonePoints && m && playing; ++n) {
        autoDb[n] = m->autoToneDb[n];
        moves = moves || std::fabs(autoDb[n]) > 0.05;
    }
    if (moves) {
        const int saved = clip(dc, q);
        std::vector<POINT> line;
        const int n = 96;
        for (int i = 0; i <= n; ++i) {
            const double hz = kLoHz * std::pow(kHiHz / kLoHz, static_cast<double>(i) / n);
            line.push_back(ipt(q.X(hz), q.Y(colourCurveDb(values_, autoDb, kFs, hz))));
        }
        polyline(dc, line, kCurve, 1, PS_DASH);
        RestoreDC(dc, saved);
    }
    labels(dc, layerNames_);
}

bool ToneGraphs::dragValue(int mark, POINT p, double& v) const {
    if (mark < 0 || mark >= 3 * kPoints) return false;
    // a point or an upright line: the frequency; a level line: the gain
    v = mark < 2 * kPoints ? plot_.fromX(p.x) : plot_.fromY(p.y);
    return true;
}

bool ToneGraphs::dragValue2(int mark, POINT p, double& v) const {
    if (mark < 0 || mark >= kPoints) return false;
    v = plot_.fromY(p.y);
    return true;
}

// The wheel steps a point's gain: over the point, its level line, or its name and value in the legend (or its
// icon); over its upright line, its frequency.
double ToneGraphs::stepped(int param, int steps) const {
    return param == pToneBands ? toneBandsStepped(values_, steps) : GraphStrip::stepped(param, steps);
}

int ToneGraphs::wheelParam(POINT p) const {
    if (PtInRect(&bandsItem_, p)) return pToneBands;
    for (const Stepper& s : steppers_)
        if (PtInRect(&s.rect, p)) return s.param;
    for (int j = 0; j < legend_.count; ++j)
        if (PtInRect(&legend_.item[j], p)) return legend_.param[j];
    for (const Icon& icon : icons_)
        if (PtInRect(&icon.rect, p)) return icon.param;
    const long reach = px(12);
    for (int s = 0; s < kPoints; ++s) {
        const long dx = p.x - mark_[static_cast<size_t>(s)].x, dy = p.y - mark_[static_cast<size_t>(s)].y;
        if (dx * dx + dy * dy <= reach * reach) return kTonePointGain[s];
    }
    const int line = lineAt(p);
    return line >= 0 ? markParam(line) : -1;
}

} // namespace ap
