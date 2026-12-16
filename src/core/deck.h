// SPDX-License-Identifier: GPL-3.0-or-later
// One deck's processing chain (docs/design.md section 2):
// leveller gain + input gain -> noise reduction -> colour (sub bass, tone, loudness) -> compressor -> density (1-7 bands) -> bass
// enhancer -> exciter -> de-esser -> stereo width -> [leveller detector] -> soft clipper -> look-ahead true-peak
// limiter -> output gain -> clip guard -> [volume].
#pragma once

#include "colour.h"
#include "dsp.h"
#include "limiter.h"
#include "loudness.h"
#include "params.h"
#include "realtime.h"
#include "truepeak.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace ap {

enum Stage : int { sLeveller, sNoise, sCompressor, sDensity, sBass, sExciter, sDeEsser, sWidth, sClipper, sLimiter, kStageCount };

constexpr double kMaxLookMs = 5.0;
constexpr double kMaxInputVolume = 100.0; // largest input factor of setVolume (+40 dB)
constexpr double kVolumeGlideS = 0.020;   // setVolume's values glide with this one-pole
// The output gain with the deck's L / R volume faders glides with this one-pole (5 ms until 2026-11-17: the Windows
// volume keys move the faders a step per press, about 30 a second while held, and each step was heard as a step - the
// client: "it is jerky"; 40 ms makes the steps one smooth ramp and is still heard at once).
constexpr double kFaderGlideS = 0.040;
// For this long after setVolume's input factor was raised, the compressor, the MB compressor and the de-esser keep
// the gain they have, and the leveller's detectors leave the blocks out. The factor undoes a volume Windows applied
// to the deck's input, but it cannot move at the very moment the music with the new volume arrives: that music is
// still on its way (Windows' mixer, the virtual cable, the input's buffers - 30-60 ms with WASAPI), so for that long
// the chain gets the old level with the new factor - 12 dB too much after a jump from 100 % to 25 %. The stages that
// follow the level in milliseconds took that for music and needed their release times to let go of it again.
// Measured (deck_test, Loud, the factor 40 ms before the music): the output sagged 4.9 dB after the jump and took
// 0.45 s to come back; with the hold 0.9 dB. Only when the factor rises: the other way round (25 % to 100 %) the
// chain gets too little for those 40 ms, which did nothing (0.08 dB) - and while the stages hold they do not follow
// the music either (0.3 dB), so not longer than needed and not without a reason.
constexpr double kVolumeHoldS = 0.100;
constexpr double kFadeOutMs = 10.0;       // startFadeOut: raised-cosine fade to silence before a stream stops
constexpr int kControlBlock = 16;      // frames per control-rate update
static_assert(kControlBlock == kColourBlock, "the colour stage ramps its coefficients over one control block");
// Limiter's true-peak detector. Measured on full-band noise bursts (limiter_test --sweep): 8x with 32 taps per
// phase let the true peak 1.07 dB over the ceiling, 64 taps 0.27-0.34 dB, 96 taps 0.08-0.09 dB (Kaiser beta 5).
constexpr int kTpFactorLimiter = 8;
constexpr int kTpTapsLimiter = 96;     // taps per phase -> 48 frames of detector delay
constexpr double kTpBetaLimiter = 5.0;
// The shortest look-ahead above 0: the detector's delay (taps / 2 frames) plus a limiter window of kMinTpWindow frames.
// A shorter one let the limiter fall back to the sample peak without a word - true peaks up to 3 dB over the ceiling
// (outside review, 2026-10-26; client: "do it") - and a window of one frame lost the smoothing (+0.18 dB on noise).
// 19 frames - the window of the default 1.5 ms at 44.1 kHz: 66 frames, 1.50 ms at 44.1 kHz, 1.38 ms at 48 kHz. A
// window of 16 let full-band noise bursts 0.10-0.11 dB over the ceiling, past the 0.1 dB margin (limiter_test).
constexpr int kMinTpWindow = 19;
constexpr int kMinLookFrames = kTpTapsLimiter / 2 + kMinTpWindow - 1;
// The look-ahead choices of the Setup window, the plug-in's window and the plug-in's list parameter, ms: 0 (sample
// peak, no delay), 1.5, 2, 3, 5 - this one list for all of them.
constexpr double kLookChoicesMs[] = {0.0, 1.5, 2.0, 3.0, 5.0};
constexpr int kLookChoiceCount = static_cast<int>(sizeof kLookChoicesMs / sizeof kLookChoicesMs[0]);
// `snapLook` takes any value to one of them - a value above 0 under 1.5 to 1.5 (the old 0.5 / 1.0, a host's
// automation of the plug-in's 0..5 ms parameter), else the nearest - so what a window shows is what runs.
inline double snapLook(double ms) {
    if (!(ms > 0.0)) return 0.0;
    double best = kLookChoicesMs[1];
    for (int i = 1; i < kLookChoiceCount; ++i)
        if (std::fabs(kLookChoicesMs[i] - ms) < std::fabs(best - ms)) best = kLookChoicesMs[i];
    return best;
}
// The look-ahead in frames for `lookMs` at `fs`: 0 stays 0 (sample-peak limiting, no delay - the user's choice);
// anything else is at least kMinLookFrames. One rule for the deck, the latency a plug-in reports and the status bar.
inline int lookFrames(double lookMs, double fs) {
    const double ms = lookMs >= 0.0 ? (lookMs <= kMaxLookMs ? lookMs : kMaxLookMs) : 0.0; // NaN: 0
    if (ms <= 0.0) return 0;
    const long f = std::lround(ms * fs / 1000.0);
    return static_cast<int>(f > kMinLookFrames ? f : kMinLookFrames);
}
constexpr int kTpFactorMeter = 4;      // output meter (EBU Tech 3341 tolerance)
constexpr int kTpTapsMeter = 32;

