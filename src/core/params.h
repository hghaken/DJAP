// SPDX-License-Identifier: GPL-3.0-or-later
// The user-visible parameters of one deck's chain, their metadata, and the shipped presets.
#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace ap {

enum Param : int {
    // general
    pTarget,
    pInputGain,
    pOutputGain,
    // leveller
    pLevOn,
    pLevRange,
    pLevSpeed,
    pLevAttack,    // s per 10 dB down while clearly too loud (was "Fast down", dB/s)
    pLevRelease,   // s per 10 dB up while clearly too soft, and after a pause (was a fixed fast-up and "Catch up")
    pLevHold,
    pLevQuietWait, // s a steady quiet section waits before it is levelled
    pLevSilence,   // dB the gain goes to after a long silence; negative = hold (written as -1)
    pLevWindow,    // dB around the target in which the gain rests (0 = it follows every move)
    // noise reduction: a downward expander in 1 or 4 bands (client, 2026-10-29)
    pNoiseOn,
    pNoiseBands,     // 1 or 4
    pNoiseThreshold, // LU re the working level
    pNoiseDepth,
    pNoiseRatio,     // 1:x under the threshold
    pNoiseAttack,
    pNoiseHold,
    pNoiseRelease,
    pNoiseSplit1,
    pNoiseSplit2,
    pNoiseSplit3,
    // compressor
    pCompOn,
    pCompThreshold,
    pCompRatio,
    pCompKnee,
    pCompAttack,
    pCompRelease,
    pCompSideHpf,
    pCompMakeup, // dB; negative = automatic
    // density
    pDensOn,
    pDensBands,
    pDensAmount,
    pDensDownAbove,
    pDensLiftBelow,
    pDensMaxLift,
    pDensAttack,
    pDensRelease,
    pDensSplit1,
    pDensSplit2,
    pDensSplit3,
    pDensSplit4,
    pDensSplit5,
    pDensSplit6,
    pDensGain1,
    pDensGain2,
    pDensGain3,
    pDensGain4,
    pDensGain5,
    pDensGain6,
    pDensGain7,
    // bass enhancer
    pBassOn,
    pBassFreq,
    pBassAmount,
    // exciter
    pExcOn,
    pExcFreq,
    pExcAmount,
    // de-esser
    pDessOn,
    pDessFreq,
    pDessThreshold,
    pDessMax,
    // stereo width
    pWidthOn,
    pWidth,
    pBassWidth,
    pWidthSplit,
    // soft clipper
    pClipOn,
    pClipDrive,
    // limiter
    pLimOn,
    pLimCeiling,
    pLimRelease,
    // ---- colour (a colour preset, chosen per deck apart from the preset above; docs/design.md 3.3) ----
    pToneBass,          // tone EQ: low shelf, low-mid bell, presence bell, high shelf
    pToneBassFreq,
    pToneLowMid,
    pToneLowMidFreq,
    pTonePresence,
    pTonePresenceFreq,
    pToneTreble,
    pToneTrebleFreq,
    pToneLow,           // three more bells, in use with 6 / 5 / 7 points (tonePointOn)
    pToneLowFreq,
    pToneMid,
    pToneMidFreq,
    pToneHigh,
    pToneHighFreq,
    pToneBands,         // the EQ's point count: kToneMbRule = as the MB Compressor's bands, or 4..10
    pToneAir,           // three more bells, in use with 8 / 9 / 10 points
    pToneAirFreq,
    pToneBody,
    pToneBodyFreq,
    pToneUpperMid,
    pToneUpperMidFreq,
    pAutoAmount,        // auto tone: the balance per band pulled towards the reference
    pAutoMax,
    pAutoTime,
    pSubAmount,         // sub bass: an octave under the bass
    pSubFreq,
    pLoudness,          // loudness contour for quiet listening
    kParamCount
};
constexpr int kFirstColourParam = pToneBass;
inline bool isColourParam(int p) { return p >= kFirstColourParam; }

constexpr int kMaxBands = 7;
constexpr int kMaxSplits = kMaxBands - 1;
constexpr int kNoiseBands = 4; // the noise reduction's bands when it is not wide-band
constexpr int kNoiseSplits = kNoiseBands - 1;

struct ParamInfo {
    const char* key;   // ini key
    const char* stage; // stage name shown in the GUI
    const char* name;  // parameter name shown in the GUI
    const char* unit;  // "" for counts and switches
    double min, max, def;
    double step;       // GUI step
    int decimals;
    bool isSwitch;
    const char* help;  // one line: what it does
};

const ParamInfo& paramInfo(int p);

