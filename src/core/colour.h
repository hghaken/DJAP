// SPDX-License-Identifier: GPL-3.0-or-later
// A deck's colour (docs/design.md 3.3): tone EQ (bass shelf, low-mid bell, presence bell, treble shelf, and up to six
// more bells - low, body, mid, upper-mid, high, air - as the EQ's count brings them in: params.h tonePointOn), the
// auto tone that pulls each song's balance towards a reference on every point in use, a sub bass an octave under the
// bass, and a loudness contour for quiet listening. Right after the leveller and input gain, before the compressor: the dynamics take
// the extra energy, the leveller keeps the loudness. Every filter is a state-variable filter whose gain and frequency
// glide (25 ms) - no clicks, no delay; a section at 0 dB is skipped, so a neutral colour is bit-exact.
#pragma once

#include "dsp.h"
#include "params.h"

namespace ap {

constexpr int kColourBlock = 16; // samples per control() call: the deck's control block (deck.h kControlBlock)

// How the auto tone shares a correction between the points in use: neighbouring bells overlap (Q 0.9), so each point
// at its own want would add up to about twice the correction between them. The gains g are fitted together - least
// squares: at each point's read frequency the summed correction should be what that point alone would give with its
// own w (the clamped want x amount), every g pulled lightly towards its w (kToneFitPull) and within its maximum. With
// four points, which hardly overlap, each gets about its own w. Built with the configuration (no allocation; about
// a hundred filter magnitudes at ten points).
constexpr double kToneFitPull = 0.05;
struct ToneFit {
    double a[kTonePoints][kTonePoints] = {}; // a[i][j]: point j's dB at point i's read frequency per dB of its gain
    double h[kTonePoints] = {};              // sum over i of a[i][j]^2, + kToneFitPull; 0: point j out of use
};
ToneFit toneFitOf(const PresetValues& v, double fs);
// One sweep of projected coordinate descent from the gains g (in and out: the corrections now, so it follows the
// wants as they move - one sweep per control block): w and max per point; a point out of use gets 0.
void toneFitSweep(const ToneFit& f, const double w[kTonePoints], const double max[kTonePoints], double g[kTonePoints]);

// The colour part of a deck's configuration (trivially copyable, inside DeckConfig).
struct ColourConfig {
    // bass, low-mid, presence, treble, loudness bass, loudness treble, low, mid, high, body, upper-mid, air (0 dB
    // while out of use; the auto tone corrects every point in use, not the loudness contour's two)
    static constexpr int kSections = 12;
    double gainDb[kSections] = {};
    double hz[kSections] = {100, 350, 3000, 8000, 100, 10000, 180, 1000, 5000, 600, 1800, 12000};
    double autoAmount = 0.0, autoMax = 6.0;   // 0..1, dB
    double autoHz[kTonePoints] = {};          // where EQ point n reads the auto tone's error (0: out of use)
    ToneFit fit;                              // the points' sharing of the correction (only with the auto tone on)
    double autoA = 0.0, autoFastA = 0.0;      // control-rate one-poles of the measurement (slow, first seconds)
    double subGain = 0.0, subHz = 80.0;
    double smooth = 0.0;                      // control-rate one-pole of gains and frequencies (25 ms)
    BiquadCoeffs band[kToneBands];            // the auto tone's measuring band-passes
    bool any() const;                          // anything to do at all
};

ColourConfig makeColourConfig(const PresetValues& v, double fs, double ctrlRate);

class ColourProcessor {
public:
    void prepare(double fs) { fs_ = fs; }
    // Clean state; gains and frequencies at once at their targets (a configuration before the first audio).
    void reset(const ColourConfig& c);
    // Per sample: the deck's input, measured for the auto tone.
    inline void measure(double mono) {
        if (!measuring_) return;
        for (int b = 0; b < kToneBands; ++b) {
            const double y = band_[b].process(mono);
            acc_[b] += y * y;
        }
        ++accN_;
    }
    // Per control block: the auto tone's averages and corrections (hold: the music is quiet or falling - keep them;
    // learn: the first seconds of a song - measure fast), the glides, the coefficients.
    void control(const ColourConfig& c, bool hold, bool learn);
    // Per sample, in place.
    void process(const ColourConfig& c, double& l, double& r);
    bool finite() const;
    // The auto tone's correction of EQ point n (params.h kTonePointFreq: 0 bass .. 9 air), dB; 0 out of use.
    double correctionDb(int n) const { return n >= 0 && n < kTonePoints ? corr_[n] : 0.0; }
    // The same at 100 % without its maximum - the reference minus the song's balance at the point - for the EQ
    // window's Auto tone tab (0 while it does not measure, and for a point out of use).
    double wantDb(int n) const { return n >= 0 && n < kTonePoints ? want_[n] : 0.0; }
    double sectionDb(int s) const { return gainS_[s]; }                            // fixed tone + auto tone now

private:
    void setSection(int s, bool ramp);
    void resetSub();