// Settings that are not part of a preset.
// The oversampling choices of the clipper and the exciter (client, 2026-10-27: the user's choice; dsp.h).
constexpr int kOversamplingDefault = 4;
inline int snapOversampling(int f) { return f >= 6 ? 8 : f >= 3 ? 4 : 2; }

struct DeckControl {
    double lookMs = 1.5;     // limiter look-ahead, the same for both decks
    int oversampling = kOversamplingDefault; // 2, 4 or 8: the soft clipper and the exciter's saturation
    bool mono = false;       // both channels (L + R) / 2 from the input on (client, 2026-10-29: a mono sound system)
    bool processing = true;  // false = bypass (input delayed by the look-ahead, bit-exact)
    bool freeze = false;     // leveller holds its gain
    // the deck's volume of each channel, dB, after the limiter and the preset's output gain - only down, so the
    // ceiling holds; kVolumeOffDb: silence (client, 2026-11-17: "an L and an R fader on the main page, with a link
    // check box", "from max to min - no audio"); the deck's own, not the preset's (client: "with the deck")
    double gainL = 0.0, gainR = 0.0;
};

// Everything the audio thread needs, computed on the GUI thread (no coefficient design on the audio thread except
// the de-esser's shelf). Trivially copyable: delivered by sequence lock.
struct DeckConfig {
    double fs = 48000.0;
    int look = 0;
    int oversampling = kOversamplingDefault;
    bool mono = false;
    bool processing = true, freeze = false;
    bool on[kStageCount] = {};
    double inputGain = 1.0, outputGainL = 1.0, outputGainR = 1.0; // the preset's output gain with the deck's L / R
    double volumeL = 1.0, volumeR = 1.0; // the deck's L / R Volume faders alone: the bypass's volume
    double switchStep = 0.0, gainSmooth = 0.0, faderSmooth = 0.0; // faderSmooth: the output gain's (kFaderGlideS)
    // leveller (control rate)
    double aim = -14.0, levRange = 12.0, levStep = 0.0, levFastStep = 0.0, levFastUpStep = 0.0, holdLufs = -24.0,
           catchStep = 0.0, quietWait = 3.0;
    bool levSilenceHold = false; // After silence "hold": the gain stays in a long silence
    double levSilenceDb = 12.0;  // ... else the gain it goes to (at most the range); "hold" is the preset default
    double levWindow = 0.0;      // the gain rests while it is within this many dB of what the 3 s level needs
    double aBase = 0.0, aBaseFast = 0.0; // the chain's usual gain (chainBase_): 10 s, and 1 s while it is new
    double levDetMax = 1e30; // the most power one control block may add to the leveller detector
    double aFast = 0.0, aMid = 0.0, aSlow = 0.0;
    // noise reduction (control rate): 1 or 4 bands, LR4 splits with phase-aligning all-passes (flat sum)
    int noiseBands = 4;
    BiquadCoeffs noiseLp[kNoiseSplits], noiseHp[kNoiseSplits], noiseAp[kNoiseSplits];
    double noiseThr = -59.0, noiseDepth = 12.0, noiseSlope = 1.0, noiseAtt = 0.0, noiseRel = 0.0, noiseHold = 0.05;
    double noiseDet[kNoiseBands] = {}; // each band's detector fall (one-pole per control block)
    // compressor (per sample)
    BiquadCoeffs compHpf;
    bool compHpfOn = true;
    double compThr = -12.0, compRatio = 2.0, compKnee = 6.0, compAtt = 0.0, compRel = 0.0, compDet = 0.0, compMakeup = 0.0;
    // density (control rate)
    int bands = 5;
    BiquadCoeffs densLp[kMaxSplits], densHp[kMaxSplits], densAp[kMaxSplits];
    double densRatio = 2.0, densDown = 3.0, densLift = 6.0, densMaxLift = 6.0, densAtt = 0.0, densRel = 0.0;
    double densLevel = 0.0, densRef = 0.0, densRefFast = 0.0, densGainSmooth = 0.0;
    double densBandGain[kMaxBands] = {1, 1, 1, 1, 1, 1, 1};
    // bass enhancer
    BiquadCoeffs bassLp4, bassHp, bassLp;
    double bassGain = 0.0;
    // exciter
    BiquadCoeffs excHp;
    double excGain = 0.0;
    // de-esser
    BiquadCoeffs dessHp;
    double dessFreq = 5500.0, dessThr = -24.0, dessMax = 6.0, dessDet = 0.0, dessAtt = 0.0, dessRel = 0.0;
    // stereo width
    BiquadCoeffs widthLp, widthHp, widthAp;
    double width = 1.0, bassWidth = 1.0;
    // colour: tone, auto tone, sub bass, loudness (colour.h)
    ColourConfig colour;
    // soft clipper
    double clipDrive = 1.0, clipCeiling = 1.0;
    double clipBend = 1.0; // the clipper's curve against its ceiling: 1, or under it with the limiter off (deck.cpp)
    // limiter
    double limCeiling = 1.0, limRelease = 0.0;
};