// The deck's volume faders (DeckControl::gainL / gainR; client, 2026-11-17: "volume must go from max to min - no
// audio"): 0 dB at the top down to kVolumeMinDb, then off - silence - at the bottom (kVolumeOffDb and below). Values
// are kept in steps of 0.5 dB down to -20 dB, 1 dB down to -40, 2 dB below.
constexpr double kVolumeOffDb = -100.0, kVolumeMinDb = -60.0;
inline double volumeStep(double db) { return db >= -20.0 ? 0.5 : db >= -40.0 ? 1.0 : 2.0; }
inline bool volumeOff(double db) { return db <= kVolumeOffDb; }
double clampVolume(double db);  // NaN or above 0: 0; under kVolumeMinDb: off; else in its step
double volumeFactor(double db); // the factor of a volume: 0 when off
double volumeUp(double db);     // one step up (the mouse wheel): off -> kVolumeMinDb -> ... -> 0
double volumeDown(double db);   // one step down: ... -> kVolumeMinDb -> off
// The faders' scale, as a mixer's: fine near the top, where a volume is set, coarser below; the bottom 4 % of the
// travel is off. Position 1 = the top. One rule for the faders' drawing and drag (meterview.cpp) and for the Windows
// volume that moves them (MainWindow::updateVolume).
struct VolumeLawPoint {
    double pos, db;
};
inline constexpr VolumeLawPoint kVolumeLaw[] = {{1.0, 0.0},    {0.85, -5.0},  {0.70, -10.0}, {0.48, -20.0},
                                                {0.30, -30.0}, {0.18, -40.0}, {0.08, kVolumeMinDb}};
inline constexpr int kVolumeLawPoints = static_cast<int>(sizeof kVolumeLaw / sizeof kVolumeLaw[0]);
inline constexpr double kVolumeOffBelow = 0.04; // a position under it is off; up to the last law point: kVolumeMinDb
double volumePosition(double db);    // 0 (off) .. 1 (0 dB)
double volumeAtPosition(double pos); // the volume at a position, in its step (clampVolume)
// Fader k of `from` (0 L, 1 R) goes to db and the other one moves as far along its slot, each held at the ends - two
// faders under one hand (the Link box, and the Windows volume): a difference stays until one reaches an end.
void linkedVolumes(const double from[2], int k, double db, double out[2]);
// The Windows volume moves a deck's faders (client, 2026-11-17: "the Windows volume changes the DJAP volume fader"):
// the louder one goes to db, the other one as far (linkedVolumes); equal faders both go to db.
void masterVolume(double db, double& left, double& right);
// The Windows volume as the faders' value (MainWindow::updateVolume): its slider's position, 0..1 - what the volume keys
// change, 2 % a press - as the fader's position from the last law point (-60 dB) to the top, so that every press moves
// the caps as far and the steps are even on the faders' mixer scale; 0: off (client, 2026-11-17: "the volume knob on my
// keyboard jumps from -35 to off, and it is jerky - make it more even": on Windows' own dB scale 2 % was -34 dB, the
// next press silence, and a press near the top 0.2 dB).
double windowsVolume(double share);

// A parameter as positions 0 .. paramPositions(p) - the GUI's sliders and the plug-in's host steps: linear in the
// parameter's steps; a log scale for times and frequencies that span a factor of 8 or more (density splits 20 Hz -
// 16 kHz, releases: 300 positions); position 0 is "auto" for the compressor make-up and "off" for its side-chain
// high-pass.
int paramPositions(int p);
double paramValueAt(int p, int position); // rounded to the parameter's decimals, within its range
int paramPositionOf(int p, double value); // the nearest position
// A value as the windows name it: a word where it has one - the compressor make-up's -1 "auto", its side-chain
// high-pass's 0 "off", the leveller's after silence -1 "hold", the EQ's count kToneMbRule "MB" -, a switch "on" /
// "off", else the number with the parameter's decimals.
std::string paramValueText(int p, double value);
// The range as the windows name it: "auto, 0.0 .. 12.0", "MB, 4 .. 10", "on / off", "-12.0 .. 12.0".
std::string paramRangeText(int p);
// The number that stands for p's word ("auto": -1, "MB": kToneMbRule, ...); false when p has none. The settings file
// writes the number.
bool paramWordValue(int p, double& value);

using PresetValues = std::array<double, kParamCount>;

// Generic defaults (the Medium preset).
PresetValues defaultValues();

// Gentle, Light, Medium, Loud, Very Loud (a ladder of strength), then FM Station, DAB+ and Web Stream (the sound and
// the norms of a medium; docs/design.md 3.1)
constexpr int kShippedPresetCount = 8;
constexpr int kStrengthPresetCount = 5;
const char* shippedPresetName(int i);
// Index of a shipped preset by name, -1 if none.
int shippedPresetIndex(const std::string& name);
PresetValues shippedPresetValues(int i);

// Colour presets: the same value array, of which only the colour parameters count (the rest stays at the defaults).
constexpr int kShippedColourCount = 9;
const char* shippedColourName(int i);
int shippedColourIndex(const std::string& name);
PresetValues shippedColourValues(int i);
// `dynamics` with the colour parameters of `colour`: what a deck runs.
PresetValues withColour(const PresetValues& dynamics, const PresetValues& colour);

