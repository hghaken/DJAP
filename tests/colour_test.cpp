// SPDX-License-Identifier: GPL-3.0-or-later
// A deck's colour (docs/design.md 3.3): every tone section against its analog prototype, neutral = bit-exact again
// after a glide back, the loudness contour, the auto tone's correction (and its hold), the sub bass an octave down.
#include "check.h"
#include "colour.h"
#include "deckrun.h"

#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace ap;
using sig::Buffer;
using tdeck::allOff;
using tdeck::Stereo;

namespace {

const double fs = 48000.0;
const double kPiD = 3.14159265358979323846;

size_t frames(double s) { return static_cast<size_t>(s * fs + 0.5); }

// Gain in dB of a deck with values v at frequency f (a steady sine, after 0.5 s).
double gainAt(const PresetValues& v, double f) {
    const Buffer l = sig::sine(fs, f, -20, 1.0), r = sig::sine(fs, f, -20, 1.0, 90);
    const Stereo o = tdeck::run(fs, v, l, r);
    return tdeck::rmsDb(o.l, frames(0.5), frames(0.4)) - tdeck::rmsDb(l, frames(0.5), frames(0.4));
}

// Analog prototypes (RBJ), at the prewarped frequency ratio w.
double protoDb(SvfCoeffs::Mode mode, double w, double db, double q) {
    const double A = std::pow(10.0, db / 40.0);
    const std::complex<double> s(0.0, w);
    std::complex<double> h;
    if (mode == SvfCoeffs::LowShelf)
        h = A * (s * s + std::sqrt(A) / q * s + A) / (A * s * s + std::sqrt(A) / q * s + 1.0);
    else if (mode == SvfCoeffs::HighShelf)
        h = A * (A * s * s + std::sqrt(A) / q * s + 1.0) / (s * s + std::sqrt(A) / q * s + A);
    else
        h = (s * s + s * (A / q) + 1.0) / (s * s + s / (A * q) + 1.0);
    return 20.0 * std::log10(std::abs(h));
}

void sections() {
    std::printf("-- tone sections against their analog prototypes\n");
    struct Case {
        const char* name;
        Param gain, freq;
        SvfCoeffs::Mode mode;
        double q, hz, db;
    };
    const Case cases[] = {
        {"bass +6 @ 100", pToneBass, pToneBassFreq, SvfCoeffs::LowShelf, 0.70710678, 100, 6},
        {"bass -9 @ 60", pToneBass, pToneBassFreq, SvfCoeffs::LowShelf, 0.70710678, 60, -9},
        {"low-mid -6 @ 350", pToneLowMid, pToneLowMidFreq, SvfCoeffs::Bell, 0.9, 350, -6},
        {"presence +4 @ 3000", pTonePresence, pTonePresenceFreq, SvfCoeffs::Bell, 0.9, 3000, 4},
        {"treble +6 @ 8000", pToneTreble, pToneTrebleFreq, SvfCoeffs::HighShelf, 0.70710678, 8000, 6},
        {"treble -6 @ 5000", pToneTreble, pToneTrebleFreq, SvfCoeffs::HighShelf, 0.70710678, 5000, -6},
        {"low +5 @ 180", pToneLow, pToneLowFreq, SvfCoeffs::Bell, 0.9, 180, 5},
        {"mid -4 @ 1000", pToneMid, pToneMidFreq, SvfCoeffs::Bell, 0.9, 1000, -4},
        {"high +3 @ 5000", pToneHigh, pToneHighFreq, SvfCoeffs::Bell, 0.9, 5000, 3},
        {"body +5 @ 600", pToneBody, pToneBodyFreq, SvfCoeffs::Bell, 0.9, 600, 5},
        {"upper-mid -4 @ 1800", pToneUpperMid, pToneUpperMidFreq, SvfCoeffs::Bell, 0.9, 1800, -4},
        {"air +6 @ 12000", pToneAir, pToneAirFreq, SvfCoeffs::Bell, 0.9, 12000, 6},
    };
    for (const Case& c : cases) {
        PresetValues v = allOff();
        v[pToneBands] = 10; // every point in use
        v[c.gain] = c.db;
        v[c.freq] = c.hz;
        double worst = 0.0;
        for (double f : {30.0, c.hz / 2, c.hz, 2 * c.hz, 1000.0, 15000.0}) {
            if (f >= 20000.0) continue;
            const double w = std::tan(kPiD * f / fs) / std::tan(kPiD * c.hz / fs);
            worst = std::max(worst, std::fabs(gainAt(v, f) - protoDb(c.mode, w, c.db, c.q)));
        }
        std::printf("   %-20s largest difference %.4f dB\n", c.name, worst);
        CHECK(worst < 0.02);
    }
    // the loudness contour at 100 %: +9 dB shelf at 100 Hz, +4 dB shelf at 10 kHz
    PresetValues v = allOff();
    v[pLoudness] = 100;
    const double g30 = gainAt(v, 30), g1k = gainAt(v, 1000), g16k = gainAt(v, 16000);
    std::printf("   loudness 100 %%: %+.2f dB at 30 Hz, %+.2f at 1 kHz, %+.2f at 16 kHz\n", g30, g1k, g16k);
    CHECK_RANGE(g30, 7.5, 9.0);
    CHECK_NEAR(g1k, 0.0, 0.3);
    CHECK_RANGE(g16k, 3.0, 4.1);
}

void neutralAgain() {
    std::printf("-- every colour on, then neutral: after the glide the output is the input, bit for bit\n");
    Buffer l = sig::beatMusic(fs, 2.0, 124, 21), r = sig::beatMusic(fs, 2.0, 124, 22);
    for (float& x : l) x *= 0.3f;
    for (float& x : r) x *= 0.3f;
    PresetValues on = allOff(), off = allOff();
    on[pToneBass] = 6;
    on[pToneLowMid] = -4;
    on[pTonePresence] = 3;
    on[pToneTreble] = 3;
    on[pSubAmount] = 50;
    on[pLoudness] = 50;
    on[pAutoAmount] = 100;
    DeckProcessor d;
    d.prepare(fs);
    DeckControl ctl;
    d.publish(makeDeckConfig(on, ctl, fs));
    d.process(nullptr, nullptr, 0);
    const int lat = d.latency();
    Buffer ol = l, orr = r;
    bool switched = false;
    for (size_t pos = 0; pos < l.size(); pos += 256) {
        if (!switched && pos >= frames(1.0)) {
            d.publish(makeDeckConfig(off, ctl, fs));
            switched = true;
        }
        const int n = static_cast<int>(std::min<size_t>(256, l.size() - pos));
        d.process(ol.data() + pos, orr.data() + pos, n);
    }
    size_t bad = 0;
    double worst = 0;
    for (size_t i = frames(1.5); i < l.size(); ++i) {
        if (std::memcmp(&ol[i], &l[i - static_cast<size_t>(lat)], 4) != 0 ||
            std::memcmp(&orr[i], &r[i - static_cast<size_t>(lat)], 4) != 0)
            ++bad;
        worst = std::max(worst, std::fabs(static_cast<double>(ol[i]) - l[i - static_cast<size_t>(lat)]));
    }
    std::printf("   %zu frames differ from 0.5 s after the change (largest difference %.3g)\n", bad, worst);
    CHECK(bad == 0);
}

// Pink-ish noise: `bassDb` lifts or cuts everything under 150 Hz.
Buffer music(double seconds, double bassDb, uint64_t seed) {
    Buffer x = sig::pinkNoise(fs, seconds, 0.1, seed);
    Biquad lo;
    lo.c = design::lowPass(fs, 150);
    const double g = std::pow(10.0, bassDb / 20.0) - 1.0;
    for (float& s : x) s = static_cast<float>(s + g * lo.process(s));
    return x;
}

void autoTone() {
    std::printf("-- auto tone: a song with 12 dB less bass gets the correction, limited and held\n");
    const double ctrlRate = fs / kControlBlock;
    PresetValues v = allOff();
    v[pAutoAmount] = 100;
    v[pAutoMax] = 6;
    v[pAutoTime] = 10;
    const ColourConfig c = makeColourConfig(v, fs, ctrlRate);
    for (double bassDb : {-12.0, -4.0, 0.0, 6.0}) {
        const Buffer x = music(40.0, bassDb, 3);
        double bal[kToneBands];
        toneBalance(x.data(), x.size(), fs, bal);
        ColourProcessor p;
        p.prepare(fs);
        p.reset(c);
        double l = 0, r = 0;
        for (size_t i = 0; i < x.size(); ++i) {
            if (i % kControlBlock == 0) p.control(c, false, i < frames(6.0));
            p.measure(x[i]);
            l = r = x[i];
            p.process(c, l, r);
        }
        const double want = clampd(kToneReference[0] - bal[0], -6.0, 6.0);
        std::printf("   bass %+5.1f dB: balance %+.1f dB against the reference %+.1f -> correction %+.2f dB (expected %+.2f)\n",
                    bassDb, bal[0], kToneReference[0], p.correctionDb(0), want);
        CHECK_NEAR(p.correctionDb(0), want, 0.5);
        // hold: 5 s of quiet music with no bass at all, marked as held, leave the correction alone
        const double before = p.correctionDb(0);
        const Buffer thin = music(5.0, -40.0, 4);
        for (size_t i = 0; i < thin.size(); ++i) {
            if (i % kControlBlock == 0) p.control(c, true, false);
            p.measure(thin[i]);
            l = r = thin[i];
            p.process(c, l, r);
        }
        CHECK_NEAR(p.correctionDb(0), before, 1e-9);
    }
}

double goertzelDb(const Buffer& x, size_t from, size_t n, double f) {
    const double w = 2.0 * kPiD * f / fs, k = 2.0 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = from; i < from + n; ++i) {
        const double s = x[i] + k * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    const double re = s1 - s2 * std::cos(w), im = s2 * std::sin(w);
    const double amp = 2.0 * std::sqrt(re * re + im * im) / static_cast<double>(n);
    return 20.0 * std::log10(amp + 1e-12);
}

void subBass() {
    std::printf("-- sub bass: an octave under a 60 Hz bass, nothing on silence\n");
    for (double amount : {0.0, 50.0, 100.0}) {
        PresetValues v = allOff();
        v[pSubAmount] = amount;
        v[pSubFreq] = 80;
        const Buffer l = sig::sine(fs, 60, -12, 2.0), r = l;
        const Stereo o = tdeck::run(fs, v, l, r);
        const double f60 = goertzelDb(o.l, frames(1.0), frames(0.5), 60), f30 = goertzelDb(o.l, frames(1.0), frames(0.5), 30);
        std::printf("   amount %3.0f %%: 60 Hz %.1f dB, 30 Hz %.1f dB\n", amount, f60, f30);
        if (amount == 0.0) CHECK(f30 < -100.0);
        if (amount == 100.0) CHECK_RANGE(f30 - f60, -9.0, 0.0);
        if (amount == 50.0) CHECK_RANGE(f30 - f60, -15.0, -4.0);
    }
    PresetValues v = allOff();
    v[pSubAmount] = 100;
    const Buffer z(frames(1.0), 0.0f);
    const Stereo o = tdeck::run(fs, v, z, z);
    double peak = 0;
    for (float s : o.l) peak = std::max(peak, static_cast<double>(std::fabs(s)));
    std::printf("   on silence: peak %.3g\n", peak);
    CHECK(peak == 0.0);
}

// The EQ's points in use follow the MB Compressor's band count: four always, the mid from 5 bands, the low from 6,
// the high at 7 (client, 2026-12-04). A point out of use keeps its values and is silent.
void pointsInUse() {
    std::printf("-- EQ points in use per MB Compressor band count\n");
    struct Point {
        int n;
        Param gain;
        double hz;
        int from;
    };
    const Point extra[] = {{1, pToneLow, 180, 6}, {4, pToneMid, 1000, 5}, {7, pToneHigh, 5000, 7}};
    for (int bands = 1; bands <= kMaxBands; ++bands) {
        PresetValues v = allOff();
        v[pDensBands] = bands;
        const int want = std::max(4, bands);
        int on = 0;
        for (int n = 0; n < kTonePoints; ++n) on += tonePointOn(v, n) ? 1 : 0;
        CHECK(tonePointCount(v) == want);
        CHECK(on == want);
        double heard[3] = {};
        for (int k = 0; k < 3; ++k) {
            const Point& p = extra[k];
            PresetValues one = v; // this point alone at +6 dB
            one[p.gain] = 6;
            heard[k] = gainAt(one, p.hz);
            CHECK(tonePointOn(v, p.n) == (bands >= p.from));
            // out of use: not a trace of it (the section is skipped); in use: its bell, +6 dB at its centre
            if (bands < p.from) CHECK(heard[k] == 0.0);
            else CHECK_NEAR(heard[k], 6.0, 0.05);
            CHECK_NEAR(colourCurveDb(one, nullptr, fs, p.hz), heard[k], 0.05); // the curve says the same
        }
        std::printf("   %d bands: %d points; alone at +6 dB: low %+5.2f dB, mid %+5.2f dB, high %+5.2f dB\n", bands,
                    tonePointCount(v), heard[0], heard[1], heard[2]);
    }
    // the four of every band count stay where they were: a shipped EQ sounds the same with 7 bands as with 4
    PresetValues four = allOff(), seven = allOff();
    for (PresetValues* x : {&four, &seven}) {
        (*x)[pToneBass] = 3;
        (*x)[pToneLowMid] = -1;
        (*x)[pTonePresence] = 2;
        (*x)[pToneTreble] = -1.5;
    }
    four[pDensBands] = 4;
    seven[pDensBands] = 7;
    for (double f : {40.0, 180.0, 1000.0, 5000.0, 12000.0}) CHECK_NEAR(gainAt(four, f), gainAt(seven, f), 1e-9);
}

// The EQ's own count (client, 2026-12-04: an EQ independent of the loudness preset, up to ten points): ToneBands 3
// ("MB") is the rule above, 4..10 a fixed count whatever the MB Compressor has. Ten fixed places low to high; body,
// upper-mid and air come in at 9, 10 and 8 points and never with the MB rule (at most 7).
void ownCount() {
    std::printf("-- the EQ's own point count\n");
    const int from[kTonePoints] = {4, 6, 4, 9, 5, 10, 4, 7, 4, 8};
    for (int n = 0; n < kTonePoints; ++n) CHECK(kTonePointFrom[n] == from[n]);
    for (int n = 1; n < kTonePoints; ++n) // low to high
        CHECK(paramInfo(kTonePointFreq[n]).def > paramInfo(kTonePointFreq[n - 1]).def);
    // the help (tooltips, ini comments) of a point that is not always in use names its counts - not the MB
    // Compressor's bands, which no longer decide it alone (phase 1 review: Low, Mid and High still did)
    for (int n = 0; n < kTonePoints; ++n) {
        if (kTonePointFrom[n] <= 4) continue;
        char want[48];
        if (kTonePointFrom[n] == kTonePoints) std::snprintf(want, sizeof want, "in use with %d points", kTonePoints);
        else if (kTonePointFrom[n] == kTonePoints - 1)
            std::snprintf(want, sizeof want, "in use with %d or %d points", kTonePointFrom[n], kTonePoints);
        else std::snprintf(want, sizeof want, "in use with %d to %d points", kTonePointFrom[n], kTonePoints);
        const char* help = paramInfo(kTonePointGain[n]).help;
        const bool names = std::strstr(help, want) != nullptr, old = std::strstr(help, "MB Compressor has") != nullptr;
        if (!names || old) std::printf("   %s: help does not say \"%s\"\n", paramInfo(kTonePointGain[n]).name, want);
        CHECK(names && !old);
    }
    struct Point {
        Param gain;
        double hz;
        int n;
    };
    const Point fresh[] = {{pToneBody, 600, 3}, {pToneUpperMid, 1800, 5}, {pToneAir, 12000, 9}};
    for (int count = kToneMbRule; count <= kTonePoints; ++count) {
        for (int bands : {1, 5, 7}) {
            PresetValues v = allOff();
            v[pDensBands] = bands;
            v[pToneBands] = count;
            const int want = count == kToneMbRule ? std::max(4, bands) : count;
            CHECK(tonePointCount(v) == want);
            int on = 0;
            for (int n = 0; n < kTonePoints; ++n) {
                on += tonePointOn(v, n) ? 1 : 0;
                CHECK(tonePointOn(v, n) == (kTonePointFrom[n] <= want));
            }
            CHECK(on == want);
            double heard[3] = {};
            for (int k = 0; k < 3; ++k) {
                PresetValues one = v; // this new point alone at +6 dB
                one[fresh[k].gain] = 6;
                heard[k] = gainAt(one, fresh[k].hz);
                if (tonePointOn(v, fresh[k].n)) CHECK_NEAR(heard[k], 6.0, 0.05);
                else CHECK(heard[k] == 0.0); // out of use: not a trace of it
                CHECK_NEAR(colourCurveDb(one, nullptr, fs, fresh[k].hz), heard[k], 0.05);
            }
            if (bands == 5)
                std::printf("   count %2d (MB Compressor 5 bands): %2d points; body %+5.2f, upper-mid %+5.2f, air "
                            "%+5.2f dB\n", count, want, heard[0], heard[1], heard[2]);
        }
    }
    // "MB" is the fixed count it stands for, bit for bit, with all ten points set (an EQ of before this version
    // has no ToneBands key: it reads as "MB" and sounds as it did)
    PresetValues all = allOff();
    double db = -5.0;
    for (int n = 0; n < kTonePoints; ++n, db += 1.1) all[kTonePointGain[n]] = db;
    const Buffer l = sig::pinkNoise(fs, 0.5, 0.1, 11), r = sig::pinkNoise(fs, 0.5, 0.1, 12);
    for (int bands = 1; bands <= kMaxBands; ++bands) {
        PresetValues mb = all, fixed = all;
        mb[pDensBands] = fixed[pDensBands] = bands;
        mb[pToneBands] = kToneMbRule;
        fixed[pToneBands] = std::max(4, bands);
        const Stereo a = tdeck::run(fs, mb, l, r), b = tdeck::run(fs, fixed, l, r);
        CHECK(a.l == b.l && a.r == b.r);
    }
    CHECK(paramInfo(pToneBands).def == kToneMbRule);
    // the sections of the ten points, and back
    const int section[kTonePoints] = {0, 6, 1, 9, 7, 10, 2, 8, 3, 11};
    for (int n = 0; n < kTonePoints; ++n) CHECK(toneSectionOf(n) == section[n] && tonePointOfSection(section[n]) == n);
    CHECK(toneSectionOf(kTonePoints) == -1 && toneSectionOf(-1) == -1);
    CHECK(tonePointOfSection(4) == -1 && tonePointOfSection(5) == -1); // the loudness contour's shelves
    CHECK(ColourConfig::kSections == 12);
}

// The spectrum window's EQ curve (colourCurveDb) against the processing itself: a colour with every tone section
// and the loudness contour, measured with steady sines.
void curve() {
    std::printf("-- colour curve (spectrum window) against the processing\n");
    PresetValues v = allOff();
    v[pToneBass] = 6;
    v[pToneBassFreq] = 120;
    v[pToneLowMid] = -4;
    v[pToneLowMidFreq] = 400;
    v[pTonePresence] = 3;
    v[pTonePresenceFreq] = 2500;
    v[pToneTreble] = -5;
    v[pToneTrebleFreq] = 9000;
    v[pToneLow] = 3;
    v[pToneLowFreq] = 200;
    v[pToneMid] = -2;
    v[pToneMidFreq] = 1200;
    v[pToneHigh] = 4;
    v[pToneHighFreq] = 5500;
    v[pDensBands] = 7;
    v[pLoudness] = 50;
    double worst = 0;
    for (double f : {40.0, 100.0, 250.0, 400.0, 1000.0, 2500.0, 6000.0, 12000.0, 18000.0}) {
        const double want = colourCurveDb(v, nullptr, fs, f), got = gainAt(v, f);
        std::printf("   %6.0f Hz: curve %+6.2f dB, processing %+6.2f dB\n", f, want, got);
        worst = std::max(worst, std::fabs(want - got));
    }
    CHECK(worst < 0.05);
    PresetValues flat = allOff();
    CHECK_NEAR(colourCurveDb(flat, nullptr, fs, 1000), 0.0, 1e-12);
    const double autoDb[4] = {3, 0, 0, 0}; // the auto tone's bass correction adds to the bass section
    flat[pToneBassFreq] = 100;
    CHECK_NEAR(colourCurveDb(flat, autoDb, fs, 20), 3.0, 0.1);
}

} // namespace
int main() {
    sections();
    neutralAgain();
    autoTone();
    subBass();
    pointsInUse();
    ownCount();
    curve();
    return test::finish("colour_test");
}