DeckConfig makeDeckConfig(const PresetValues& values, const DeckControl& control, double fs);

// The soft-knee static curve of the compressor (Giannoulis, Massberg & Reiss 2012), in dB.
double compressorCurveDb(double x, double threshold, double ratio, double knee);
// The noise reduction's rule: how far (dB, >= 0) a band `under` dB under its threshold is turned down - `slope`
// (ratio - 1) dB per dB with a 6 dB soft knee, at most `depth`. The deck and the Noise tab's graphs use it.
double noiseReductionDb(double under, double slope, double depth);
// Soft clipper curve, input scaled to the ceiling (1 = ceiling): straight to 0.5, then tanh towards 1.
double softClip(double u);

// 10 ms of measurements from the audio thread (handbook 5.3).
// The points of the chain whose level the analysis window's signal-chain bars compare (client, 2026-10-25: "for
// every step a bar: does it do anything?"): the input (after the input volume), then after each step, in chain order.
enum ChainTap : int {
    ctInput,
    ctLeveller, // leveller gain and input gain
    ctNoise,
    ctColour,
    ctCompressor,
    ctDensity,
    ctBass,
    ctExciter,
    ctDeEsser,
    ctWidth,
    ctClipper,
    ctLimiter,  // delayed by the look-ahead against the points before it
    ctOutput,   // after the output gain and the bypass (what leaves the deck, before the volume of setVolume)
    kChainTaps
};
constexpr int kChainColourBit = kStageCount; // MeterRecord::active: the colour has something to do