// Auto tone (docs/design.md 3.3): the measured bands' centres and the reference balance - each band's long-term
// level against the 1 kHz band (kToneAnchor), in dB. Ten bands: 0.1.458's five (60, 250, 1000, 3000, 10000 Hz, every
// second one) and one between each two and above them, so every EQ point in use reads its own correction
// (colour.h toneErrorAt).
constexpr int kToneBands = 10;
constexpr int kToneAnchor = 4; // the 1 kHz band
extern const double kToneBandHz[kToneBands];
extern const double kToneReference[kToneBands];

// Clamps every value to its range, rounds counts and switches, and enforces the split rules for the band count.
void normaliseValues(PresetValues& v);

// The versions before Attack / Release (2026-10-27) had "LevellerFastDown" in dB/s (0 = the preset's Speed): the
// Attack in seconds per 10 dB it stands for. Saved presets (Settings) and plug-in projects use this one rule.
double attackFromFastDown(double fastDownDbPerS, double speedDbPerS);
// Default split frequencies for a band count (1..7) into split slots 1..6.
void loadDefaultSplits(PresetValues& v, int bands);
// Moves the other splits when one split was changed, so splits keep rising and >= 1.25x apart.
void enforceSplits(PresetValues& v, int changedSplit);
// "Snap to bands" couples the EQ's tone points in use to the MB Compressor's band splits (client, 2026-12-04: "couple
// them, also when I change the number of bands in the MB Compressor - everything must be dynamic"): a point whose
// frequency is a used split's (within 0.5 %) moves with it. applyCoupled applies `changes` to a deck's values v - its
// loudness preset and EQ together - with the split rules (a new band count loads its default splits, a moved split
// keeps the others rising: enforceSplits) and, with `couple`, keeps each such pair together: a point moved takes its
// split along (and stops where the split rules stop the split); a split moved - by hand, pushed by a neighbour, or by
// a new band count (then the new split nearest to it) - takes its point along, within the point's range. Returns the
// parameters whose values changed. The one rule for every window that moves them, in the program and the plug-in.
// The EQ's ten points from low to high: bass shelf, low, low-mid, body, mid, upper-mid, presence, high, treble shelf,
// air. The EQ's count (ToneBands) says how many are in use, in a fixed order: four always, then the mid (5), the low
// (6), the high (7), the air (8), the body (9), the upper-mid (10). Its default, "MB" (kToneMbRule), takes the count
// from the loudness preset's MB Compressor: max(4, its bands), so 4..7 (client, 2026-12-04: "with 5, 6 or 7 bands in
// the loudness preset the EQ has as many bands; the EQ never has fewer than 4"; the same day, the EQ made
// independent with up to ten points - every EQ saved before has no ToneBands and stays "MB"). A point out of use keeps
// its values but is silent and hidden; it comes back with them when the count does. Only the MB Compressor's band
// count counts, the stage on or off.
inline constexpr int kTonePoints = 10;
inline constexpr int kToneMbRule = 3; // ToneBands: the count of the MB Compressor's rule
inline constexpr int kTonePointFreq[kTonePoints] = {pToneBassFreq,     pToneLowFreq,     pToneLowMidFreq,
                                                    pToneBodyFreq,     pToneMidFreq,     pToneUpperMidFreq,
                                                    pTonePresenceFreq, pToneHighFreq,    pToneTrebleFreq,
                                                    pToneAirFreq};
inline constexpr int kTonePointGain[kTonePoints] = {pToneBass,     pToneLow,  pToneLowMid, pToneBody,   pToneMid,
                                                    pToneUpperMid, pTonePresence, pToneHigh, pToneTreble, pToneAir};
inline constexpr int kTonePointFrom[kTonePoints] = {4, 6, 4, 9, 5, 10, 4, 7, 4, 8}; // the count that brings it in
int tonePointCount(const PresetValues& v);          // 4..10: ToneBands, or with "MB" max(4, the MB Compressor's bands)
// ToneBands after `steps` presses of the EQ window's - (-1) or + (+1), or turns of the mouse wheel over the count.
double toneBandsStepped(const PresetValues& v, int steps);
bool tonePointOn(const PresetValues& v, int point); // point 0..9 in use
std::vector<int> applyCoupled(PresetValues& v, const std::vector<std::pair<int, double>>& changes, bool couple);
// The same rule for the noise reduction's three splits (changedSplit 0..2).
void enforceNoiseSplits(PresetValues& v, int changedSplit);

// The level the leveller aims at before the clipper: target + input gain - clipper drive (when the clipper is on).
// Compressor and de-esser thresholds are relative to it; the clipper's drive brings the output back to the target.
double workingLevel(const PresetValues& v);

} // namespace ap