    double fs_ = 48000.0;
    // tone sections. A new design is reached in a straight line over the next control block, sample by sample:
    // a coefficient step from one block to the next would be a small jump on every block (a zipper on a bass tone)
    double gainS_[ColourConfig::kSections] = {}, hzS_[ColourConfig::kSections] = {};
    double designedDb_[ColourConfig::kSections] = {}, designedHz_[ColourConfig::kSections] = {}; // of next_
    bool on_[ColourConfig::kSections] = {};
    SvfCoeffs coef_[ColourConfig::kSections], next_[ColourConfig::kSections], step_[ColourConfig::kSections];
    int ramp_[ColourConfig::kSections] = {}; // samples left to reach next_
    SvfState st_[ColourConfig::kSections][2];
    // auto tone
    bool measuring_ = false, havePower_ = false;
    Biquad band_[kToneBands];
    double acc_[kToneBands] = {}, power_[kToneBands] = {};
    int accN_ = 0;
    double corr_[kTonePoints] = {}; // dB per EQ point
    double want_[kTonePoints] = {}; // the same at 100 % and without the maximum (wantDb)
    // sub bass (its gain and filters reached the same way)
    double subGainS_ = 0.0, subHzS_ = 80.0, env_ = 0.0, flip_ = 1.0, envAtt_ = 0.0, envRel_ = 0.0;
    double subGainNow_ = 0.0, subGainStep_ = 0.0;
    int subRamp_ = 0;
    bool subOn_ = false, positive_ = false;
    SvfCoeffs subIn_, subOut_, subInNext_, subOutNext_, subInStep_, subOutStep_;
    SvfState subSt_[4];
};

// The colour's frequency response in dB at hz: the tone sections in use (each with the auto tone's correction of its
// point, `autoDb[kTonePoints]`, dB, by point; nullptr = none) and the loudness contour, as the processing designs them.
// The sub bass is a generated tone, not a filter: not in the curve. For the spectrum window's EQ curve.
double colourCurveDb(const PresetValues& v, const double* autoDb, double fs, double hz);
// The same for one section s (0 bass, 1 low-mid, 2 presence, 3 treble, 4 / 5 the loudness contour's bass / treble,
// 6 low, 7 mid, 8 high, 9 body, 10 upper-mid, 11 air; 0 dB for a point out of use) with the auto tone's correction
// autoDb of its point (ignored for the contour's two and a point out of use).
double colourSectionDb(const PresetValues& v, int s, double autoDb, double fs, double hz);
// The section of EQ point n (params.h kTonePointFreq: 0 bass .. 8 treble, 9 air), and the point of section s (-1 for
// the loudness contour's two).
int toneSectionOf(int point);
int tonePointOfSection(int s);

// The auto tone's error (reference - balance, dB, one per band of kToneBandHz) at hz: a straight line in log frequency
// through the bands, held below the first and above the last.
double toneErrorAt(const double err[kToneBands], double hz);
// Where EQ point n reads that error with values v: a bell at its frequency, the bass shelf at 0.6 x its corner, the
// treble shelf at 1.25 x (inside the shelf's plateau: bass 100 Hz reads 60 Hz, treble 8 kHz reads 10 kHz).
double toneReadHz(const PresetValues& v, int n);
// The auto tone's largest correction of point n with the Maximum max: treble and air half of it - the top of an old
// recording is often its hiss. The one rule of the deck and DJAPCmd --tone.
double toneAutoMax(int n, double max);

// Long-term balance of a mono signal in the auto tone's bands: each band's mean power against the 1 kHz band, in dB
// (silent stretches left out). For calibrating the reference and checking it (DJAPCmd --tone).
void toneBalance(const float* mono, size_t n, double fs, double out[kToneBands]);

} // namespace ap