struct MeterRecord {
    uint32_t frames = 0;
    float chain[kChainTaps] = {};      // sums of L^2 + R^2 (not weighted) at each ChainTap
    uint16_t active = 0;               // bit s: stage s runs (Stage); kChainColourBit: the colour
    float energyIn = 0, energyOut = 0; // sums of K-weighted L^2 + R^2 over the frames
    float peakIn[2] = {0, 0};          // sample peak of the input
    float tpOut[2] = {0, 0};           // true peak of the output
    float levellerDb = 0;              // leveller gain
    float compressorDb = 0;            // largest compressor reduction (dB, >= 0)
    float compressorIn = -120;         // compressor detector level at the record's end (same scale as compThr)
    float noiseDb[kNoiseBands] = {};   // largest noise reduction per band (band 0 only when wide-band)
    float noiseIn[kNoiseBands] = {-120, -120, -120, -120}; // each band's detector level at the record's end (the
                                                           // scale of the noise threshold; -120: not running)
    float densityDb[kMaxBands] = {};   // density band gains (dynamic part)
    float autoToneDb[kTonePoints] = {};   // the auto tone's corrections now, per EQ point (0 bass .. 9 air; 0 out of use)
    float autoToneWant[kTonePoints] = {}; // the same at 100 % and no maximum: the reference - the song's balance
    float deEsserDb = 0;               // largest de-esser reduction
    float deEsserIn = -120;            // de-esser detector level at the record's end (the scale of its threshold;
                                       // -120: not running)
    float clipperDb = 0;               // largest clipper reduction
    float limiterDb = 0;               // largest limiter reduction
    uint8_t bands = 1;
    uint8_t flags = 0;                 // MeterFlag bits
};
enum MeterFlag : uint8_t { mfQuiet = 1, mfFrozen = 2, mfWarm = 4, mfBypassed = 8, mfReconfiguring = 16 };

using MeterRing = SpscRing<MeterRecord, 512>;

// Every frame's input and output, for the GUI's spectrum and stereo graphs (analysis.h). 0.34 s at 48 kHz: the GUI
// drains it 20 times a second.
struct TapFrame {
    float inL, inR, outL, outR;
};
using TapRing = SpscRing<TapFrame, 16384>;

class DeckProcessor {
public:
    DeckProcessor();
    ~DeckProcessor();
    DeckProcessor(const DeckProcessor&) = delete;
    DeckProcessor& operator=(const DeckProcessor&) = delete;
    // Sets the sample rate and allocates everything. Not real-time safe; call before processing starts.
    void prepare(double fs);
    // After prepare(), before the first audio: the first 5 ms of output fade in (a live stream that starts in the
    // middle of the music; AudioEngine::prepare). Offline renders and tests start bit-exact without it.
    void startFadeIn() {
        fadeInStart_ = true;
        lookState_ = 3;
        lookFade_ = 0.0;
    }
    // GUI thread, before a live stream stops: the output fades out over kFadeOutMs and stays silent (until the next
    // prepare()); fadedOut() turns true when it is silent, so the stream can stop without a step - a click (client,
    // 2026-10-25). processedFrames() tells whether the deck runs at all (a deck without devices never fades).
    void startFadeOut() { fadeOutReq_.store(true, std::memory_order_release); }
    bool fadedOut() const { return fadedOut_.load(std::memory_order_acquire); }
    uint64_t processedFrames() const { return processed_.load(std::memory_order_relaxed); }
    double sampleRate() const { return fs_; }
    int maxLook() const { return maxLook_; }

    // GUI thread: publish a new configuration (from makeDeckConfig).
    void publish(const DeckConfig& config) { slot_.publish(config); }
    // GUI thread: a volume after the whole chain (0..1, e.g. Windows' volume; meters and taps measure before it, the
    // ceiling holds) and a factor on the input (0..kMaxInputVolume: undoes a volume Windows already applied to the
    // deck's input, so the processing sees the music's own level). Both glide (kVolumeGlideS); 1 and 1 change nothing,
    // bit for bit. Set before prepare(), they apply from the first sample.
    // inputMuted: the deck's input is silent because its source is muted (Windows' mute, or its volume at 0, on the
    // cable the deck reads) - not because the music stopped. While it is, and kVolumeHoldS after it, the deck's
    // detectors and gain stages stay as they are: the silence is no pause and no stopped deck (after 2 s the leveller
    // went to After silence, +12 dB where it was set to the top, and the music came back that much too loud for its
    // first second - client, 2026-11-12; its default holds since 2026-12-16, which takes that jump away but not the
    // rest), the compressors do not let go, the auto tone does not learn from it.
    void setVolume(double output, double input = 1.0, bool inputMuted = false) {
        volOut_.store(output, std::memory_order_relaxed);
        volIn_.store(input, std::memory_order_relaxed);
        volMuted_.store(inputMuted, std::memory_order_relaxed);
    }

    // Audio thread: processes `frames` stereo frames in place. No allocation, no lock, no I/O.
    void process(float* left, float* right, int frames);

    // Current latency in frames (the look-ahead in use).
    int latency() const { return curLook_; }
    MeterRing& meters() { return *meters_; }
    TapRing& taps() { return *taps_; }
    // Number of times a non-finite state was found and the chain reset.
    int resets() const { return resets_; }

private:
    struct DensityBank;
    struct NoiseBank;
    void applyConfig(const DeckConfig& c);
    void resetStates();
    void resetStage(int s);
    void controlUpdate();
    bool statesFinite() const;
    void configureBank(DensityBank& b, const DeckConfig& c);
    void startBankFade(const DeckConfig& c);
    void startNoiseFade(const DeckConfig& c);

    double fs_ = 48000.0;
    int maxLook_ = 0;
    SeqLockSlot<DeckConfig> slot_;
    DeckConfig cfg_;
    bool haveConfig_ = false;
    bool fresh_ = true; // no audio processed since prepare()
    bool fadeInStart_ = false; // startFadeIn(): the first configuration keeps the fade-in

    // switches
    double mix_[kStageCount] = {};
    bool running_[kStageCount] = {};
    double masterMix_ = 1.0;
    double monoMix_ = 0.0; // 0 stereo .. 1 mono (DeckControl::mono), a 20 ms ramp
    bool settled_ = false; // no switch ramp, gain smoothing or retune running: the switch loop is skipped
    double inGain_ = 1.0, outGainL_ = 1.0, outGainR_ = 1.0;
    double volL_ = 1.0, volR_ = 1.0; // the faders on the dry path (DeckConfig::volumeL / R), glided as outGain

    // look-ahead reconfiguration (handbook 9.4)
    int curLook_ = 0, wantLook_ = 0, lookState_ = 0, refill_ = 0;
    double lookFade_ = 1.0;
    std::vector<float> dryL_, dryR_;
    int dryPos_ = 0;

    // meters / detectors on the input and after the width stage
    StereoKWeighting kIn_, kPost_, kOut_;
    TruePeakDetector tpOutL_, tpOutR_;
    double blockIn_ = 0.0, blockPost_ = 0.0;

    // control state
    int ctrlPos_ = 0;
    double fastIn_ = 0.0, midIn_ = 0.0; // incoming K-weighted power, 0.4 s and 1.5 s
    double postFast_ = 0.0, postMid_ = 0.0, postSlow_ = 0.0; // the leveller detector: 0.4 s, 1.5 s, 3 s
    double postGated_ = 0.0; // 0.4 s, blocks far under the 1.5 s level left out: the trend (falling, steady)
    // the same three levels at the leveller's own output (the K-weighted input with the input gain, the leveller's
    // gain left out as in the detector): what the compressor and the MB compressor have not touched yet
    double preFast_ = 0.0, preMid_ = 0.0, preSlow_ = 0.0;
    // the chain's usual gain between those two points (dB, K-weighted, 3 s) while the leveller is on its aim, and
    // the seconds it has been learned since the last configuration: fast down judges a loud entry with it
    double chainBase_ = 0.0, baseTime_ = 0.0;
    bool levRest_ = false; // the gain rests inside the window (DeckConfig::levWindow)
    double restWait_ = 0.0; // seconds before it may rest again after a fast move or a catch-up
    double quietTime_ = 1e9, silenceTime_ = 1e9, musicTime_ = 0.0;
    double stillTime_ = 0.0; // seconds every control block has been under -60 LUFS (real silence: the start at the top)
    bool quiet_ = true, longSilence_ = true, catchPending_ = false, catching_ = false;
    bool pauseSeen_ = true; // the quiet time so far held at least 1 s of silence (a pause: warm start after it)
    bool fastDown_ = false; // the leveller comes down at the fast speed until it reaches the wanted gain
    bool fastUp_ = false;   // ... or goes up at the fast-up speed (clearly too soft, not falling)
    bool fell_ = false;     // the level fell (or a quiet section was released): the 3 s level restarts after it
    bool afterSilence_ = false; // a long silence set the gain: the next song's catch-up needs no warm start (only down in it)
    double quietSteady_ = 0.0; // seconds the music has stayed under the hold level, steady (a quiet section)
    static constexpr int kLevHist = 24;
    double midHist_[kLevHist] = {}; // the gated level (LUFS) every 0.25 s for the last 6 s
    double fallTime_ = 0.0;         // seconds a detected fall still counts
    int histIdx_ = 0, histBlocks_ = 0;
    double catchTime_ = 0.0; // seconds since the catch-up started
    double riseHist_[4] = {kFloorDb, kFloorDb, kFloorDb, kFloorDb}; // 0.4 s level (LUFS) every 0.25 s
    int riseIdx_ = 0, riseBlocks_ = 0;
    double levGainDb_ = 0.0, levGainLin_ = 1.0;

    // noise reduction: two banks for click-free changes of the band count or the splits (as density)
    std::unique_ptr<NoiseBank> noise_[2];
    int noiseActive_ = 0;
    bool noiseFading_ = false, noisePending_ = false;
    double noiseXf_ = 0.0; // -1..0: the new bank warms up unheard; 0..1: crossfade

    // compressor
    StereoBiquad compHpf_;
    // make-up smoothed: the automatic make-up moves with threshold, ratio and knee
    double compDet_ = 0.0, compRed_ = 0.0, compMakeupS_ = 0.0;

    // density: two banks for click-free band-count changes
    std::unique_ptr<DensityBank> banks_[2];
    int activeBank_ = 0;
    bool bankFading_ = false;  // crossfading from the active bank to the other one
    double bankXf_ = 0.0;     // -1..0: the new bank warms up unheard; 0..1: crossfade
    bool bankPending_ = false; // another band-count change waits for the running crossfade

    // bass enhancer
    Biquad2 bassLp4_;
    Biquad bassHp_, bassLp_;
    double bassGainS_ = 0.0;
    bool bassRetune_ = false; // new frequency: the stage fades out, takes the new filters, fades back in
    // exciter
    StereoBiquad2 excHp_, excHp2_;
    StereoOversampler excOs_, clipOs_; // the exciter's saturation and the soft clipper run at 2x, 4x or 8x the rate
    // a new oversampling factor: the clipper and the exciter fade out, take it with clean filters, fade back in (as the
    // bass stage does for a new frequency): the factors' filters delay the signal differently, a switch would click
    bool osRetune_ = false;
    // de-esser
    StereoBiquad2 dessHp_;
    StereoBiquad dessShelf_;
    double dessDet_ = 0.0, dessRed_ = 0.0;
    bool dessEngaged_ = false;
    // stereo width: a split change runs in the spare filter set and crossfades (20 ms), like the density banks
    struct WidthFilters {
        Biquad2 lp, hp;
        Biquad ap;
        BiquadCoeffs split; // the low-pass it was set with
        void set(const DeckConfig& c) {
            lp.set(c.widthLp);
            hp.set(c.widthHp);
            ap.c = c.widthAp;
            split = c.widthLp;
        }
        void reset() {
            lp.reset();
            hp.reset();
            ap.reset();
        }
        bool finite() const { return lp.finite() && hp.finite() && ap.finite(); }
    };
    void startWidthFade();
    WidthFilters width_[2];
    int widthActive_ = 0;
    bool widthFading_ = false, widthPending_ = false;
    double widthXf_ = 0.0, widthS_ = 1.0, bassWidthS_ = 1.0; // crossfade (as bankXf_), smoothed widths
    // colour (tone, auto tone, sub bass, loudness), right after the leveller and input gain
    ColourProcessor colour_;
    // soft clipper
    double clipDriveS_ = 1.0;
    double clipBendS_ = 1.0; // the curve's ceiling against the configured one (smoothed): 1, or under it with the
                             // limiter off (kClipOwnHeadroomDb)
    // limiter
    Limiter limiter_;
    // volume after the chain and factor on the input (setVolume), smoothed
    std::atomic<double> volOut_{1.0}, volIn_{1.0};
    std::atomic<bool> volMuted_{false}; // setVolume's inputMuted
    // fade-out before a stop (startFadeOut): request and result shared with the GUI, the position the audio thread's
    std::atomic<bool> fadeOutReq_{false}, fadedOut_{false};
    std::atomic<uint64_t> processed_{0};
    bool fadingOut_ = false;
    double fadeOutPos_ = 0.0; // 0..1 through the fade; 1 = silent
    double volOutS_ = 1.0, volInS_ = 1.0, volGlide_ = 0.0;
    int volHold_ = 0; // frames the fast gain stages still keep their gain (kVolumeHoldS)
    double volInAsked_ = 1.0; // the input factor last asked for: a higher one starts the hold

    // meter record being filled
    MeterRecord rec_;
    unsigned recordFrames_ = 480;
    double recIn_ = 0.0, recOut_ = 0.0, recClipRatio_ = 1.0;
    double recChain_[kChainTaps] = {}; // MeterRecord::chain, summed in double
    DeckConfig incoming_;
    std::unique_ptr<MeterRing> meters_;
    std::unique_ptr<TapRing> taps_;
    int resets_ = 0;
};

} // namespace ap
