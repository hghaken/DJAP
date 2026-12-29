# DJAP (DJ Audio Processor) - design v0.2

Status: **approved by the client** (2026-10-24), with the client's later decisions recorded where they apply (CPU budget,
Gentle's leveller range). v0.2: five shipped presets (Gentle .. Very Loud), density stage up to 7 bands with the
band count set per preset.

Names (client, 2026-10-26: "change the name Preset into Loudness", everywhere): the GUI, the plug-in and the manuals
call the dynamics preset the **loudness preset** (its list "Loudness", its window the loudness window) and the colour's
loudness contour **Contour**. This document keeps "preset" for the loudness preset. Ini sections and keys (`[Preset X]`,
`PresetA`, the colour key `Loudness`), the parameter keys (and so the plug-in's parameter ids) and DJAPCmd's options
(`--a <preset>`, `--presets`) stay as they were. The window called "Audio window" here is the **Setup window** in the
program (its right-click menu: Setup / Shutdown). Numbers such as "10.3" or "principle 9" in the Reason columns refer
to the sections of the `audio-processing` handbook (the design basis below, not part of this repository); the
technical manual cites the public sources.

DJAP is a standalone Windows audio processor for DJs: two independent stereo channels (deck A and deck B)
come in on an ASIO® interface (4 inputs), each runs its own dynamics chain, and goes out on 4 outputs. The same DSP
code renders WAV files offline (for tests and checks) and is kept free of Windows / GUI code; it also runs as the
plug-in for DJ software (section 10, since 2026-10-26). Licence GPL-3.0-or-later; the code was written for DJAP with
the AI assistant Claude (one adapted design routine: hiir's halfband designer, `THIRD_PARTY.md`). Design basis: the
`audio-processing` skill's handbook (sections 3-5, 9-12, 16, Appendix B) - the developer's own knowledge base, built
from public standards, papers and measurements, which rules out presets, values or layouts of commercial products -
and the standards / papers it cites (technical manual, chapter 21).

## 1. Requirements

| # | Requirement | Source |
|---|---|---|
| R1 | Deck A (in 1-2 -> out 1-2) and deck B (in 3-4 -> out 3-4), fully independent processing and profiles | client |
| R2 | Live via ASIO; offline WAV in -> WAV out with the same code | client |
| R3 | Low latency: only the limiter's look-ahead adds delay; no other look-ahead, no extra buffering (the minimum-phase filters' group delay at low frequencies is documented in the technical manual, 1.5) | client (hard) |
| R4 | Both decks always have the same latency (they are mixed after the processor) | handbook 10.11 |
| R5 | Win32 GUI + command line | client |
| R6 | DSP core host-independent (the plug-in format the client's DJ software loads, confirmed 2026-10-25; built 2026-10-26, section 10) | client |
| R7 | 44.1 / 48 / 88.2 / 96 kHz; coefficients computed for the actual rate | own |
| R8 | Real-time safe: no allocation, lock, I/O or exception on the audio thread; NaN contained; FTZ/DAZ restored | handbook 11 |
| R9 | Builds without warnings (MSVC /W4, C++17); unit tests with known answers | client |

## 2. Chain per deck

```
deck input (stereo, pre-fader preferred - see 7)
 -> leveller gain + input gain       slow loudness control; its detector sits after width (below)
 -> noise reduction (4 bands or 1)   downward expander, threshold relative to the target (client, 2026-10-29); off in
                                     every shipped preset; before the colour, so a treble boost does not lift the hiss
                                     into its detector
 -> colour (tone, auto tone,         the deck's colour preset (3.3): tone shelves / bells, the auto-tone correction,
    loudness, sub bass)              the loudness contour, the sub-bass generator; before the detector, so the
                                     leveller keeps the loudness on target and only the balance changes
 -> compressor                       wide-band, feed-forward, soft knee, threshold relative to the target
 -> density (1-7 bands up/down)      LR4 cascade with phase-aligning all-passes (flat sum); band count per preset
 -> bass enhancer -> exciter -> de-esser   optional, per preset (Gentle: none; Light: the de-esser; table 3.1)
 -> stereo width (M/S, bass in mono option)
 -> [leveller detector]              measures here: compressor and density work included (handbook 9.2, fault 7);
                                    the leveller's own gain is divided out per control block, so the 3 s average
                                    does not lag its own moves (closed through it, the 20 dB/s catch-up overshot to
                                    the +9 dB range end)
 -> soft clipper                     zero latency; 2x / 4x / 8x oversampling with IIR halfbands (user's choice)
 -> look-ahead true-peak limiter     the only delay (default 1.5 ms)
 -> output gain (only down)          x the deck's L / R Volume faders (followed, the Windows volume moves them: 8)
 -> clip guard                       non-finite -> 0, clamp [-1, 1]
 -> [Windows mute]                   only when followed (8): 0 or 1, glides 20 ms; meters measure before it
deck output
```

Stereo-linked gains everywhere; every stage switchable with a 20 ms ramp; master bypass = the input delayed by the
same look-ahead, bit-exact, at the deck's Volume faders (client, 2026-12-04: "in bypass the mouse wheel volume no
longer works" - the faders, and the Windows volume that moves them, act on the dry path too; at 0 dB still bit-exact). The chain runs on while bypassed (the 20 ms crossfade back needs it, and the leveller and
the compressors stay where the music needs them, so that switching back is seamless). The graphs show that unheard
processing grey (client, 2026-12-03: "with Bypass On I still see changes in the graphs - is that right?" - asked
whether to grey it: yes; 0.1.430 greyed the chain's steps, the compressor's curve and the gain history's bypassed
points; 2026-12-04: "in bypass everything grey"): while a deck is bypassed its whole analysis row, every graph tab of
the loudness and EQ windows and the spectrum window's graph are turned grey on the finished picture
(`theme::greyOut`: each pixel's luminance, 7/8); afterwards the analysis window's loudness and gain histories keep
the bypassed points grey (`DeckAnalysis::Point::bypassed`, from `mfBypassed`; `kUnheard`). The main window's meter
panel keeps its LED bars in colour (the deck's level, a clip, while playing); its stage rows and the Mono box are grey
while bypassed - the Volume faders and Link not: they apply in bypass too (2026-12-04).

**Changes while playing never click** (measured by `deck_test`, every parameter on a tone in the stage's own band):
gains, make-up (the automatic make-up moves with threshold, ratio and knee), width, bass width, bass amount and
clipper drive follow a 5 ms one-pole (the output gain with the Volume faders 40 ms, `kFaderGlideS`); a new density band count or new density splits, and a new width split, run in
a spare filter set that first warms up 20 ms unheard (a filter started cold on running audio starts with a
transient) and then crossfades in over 20 ms with a raised cosine (a linear fade's corner showed on a 120 Hz tone);
a new bass enhancer frequency fades the enhancer out (20 ms), takes the new filters and fades it back in.

Names (client, 2026-10-30): the colour preset is called **EQ** and the density stage **MB Compressor** in the program,
the plug-in and the manuals; this design keeps "colour" and "density", as the code, the ini keys and the parameter keys
do.

## 3. Parameters (per deck, stored in a named preset)

Values are the handbook's tested defaults unless marked **DJ**, where the use differs from a player that has per-song
analysis.

| Stage | Parameter | Unit | Default | Range | Reason |
|---|---|---|---|---|---|
| Global | target loudness T | LUFS | **-14** (per preset, see 3.1) | -24..-8 | **DJ**: dance masters sit at -6..-9 LUFS; -14 leaves 13 dB to a -1 dBTP ceiling and needs little extra mixer gain |
| Gains | input / output | dB | 0 / 0 | -15..+18 / -15..0 | output only down: ceiling holds (9.2) |
| Leveller | range | dB | **12** | 0..15 | **DJ**: no per-song gain in front, the leveller does the equalising (songs differ ~-6..-14 LUFS; hot streamed masters in DJ software need more than 9 dB of cut - client, 2026-10-29: 12 dB in every preset, DAB+ 15) |
| | speed | dB/s | **1.0** | 0.1..6 | **DJ**: faster than 0.5 because nothing levels ahead; still slow enough not to follow phrases |
| | attack | s per 10 dB | **1.0** (10 dB/s, all shipped presets) | 0.2..20 (never slower than the speed) | was "fast down" in dB/s until 2026-10-27 (client: attack and release as sliders). Client, 2026-10-25, after the real-music survey: a song that comes in loud after a quiet intro or a break played up to 9 LU over the target for 30 s at 0.5 dB/s (Gentle, DAB+) and went into the limiter (12.7 dB). When the gain is more than 3 dB above what the 3 s level needs, it comes down at this speed, following the 0.4 s level (the 3 s average lags a loud entry), only down, until within 0.5 dB; then the 3 s level starts from the level reached. Judged on the 3 s level, so a chorus 4 LU over the verse is not touched (`dynamics_test`: identical). Measured (`dynamics_test`, 16 dB entry after a 6 s intro): 4-10 s after the entry -6.0 LUFS without, -17.9 with (target -18); 6 dB/s left +1.9 dB in the first 2 s, 10 dB/s +0.3 |
| | hold below | LU under T | 10 | 5..20 | never pump a fade or a pause (principle 9); a quiet passage that stays under it for the quiet wait without falling (and not more than 12 LU under it) is levelled like any music (client, 2026-10-26: spoken verses 10 LU under the chorus stayed 6-8 LU too soft for 10-19 s) |
| | quiet wait | s | **1** (Gentle, DAB+: 3) | 0.5..10 | how long a steady quiet section waits before it is levelled; was a fixed 3 s until 2026-10-27 (client: "a soft intro sometimes takes too long to get to level"; then "a reasonable average for all the soft-to-loud songs": measured on copies of 18 songs with soft intros (Loud): the time until on level summed 322 -> 249 s, the seconds more than 6 LU too soft 601 -> 497, the steepest rise 3 -> 6.7 dB/s, no song further over the target (+3.6 LU at most, as before); 1 s per 10 dB took 234 s at 10 dB/s) |
| | falling | dB | 2.5 / 2 s; 0.8 + 0.8 / 4 s; 3 LU | fixed | no upward move while the music falls, judged on a trend level (0.4 s, control blocks > 10 dB under the 1.5 s level left out: the gaps between phrases; compared as 1 s averages): dropped > 2.5 dB over 2 s, or sank > 0.8 dB in each of the last two 2 s (a slow fade), kept 1 s; and while the 0.4 s level is > 3 LU under the 3 s level (the first moment of a fade). After a fall the 3 s level restarts from the 1.5 s level. Measured: 40 dB / 10 s fade lifted 0.7 dB, 1 dB/s fade 1.5 dB (4.7 before the trend rule) |
| | warm start | - | on | - | after a pause (>= 1 s of silence) the detector follows a 0.4 s one for 1.5 s, gain held (10.2.3); not after a quiet passage without silence (it restarted after every gap between two phrases) |
| | release | s per 10 dB | **1.5** (6.7 dB/s; Gentle, DAB+: 5) | 0.2..20 (never slower than the speed) | up when the gain is > 4 dB under what the 3 s level needs and the music is not falling (a soft intro, a quiet verse after a loud chorus), until within 1 dB - the counterpart of attack; and the catch-up after a pause upwards. Until 2026-10-27 a fixed "fast up" (4 x speed up to 3 dB/s, or 2 x speed if more: Gentle and DAB+ 2, the others 3, FM Station 4 dB/s) and a catch-up switch at 20 dB/s; measured on copies of 18 songs with soft intros (Loud): the time until on level summed 322 -> 249 s, the seconds more than 6 LU too soft 601 -> 497, the steepest rise 3 -> 6.7 dB/s, no song further over the target (+3.6 LU at most, as before); 1 s per 10 dB took 234 s at 10 dB/s. Gentle and DAB+ keep 2 dB/s (3 brought quiet song endings up too eagerly there) |
| | catch-up | - | always | - | after >= 2 s of silence (deck stopped) the gain moves to the level of the 0.4 s detector - up at the release, down at the attack speed (was a switch at 20 dB/s both ways: down at Gentle's release played a loud song 2 LU too loud, render check); it goes on while that level rose > 1 dB in the last second (a track fading in), at most 15 s, then the 3 s detector starts from the level reached (measured: 12 s fade-in from -50 dB to -7 LUFS ended 5.1 LU too loud without, 0.04 LU with) |
| | after silence | dB | **hold** | hold, 0..15 | client, 2026-11-08: "after a silence the leveller always starts at +12 dB"; 2026-11-12 a slider ("make this adjustable"; hold = the gain stays, as before 2026-11-08); 2026-12-16 hold is the default again (with the plug-in per deck in his DJ program: "bij elke start van een nieuw nummer start DJAP op +12 dB. Dat geeft een hard begin van elk nummer. houd de laatste leveller instelling vast") - a deck that is stopped between songs is 2 s of silence every time, so the start at the top made every song begin up to a range too loud. What follows describes a value, not the default. After >= 2 s in which every control block is under -60 LUFS (a stopped deck; a gap of less than that changes nothing) the gain goes to this value, whatever it was, as a 60 dB/s ramp inside the silence. A soft intro is on level from its first moment; a louder song starts the catch-up at once, down at the attack speed, without the warm start's 1.5 s, but only down in it (the 0.4 s level, rising from nothing, can only read too low; from the top the gain can only come down anyway); up after the warm start. The silence also clears the trend detector: a soft song after a loud one read as a fall and was not turned up for 6 s (with a value under the top). Freeze keeps its gain; a stream that starts in the music starts as before (only measured silence counts). The price: a loud song is too loud for its first 1.5-2 s. Measured: a song at -8 LUFS after 3 s of silence in Medium (target -14): -7 .. -9 LUFS for the first 1 s, clipper 13 dB and limiter 3.5 dB for an instant, on target after about 3 s; in Gentle (target -18) limiter 12.9 dB for an instant, about -9.7 LUFS for the first 1.2 s. A shorter attack shortens it |
| | window | dB | **1** | 0..3 | client, 2026-11-12: "consistent without any pumping or major fluctuations in volume". Measured on the first 150 s of copies of 25 songs: the gain travelled 32 dB per minute of music (Medium and Loud alike), following every move of the 3 s level. While the gain is within the window of what the 3 s level needs it rests - it only drifts, at a tenth of the speed, so the level still ends on the target (a gain that stood still inside the window left a steady song 1 dB beside it: `deck_test`'s DAB+ row); when the level leaves the window the gain moves at the speed again, all the way, then rests. Fast up, fast down and the catch-up are not slowed, and for 3 s after them the gain does not rest (the 3 s level starts again there and wobbled across the gain at once: it rested 1.5 dB short of a fast down for 10 s). Measured, window 0 / 1 / 2 dB: travel 32.8 / 16.6 / 15.0 dB per minute in Medium (Loud 32.2 / 16.9 / 16.1), the output's short-term spread (P10..P90) 3.5 / 4.1 / 4.5 LU (Loud 3.2 / 3.8 / 3.8), the time more than 3 LU off the target 9.4 / 10.3 / 9.6 %, more than 2 LU over it 2.5 / 3.7 / 6.3 % (Loud 1.2 / 2.2 / 3.4 %). 1 dB takes half the travel for 0.5 LU of spread; wider gains little. 0 = as before |
| | fast down behind the compressor | dB | 3 (as attack), stops 1 short | fixed | 2026-11-12, measured: the detector sits after the compressor and the MB compressor, which hide most of a loud entry from it. A step from -24 to -10 dBFS (pink noise) with Loud's compressor on never started fast down: the gain came down at the speed alone, the output stayed 4 LU over the target for 4 s and over 1 LU for 10 s, under 6-7 dB of compression, where the leveller alone was on the target in 2 s. Now "clearly too loud" is also judged at the leveller's own output: while the gain is within 1 dB of what the detector asks (not warm, falling, catching or in a fast move) the chain's usual gain is learned - the detector's 3 s level over the K-weighted 3 s level of the input (1 s average for the first 3 s, then 10 s; it counts after 3 s and is learned again after every new configuration). Fast down also starts when the input's 3 s level with the gain is more than 3 dB above the target minus that usual gain, and the detector reads more than 0.2 dB too loud as well (a chain that turns a quiet passage down, the noise reduction, is no loud entry); it then follows the input's 0.4 s level too, but stops 1 dB before it (the usual gain differs a little from song to song; the rest goes at the speed on the detector's own reading). No new look-ahead and no delay; the input level is the one the hold rule already uses. Measured, the same step: within 2 LU of the target after 1.2 s in Loud (was 7.8), 1.4 s in Medium (4.3), 0.9 s in Very Loud (6.4); on the 25 songs through Loud the compressor's peak reduction passed 4 dB in 4.6 s of 150 (median; 17.8 s before this and the 150 Hz side-chain, worst song 41.8 -> 17.9 s) |
| | freeze | switch | off | - | **DJ**: holds the gain while the DJ works with EQ kills / filters. In the DSP core (`DeckControl::freeze`, for a later plug-in); the program has no button for it since 2026-10-25 (client: the F button "is not needed") |
| Noise reduction | on | switch | **off** (every shipped preset) | - | client, 2026-10-29: "a noise canceller, adjustable". Off by default: music has no noise to take away, and a threshold set for one record dulls the quiet parts of another; existing renders and presets stay as they were |
| | bands | count | 4 | 1 or 4 | client, 2026-10-29: "the three frequencies adjustable too" - four bands, three splits. Rumble / hum, low, mid and hiss each close on their own, so music in one band does not hold the hiss open in another; 1 = one gate for the whole sound (pauses between songs) |
| | threshold | LU re T | -45 | -80..-20 | relative to the target like the compressor's and the de-esser's: after the leveller every song sits there. -45 is about -59 LUFS at Medium - under the quiet passages of music (the leveller's hold level is 10 LU under T) and above the hiss of most old recordings and vinyl transfers (-60..-70 dBFS) |
| | depth | dB | 12 | 0..40 | the largest reduction: 12 dB takes hiss out of hearing in a pause without the "hole" of a hard gate; up to 40 for a gate |
| | ratio | 1:x | 2 | 1.5..10 | downward expansion under the threshold, (x - 1) dB per dB, 6 dB soft knee; 2 is gentle (the band fades as the music fades), 10 nearly a gate |
| | attack / hold / release | ms | 2 / 50 / 250 | 0.5..50 / 0..500 / 20..2000 | a band opens within a few ms (no look-ahead: the first transient after a pause passes nearly whole); the hold keeps it open between notes (no chatter); the release lets a note's tail fade as it would |
| | splits | Hz | 80 / 1000 / 5000 | 20..16000, rising, >= 1.25x apart | rumble and hum under 80 Hz, hiss above 5 kHz (where tape and vinyl noise is heard); LR4 with phase-aligning all-passes (flat sum) like the density bank; a change runs in a spare bank and crossfades (20 ms). Cost with 4 bands about 0.16 % of one core per deck (`deck_test --cpu`). No noise-floor estimate and no signal-to-noise ratio: the user's threshold decides (technical manual 4a) |
| Compressor | threshold | LU re T | +2 | -10..+15 | 10.3 / 9.7 |
| | ratio / knee | - / dB | 2.0 / 6 | 1..8 / 0..12 | 10.3 |
| | attack / release | ms | 10 / 200 | 1..100 / 20..1000 | 10.3, measured step response |
| | side-chain HPF | Hz | **150** | off, 40..200 | bass does not trigger it. Was 80 until 2026-11-12 (client: "consistent without any pumping"): at 80 Hz a kick still drove the compressor and ducked everything else in its rhythm. Measured with a kick at -1 dBFS every 0.5 s over a steady 1.5-9 kHz pad at -20 dBFS - how far the pad's 3-7 kHz went down per beat: Medium 2.0 dB, Loud 3.5, Very Loud 6.3, FM Station 8.0; at 150 Hz 0.3 / 0.9 / 2.2 / 3.3 dB (at 200 Hz 0.25 / 0.7 / 1.6 / 2.3, as with the compressor off), the output loudness the same within 0.1 LU. On the first 150 s of copies of 25 songs through Loud the compressor's peak reduction passed 4 dB in 17.8 s (median) at 80 Hz and in 2.1 s at 200 Hz. The MB compressor alone ducked 1.1 dB in that test, the clipper 0.8 |
| | make-up | dB | auto | auto, 0..12 | target passes unchanged |
| Density | bands | count | 5 | 1..7 | 1 = wide-band (no split); more bands = each band moves more on its own, less pumping, more CPU |
| | amount | % | 40 | 0..100 | ratio 1:1..4:1 (10.4) |
| | down above / lift below / max lift | dB | 3 / 6 / 6 | 0..12 / 0..20 / 0..12 | 10.4 |
| | attack / release | ms | 20 / 300 | 1..200 / 20..2000 | 10.4 |
| | band gain (one per band, up to 7) | dB | 0 | -12..+12 | multiband tone control at amount 0 (client, 2026-10-26: was -6..+6) |
| | splits (bands - 1 of them) | Hz | per band count, table 3.2 | 20..16000, rising, >= 1.25x apart | 10.4, extended to 7 bands |
| Bass enhancer | frequency / amount | Hz / % | 100 / 30 | 60..160 / 0..100 | 10.6 (Larsen & Aarts) |
| Exciter | frequency / amount | Hz / % | 3500 / 15 | 1500..8000 / 0..100 | 10.7 |
| De-esser | frequency / threshold / max | Hz / LU re T / dB | 5500 / -10 / 6 | 3000..10000 / -30..0 / 0..12 | 10.8 |
| Stereo width | width / bass width / bass split | % / % / Hz | 100 / 100 / 150 | 0..200 / 0..100 / 40..400 | 10.5 |
| | mono | switch | off | - | client, 2026-10-29: "a check box Mono (off by default) in both Setup windows: the sound mono instead of stereo"; 2026-11-17: "take the Mono check box out of the Setup and put it under the Link check box" - a box under the Volume faders' Link box of each deck (the meter panel; the plug-in's window too), the deck's own. (L + R) / 2 on both channels from the deck's input on (after the dry path and the input meters), so the leveller, the limiter and the meters work on what is heard; Bypass stays the stereo input; a 20 ms ramp. Not part of a preset: `DeckSettings::mono`, `[Decks] MonoA` / `MonoB` in the program (the one `[Audio] Mono` of both decks up to 0.1.410 counts for both until a deck has its own), the parameter `Mono` (id 6, state version 3) in the plug-in, `DeckControl::mono`; `DJAPCmd --mono` (both decks; else each deck's) |
| | oversampling | x | 4 | 2, 4, 8 | the soft clipper and the exciter's saturation (client, 2026-10-27: "CPU is not a problem, make the oversampling a user's choice"); 2x left about -40 dBc on hard-driven 15 kHz tones, 4x / 8x over 100 dB down; Setup and the plug-in, `[Audio] Oversampling`, `DeckControl::oversampling`; a change fades the two stages out and in |
| Soft clipper | drive | dB | 2 | 0..9 | 10.9; runs at 2x the rate (polyphase IIR halfbands, about 2.6 frames of phase delay, no latency) - its aliases were -16..-44 dBc on 10-15 kHz tones (outside review, client 2026-10-26); the exciter's saturation too |
| Limiter | ceiling | dBTP | -1.0 | -6..0 | R 128 / AES |
| | release | ms | 80 | 10..500 | 10.10 |
| | look-ahead | ms | 1.5 | 0, 1.5, 2, 3, 5 | the only latency; one value for both decks (R4). Above 0 never under the true-peak detector's delay + 18 frames (`lookFrames`: 66 frames, a limiter window of 19 - with 16 full-band noise went 0.10 dB past the margin; the former 0.5 and 1.0 ms fell back to the sample peak without a word, true peaks up to 3 dB over - outside review, client 2026-10-26); 0 = sample peak only |

### 3.1 Presets

A preset holds every value of every stage, the stage switches and the density band count. Each deck chooses its own
preset. Five shipped presets, named by strength (not by genre or situation), from easy listening to very loud. Their
values are **starting points for a listening test**, chosen as a smooth progression: each step is about 2 LU louder,
compresses a little earlier and harder, and uses more bands and more density.

| Preset | Target | Leveller range / speed | Compressor thr / ratio / attack / release | Density bands / amount / max lift | Bass / exciter / de-esser | Clipper drive | Limiter ceiling / release |
|---|---|---|---|---|---|---|---|
| **Gentle** | -18 LUFS | 12 dB / 0.5 dB/s | +6 LU / 1.5 / 20 ms / 300 ms | 3 / 20 % / 3 dB | off / off / off | off | -1.0 dBTP / 120 ms |
| **Light** | -16 LUFS | 12 dB / 1.0 dB/s | +4 LU / 1.8 / 15 ms / 250 ms | 4 / 30 % / 4 dB | off / off / on | 1 dB | -1.0 dBTP / 100 ms |
| **Medium** | -14 LUFS | 12 dB / 1.0 dB/s | +2 LU / 2.0 / 10 ms / 200 ms | 5 / 40 % / 6 dB | off / 15 % / on | 2 dB | -1.0 dBTP / 80 ms |
| **Loud** | -12 LUFS | 12 dB / 1.5 dB/s | 0 LU / 2.5 / 10 ms / 200 ms | 6 / 55 % / 6 dB | 20 % / 20 % / on | 3 dB | -1.0 dBTP / 60 ms |
| **Very Loud** | -10 LUFS | 12 dB / 1.5 dB/s | -2 LU / 3.0 / 5 ms / 150 ms | 7 / 70 % / 8 dB | 30 % / 25 % / on | 4.5 dB | -1.0 dBTP / 50 ms |

Reasons: Gentle sits at the low end of the AES playback range (-16..-20 LUFS) and keeps the music's dynamics (a slow
leveller and a high, gentle compressor). Its leveller range is 12 dB (client, 2026-10-24; was 6): club tracks of
-6..-9 LUFS must come down to -18 LUFS, else a loud track came out louder than in Light (measured with 6 dB: -9 LUFS
in -> -15.3 LUFS out, Light -16.0). Light, Medium and Web Stream have 12 dB too (client, 2026-10-29; was 9): a hot
streamed master played through DJ software held Medium's leveller at -9 dB and still came out above the target. At 0.5 dB/s a large cut takes its time during a song; after a pause the
catch-up (20 dB/s) does it within about half a second. Very Loud approaches modern club masters (-8..-9 LUFS) but keeps 1 dB
of margin so the limiter does not have to carry everything; its release stays at 50 ms or more so a 50 Hz bass
(20 ms period) is not distorted by the limiter's gain following the waveform. Compressor thresholds sit at or near
the target in the louder presets, since the leveller holds the music at the target and higher thresholds are never
reached (handbook 9.7). All other values not in this table follow the defaults in section 3. Ceiling -1.0 dBTP in
all presets (R 128 / AES); a user can change it.

Three more shipped presets (client, 2026-10-25) follow the norms and the sound of a medium rather than a strength.
The preset lists show every preset from the quietest output to the loudest (target + output gain; client,
2026-10-25): DAB+, Gentle, Light, Web Stream, Medium, FM Station, Loud, Very Loud, own presets in their place
(sorted after loading and when one is added; a target changed later moves it at the next start).

| Preset | Target / out | Leveller | Compressor thr / ratio / attack / release | Density | Bass / exciter / de-esser | Clipper | Limiter ceiling / release |
|---|---|---|---|---|---|---|---|
| **FM Station** | -9 LUFS processed, output gain -4 dB: about -13 LUFS out | 12 dB / 2.0 dB/s | -3 LU / 3.5 / 5 ms / 120 ms | 5 / 80 % / lift 8, max 10 dB, 10 / 200 ms | 40 % / 10 % / -14 LU, max 9 dB | 6 dB | -1.0 dBTP (-5 after the gain) / 40 ms |
| **DAB+** | -23 LUFS | 15 dB / 0.5 dB/s | +5 LU / 2.0 / 20 ms / 300 ms | off | off / off / -12 LU | off | -1.0 dBTP / 150 ms |
| **Web Stream** | -16 LUFS | 12 dB / 1.0 dB/s | +4 LU / 1.8 / 15 ms / 250 ms | 4 / 30 % / 4 dB | off / off / on | off | -2.0 dBTP / 100 ms |

Reasons. FM: stations measure about -12 .. -15 LUFS - the multiplex power limit (ITU-R BS.412, average over
60 s) caps the level - while their processing (multiband AGC, limiters, clippers) makes the sound very dense; so the
preset processes like a loud station (-9) and turns the result down 4 dB, leaving peaks only about 8 dB over the
loudness (measured: -13.3 LUFS, -5.1 dBTP). The pre-emphasis (50 us) leaves little room for highs: the de-esser is
set hard as a stand-in for a transmitter's high-frequency limiter, the exciter low; the width stage widens a little
(115 %, bass 50 %). It is the FM sound, not a transmitter-ready signal (no 15 kHz low-pass, no stereo coder, no
composite clipper). DAB+: EBU R 128 (Tech 3344) - programme loudness -23 LUFS, true peak at most -1 dBTP, wide
dynamics; songs are shifted to the target slowly (15 dB range for loud masters) instead of squashed, the compressor
acts only above -18 LUFS (R 128 s1's short-term maximum), no density, no clipping and no exciter (HE-AAC at low bit
rates smears clipping and spends its bits on added highs). Web Stream: internet radio, podcasts and MP3 / AAC files
at -16 LUFS (AES TD1008 for portable listening; music services normalise to -14 .. -16 and turn louder streams
down anyway), like Light but without the clipper and with the ceiling at -2 dBTP, since lossy coding raises the
peaks a little and makes clipping audible. A preset per file format (WAV, FLAC, MP3) was considered and not made:
lossless files need nothing special (any preset at -1 dBTP), lossy ones what Web Stream does.

Users can change every value of any preset, save as a new named preset, rename and delete their own presets, reset
one value or a whole shipped preset to its shipped values (shipped presets cannot be deleted). Changes are saved and
heard at once. An own preset (and an own colour) resets to the values it was saved with (`Preset::saved`,
`Settings::resetValues`; client, 2026-11-12: "when an own loudness or EQ setting is saved, the current settings are
the default for it" - until then the generic defaults were its reset values, so a preset just saved showed every
value it had changed in bold, and its reset buttons took it away from what was saved). "Save as" - also over an own
preset - sets them; the file keeps them only where they differ from the value itself (`<key>.Saved=` after the
value's line, also for a split the saved band count uses and the present one does not), so a file without such lines
- every preset of an earlier version - means "as it is now". A shipped preset ignores such lines. The program and the
plug-in merge a preset's values and reset values together.

### 3.2 Density band splits per band count

Each band count has its own default split frequencies, spaced roughly evenly on a log scale over the musical
regions (sub, bass, low-mid, mid, presence, air). Changing the band count loads that count's defaults; the user can
then move each split (always rising, at least 1.25x apart; moving one past its neighbour moves the neighbour).
Bands are named "Band 1..N" with their range shown.

| Bands | Splits (Hz) |
|---|---|
| 1 | - (wide-band) |
| 2 | 200 |
| 3 | 200 / 2500 |
| 4 | 120 / 600 / 4000 |
| 5 | 60 / 200 / 2500 / 6000 (handbook) |
| 6 | 60 / 200 / 800 / 2500 / 6000 |
| 7 | 60 / 150 / 400 / 1000 / 2500 / 6000 |

Cost: 6 splits = 12 LR4 filters + 15 phase-aligning all-passes = 39 biquads per channel (5 bands: 22), run for
both channels at once in SSE2 pairs (bit-identical to scalar). Measured (`deck_test --cpu`, one deck Very Loud,
i7-12700F P-core): density 7 bands about 0.3-0.4 % of a core, the whole chain about 1.4-1.5 %.

**Changing the band count while playing** rebuilds the filter bank, whose phase differs per count. To avoid a click
each deck holds two preallocated banks (7 bands each); the new count runs in the spare bank, warms up 20 ms unheard
and the output crossfades from the old to the new bank over 20 ms (raised cosine). A split change does the same and
keeps the band levels and gains. During those 40 ms both banks run (CPU peak).

### 3.3 Colour presets

Client, 2026-10-25: besides the loudness (the preset) a deck gets a **colour**: a second kind of named preset that
holds only the tone of the music - a fixed EQ, an automatic tone correction per song, a sub-bass generator and a
loudness contour. Each deck chooses a preset and a colour; linked decks share both. The colour parameters live in the
same value table as the preset's (index >= `kFirstColourParam`); the ini stores them in `[Colour X]` sections and the
preset sections no longer carry them. The bass level slider (spectrum window and plug-in; on the main window's strips
until 2026-10-26) is the colour's Bass; the bass frequency slider sets the colour's bass corner and the preset's
enhancer frequency and bass split. (The earlier preset value
`BassLevel` is dropped: its job is the colour's Bass now.)

| Stage | Parameter | Unit | Default | Range | Reason |
|---|---|---|---|---|---|
| Tone | bass / corner | dB / Hz | 0 / 100 | -12..+12 / 40..250 | low shelf, Q 0.71: more bass for thin recordings, less for boomy ones; the leveller keeps the loudness, so +9 does not eat headroom |
| | bands | | MB | MB, 4..10 | how many points are in use (below): MB = max(4, the MB Compressor's bands) - what every EQ did until 2026-12-04 -, or a fixed count |
| | low / frequency | dB / Hz | 0 / 180 | -12..+12 / 60..500 | bell, Q 0.9: kick and body; in use from 6 points (below) |
| | low-mid / frequency | dB / Hz | 0 / 350 | -12..+12 / 150..1000 | bell, Q 0.9: boom and mud of older and live recordings |
| | body / frequency | dB / Hz | 0 / 550 | -12..+12 / 300..1500 | bell, Q 0.9: warmth and fullness between the low-mid and the mid; in use from 9 points; 550 Hz sits on no MB split (600 until 0.1.500 was split 2 of 4 bands) |
| | mid / frequency | dB / Hz | 0 / 1000 | -12..+12 / 400..2500 | bell, Q 0.9: the body of voices and instruments; in use from 5 points |
| | upper-mid / frequency | dB / Hz | 0 / 1800 | -12..+12 / 900..4000 | bell, Q 0.9: nasal or honky tones, the bite of guitars; in use with 10 points |
| | presence / frequency | dB / Hz | 0 / 3000 | -12..+12 / 1000..6000 | bell, Q 0.9: voices and leads forward or back |
| | high / frequency | dB / Hz | 0 / 5000 | -12..+12 / 2500..12000 | bell, Q 0.9: hi-hats, sibilance, edge; in use from 7 points |
| | treble / corner | dB / Hz | 0 / 8000 | -12..+12 / 3000..16000 | high shelf, Q 0.71: dull or harsh recordings |
| | air / frequency | dB / Hz | 0 / 12000 | -12..+12 / 8000..18000 | bell, Q 0.9: shine above the treble's corner, which nothing could shape before; in use from 8 points |
| Auto tone | amount | % | 0 | 0..100 | pulls each song's balance towards a reference (below); 0 = off |
| | maximum | dB | 6 | 0..9 | largest correction per band; the treble gets half, since the top of an old recording is often its hiss |
| | time | s | 10 | 2..60 | averaging time of the measurement; 1.5 s during the first 6 s of music, so a new song is corrected soon |
| Sub bass | amount / frequency | % / Hz | 0 / 80 | 0..100 / 40..120 | adds an octave below the bass a recording does not have (60s / 70s records were cut without it) |
| Contour | amount | % | 0 | 0..100 | equal-loudness contour for quiet listening: low shelf 100 Hz up to +9 dB, high shelf 10 kHz up to +4 dB |

**Points per band count.** Client, 2026-12-04: "when I have selected 5, 6 or 7 bands in the loudness preset, I want
the same number of bands in the EQ, with the adjustments the 4 bands have now; the EQ's minimum stays 4". The EQ has
as many points as the MB Compressor of the deck's loudness preset has bands, at least four: max(4, bands) - 5 bands
bring in the mid (1 kHz), 6 the low (180 Hz) too, 7 the high (5 kHz) too (`tonePointCount` / `tonePointOn` in
params.h; only the count counts, the stage on or off). The client's two choices: **fixed places** - the four points
keep their meaning, ranges and defaults, so every shipped and own EQ sounds as before, and the new bells sit between
them (from low to high: bass, low, low-mid, mid, presence, high, treble; `kTonePointFreq` / `kTonePointGain`); and
**kept, silent** - a point the band count leaves out keeps its values but is hidden and silent (its section glides to
0 dB in 25 ms and is then skipped, as every section at 0 dB), and comes back with its values when the band count
does. The new values are colour parameters like the others (after `pToneTrebleFreq`; ini keys `Low`, `LowFrequency`,
`Mid`, `MidFrequency`, `High`, `HighFrequency`; old EQs read them as 0 dB). The processing has nine sections: the
four, the contour's two, then low, mid and high (`toneSectionOf`) - the auto tone corrected the first four only, so its
indices and `MeterRecord::autoToneDb[4]` stayed (until phase 2 below: every point in use, `autoToneDb[kTonePoints]`). An EQ is chosen apart from a loudness preset, so the EQ window takes
the band count of the deck it was opened from (`EditWindow::deckBands`: the deck's values, else its loudness preset)
and follows a change of it (its timer); the spectrum window and the meter panel's curve read the deck's values. Snap
to bands couples only the points in use: one out of use rests where it is, not moved by the splits and not moving
them (`applyCoupled`).

**The EQ's own count.** Client, the same day: "if we make the EQ independent, how many bands are possible without an
impact on the latency?", then "write a proposal with your own choices; it would be nice if the auto tone worked with
more than 4 sections too", and "Yes, both phases" on the proposal. An EQ band adds no latency (an IIR filter, sample by
sample) and costs about 0.025 % of one core per deck (measured: the real deck at 48 kHz with every other stage off,
0 / 4 / 7 points 0.603 / 0.689 / 0.778 %). The EQ got a count of its own, **Bands** (`ToneBands`, `pToneBands`): **MB**
(stored as 3, `kToneMbRule`, the default) is the rule above, max(4, the MB Compressor's bands); **4 .. 10** is a fixed
count, whatever the loudness preset has. Every EQ saved before has no `ToneBands` and reads as MB, so it sounds as it
did (bit for bit: `colour_test` compares MB with the fixed count it stands for, all ten points set, at 1 .. 7 bands).
Ten fixed places, low to high: bass, low, low-mid, **body** (550 Hz; 600 until 0.1.500), mid, **upper-mid** (1.8 kHz), presence, high,
treble, **air** (12 kHz) - the three new bells fill the widest gaps (350 Hz - 1 kHz, 1 - 3 kHz) and the top above the
treble's corner. The count brings them in in a fixed order: 4 the four, 5 the mid, 6 the low, 7 the high, 8 the air,
9 the body, 10 the upper-mid (`kTonePointFrom`); a point out of use keeps its values and is silent and hidden as above.
Ten is the limit: a Q 0.9 bell is about 1.5 octaves wide, so ten across 40 Hz - 18 kHz already overlap, and more
points crowd the graphs. New ini keys `ToneBands`, `Body`, `BodyFrequency`, `UpperMid`, `UpperMidFrequency`, `Air`,
`AirFrequency` (colour parameters after `pToneHighFreq`); the processing has twelve sections - the nine above, then
body, upper-mid and air (`toneSectionOf`: points 0..9 -> sections 0, 6, 1, 9, 7, 10, 2, 8, 3, 11). The EQ window's
Tone tab sets the count with - and + behind its title ("Bands MB (6)", the mouse wheel too, a reset icon); the
plug-in names it "MB" at its lowest value. Snap to bands is unchanged - it couples by frequency, so with two counts
some splits have no point and some points no split. The body's default was 600 Hz, split 2 of 4 bands: with Snap to
bands and 9 or 10 points the two moved together from the start; since 0.1.505 (client, 2026-12-12: "body andere
standaard") it is 550 Hz, near the middle of the low-mid and the mid and at least 5 % from every default split
(`settings_test` checks every band count). An own EQ keeps its body frequency (own EQs write every value); a shipped
EQ whose body gain was changed and its frequency left at 600 reads 550 now (a shipped EQ writes only what differs).
Phase 2 (the same week): the auto tone corrects every point in
use (**Auto tone** below). The value MB in words, one rule for the windows and the settings file
(`paramValueText` / `paramRangeText` in params.h, with "auto", "off" and "hold"): the range "MB, 4 .. 10", the reset
value "MB"; the settings file's comment gives the number with it ("MB (3), 4 .. 10, reset value MB (3)"). An EQ's
description names only the points its fixed count has in use (a silent point is not named; with MB the deck's count
decides, so every set point is named).

**Filters.** Every section is a trapezoidal state-variable filter (Simper) designed at the control rate (16 samples)
and ramped linearly per sample from the old to the new coefficients, so a moving gain or frequency does not zipper
(per-block steps gave a click ratio of 98.9 on a 60 Hz tone; with the ramp below 1). Targets glide with a 25 ms
one-pole; a section is redesigned only when it moved >= 0.005 dB or >= 0.05 Hz. A section that has arrived at 0 dB is
skipped and its state cleared: a neutral colour is bit-exact. Responses match the analog prototypes within 0.0001 dB
(`colour_test`).

**Auto tone.** Ten band-passes (Q 1) at 60, 125, 250, 500, 1000, 2000, 3000, 5000, 10000 and 16000 Hz (`kToneBandHz`;
until phase 2 the five at 60, 250, 1000, 3000 and 10000 Hz) measure the deck's input (mono, after the input gain) and
keep a long-term power average per band. The balance of a band is its level against the 1 kHz band (`kToneAnchor`),
its error the reference minus the balance. Every EQ point in use reads the error at its own frequency on a straight
line through the bands in log frequency (`toneErrorAt`; the end bands' error beyond them): a bell at its centre, the
bass shelf at 0.6 x and the treble shelf at 1.25 x its corner (`toneReadHz`: at the default 100 Hz and 8 kHz exactly
the 60 Hz and 10 kHz bands, as before). It wants clamp(error x amount, +-maximum), treble and air at half the
maximum; a point out of use gets none (its want and correction are 0). Neighbouring points overlap (Q 0.9 bells an
octave or less apart: each at its own want would add up to about twice the correction between them), so the gains
are fitted together (`ToneFit`, `toneFitOf` with the configuration, `toneFitSweep` once per control block from the
gains of the block before): least squares, the summed correction at each point's read frequency against what that
point alone would give with its want, each gain pulled towards its want with weight `kToneFitPull` 0.05 and kept
within its maximum (projected coordinate descent). On 58 test songs at ten points: 0.14 dB RMS from the aims (worst
0.66 dB) against 1.9 dB (4.7 dB) with each point at its own want; the four points stay near their wants (median
0.06 dB, at most 0.6 dB). The weight: without it the solve is unstable (neighbouring bells are nearly alike); 0.05
keeps it steady and still close to the aims. The gains are added to the points' own gains. The
averages and the correction hold while the deck is quiet (leveller hold) or falling (fade), so a breakdown or a fade
does not turn the EQ. It stays one long-term mean of plain power per band against one fixed reference, measured with
time-domain filters. Reference: the median balance of the late-1980s dance and pop productions among the client's
test music (`DJAPCmd --tone`, eight songs): +5.9 / +5.5 / +3.4 / +1.4 / 0 / -0.8 / -1.5 / -2.9 / -5.2 / -10.8 dB at
the ten bands (the five of phase 2 calibrated 2026-12-04 on copies of the same songs; the five old ones came out as
before). The test music (45 songs then, 58 now) spreads -6.4..+8.2 dB at 60 Hz, -4.2..+8.1 dB at 125 Hz,
-17.5..-3.2 dB at 10 kHz and -25.6..-7.1 dB at 16 kHz - the top bands read low on any music, because the bilinear
band-passes narrow towards the Nyquist frequency (white noise at 48 kHz: -2.7 dB at 10 kHz, -5.1 dB at 16 kHz); the
reference is measured with the same filters. No recent club music was in the set; the reference can be recalibrated
with `--tone`, which prints the ten balances and the correction at each point's default frequency. Measured
corrections at 100 %: a 1956 rock'n'roll single +6 bass / +3 treble, a 1973 ballad +6 / +3 (limit), a late-80s dance
track -2.3 / +1.2. Against phase 1 (58 copies of the test music, the four points): bass, presence and treble the same
to 0.01 dB; the low-mid, which read the 250 Hz band and now reads its own 350 Hz, a median of -0.66 dB (-1.70 ..
+1.21). The five extra band-passes cost 0.03 % of one core per deck (every other stage off: 0.020 % against 0.046 %).

**Sub bass.** The deck's bass below the sub frequency (low-pass, two SVF sections) drives a flip-flop that toggles on
every rising zero crossing (10 % envelope hysteresis against noise), which gives a square wave an octave lower; it is
multiplied by the bass's envelope and low-passed at 0.6 x the sub frequency (two sections) to keep only the
fundamental. Measured: 30 Hz out of a 60 Hz tone at -2.3 dB at 100 %, -8.3 dB at 50 %; nothing on silence. Amount and
frequency ramp like the other sections.

**Shipped colours** (starting points for a listening test): Neutral (all off), Warm (bass +3, low-mid -1, treble
-1.5), Bass+ (bass +5), Less mid (low-mid -3, presence -1.5), Bright (presence +2, treble +3), Vocal (bass -1,
low-mid -2, presence +2.5), Oldies (bass +1, treble +1, auto tone 70 %, sub bass 20 %), Auto (auto tone 100 %),
Quiet (loudness 60 %). Managed like presets: save as, rename and delete own colours, reset a value or a shipped
colour. Cost: every colour stage on adds about 0.7 % of a core per deck (`deck_test --cpu`: 3.9 % against 3.2 %).

### 3.4 Sounds

Client, 2026-11-13: "combine the Loudness and the EQ into one setting named after a capital in the Netherlands ...
stored on disk, changed by the user and saved again ... chosen in the main window with a drop-down; an Edit button
where the Loudness and the EQ are set apart; the current Loudness and EQ drop-downs in the main window go. Think of a
name for this combination"; then "make 12 sets, the 12 provincial capitals". The name: a **sound** (as "the Philly
sound"; proposed with Profile, Style, Station and Signature). A sound is a name, a loudness preset and an EQ
(`Sound` in settings.h); twelve are shipped, from the quietest loudness to the loudest:

| Sound | Loudness | EQ | Use |
|---|---|---|---|
| Leeuwarden | DAB+ | Neutral | broadcast, wide dynamics |
| Den Haag | Gentle | Warm | background, dinner |
| Middelburg | Gentle | Quiet | a low volume |
| Haarlem | Light | Vocal | speech and singing |
| Maastricht | Light | Oldies | old recordings |
| Assen | Web Stream | Less mid | streaming |
| Zwolle | Medium | Auto | all-round (client, after 0.1.371: "fix Medium with Auto as Zwolle"; it was Loud with Bass+, his first example) |
| Lelystad | Medium | Neutral | the plain middle; the decks' default (it is what a deck played by default before) |
| Arnhem | FM Station | Bright | FM radio |
| Utrecht | Loud | Bass+ | parties (client, after 0.1.373: "Utrecht and Zwolle are the same now, change Utrecht"; it was Medium with Auto - it takes the pair Zwolle had) |
| 's-Hertogenbosch | Loud | Warm | parties, warmer |
| Groningen | Very Loud | Bass+ | clubs |

Managed like the presets: a change of a part is saved at once and heard on every deck that plays the sound
(`setSoundPart`); Save as (a new own sound, its reset parts what it was saved with), rename, delete (its decks go to
Lelystad), reset (shipped: the shipped parts). A renamed or deleted preset carries over into the sounds made of it.
**What a deck plays is still its preset and colour** (`DeckSettings::preset`, `colour`); its sound is the one that holds
them: `chooseSound` sets both, `setDeckPart` (the spectrum window's lists, a preset saved under a new name) changes the
deck's sound's part. A deck whose two parts no sound holds - a settings file of a version before the sounds, or parts
set apart - has no sound: the main window shows its parts in brackets, "(Gentle, Bright)", and Save as in the Sound
window makes a sound of them; no sound is made behind the user's back. The file: `[Decks] SoundA=` / `SoundB=` (empty:
none; read back only when that sound holds the deck's two parts, else the first sound that does), `[Sound <name>]`
sections with `Loudness=` and `EQ=` (and `.Saved` for an own sound's reset parts; a shipped sound only where it
differs), `Sound<n>=` per plug-in instance. Merged three-way between the program and the plug-ins as the presets
(`mergeSounds`); a sound the other changed is played at once by the program's decks that played it. The plug-in: a
Sound list with "(other)" (its preset and colour held by no sound, or values that match no preset); choosing a sound
chooses its preset and colour through the two list parameters (only the one that changes - a choice of the same
preset would load its values again); the host still sees and automates the two lists, so projects stay valid.
The main window's strip: Sound, Edit... (the Sound window, `soundwnd.*`), and the two parts as text (" (n bands)"
after an EQ whose `ToneBands` is a count of its own); the Sound window:
the sound with Save as, Rename, Delete, Reset sound, and its Loudness and EQ lists, each with an Edit button that opens
the loudness or EQ window on that preset, and the preset's description.
No two shipped sounds hold the same two parts (settings_test checks it; in 0.1.373 Utrecht and Zwolle did). Two own
sounds may: a deck keeps the one it chose (`SoundA` names it and it holds the two); a deck without a named sound gets
the first that holds them. A deck that played 0.1.371's Zwolle (Loud with Bass+) keeps playing that and shows Utrecht
now; one that played 0.1.373's Utrecht (Medium with Auto) keeps playing that and shows Zwolle.

Factory reset (client, 2026-12-04: "make a factory reset button in the Setup page. It resets ALL loudness and EQ
settings. It also deletes all the user's Loudness and EQ settings"): the Setup window's **Factory reset...**, under the
switches with what it does beside it. `Settings::factoryReset` takes the shipped lists whole - every shipped loudness
preset and EQ with its shipped values, the twelve sounds with their shipped parts - so the own presets, EQs and sounds
are gone; a deck on a shipped sound keeps it (now with its shipped parts), any other deck (an own sound, or parts
chosen apart) takes the default sound, Lelystad. Own sounds go too: they are made of loudness presets and EQs, and an
own sound on shipped parts would still be the user's setting (asked again on 2026-12-12, "1-ja": keep it so). The plug-in's kept choices per instance (`[Plugin]`,
the decks of its own file) follow the same rule - sound, loudness preset and EQ; their look-ahead, oversampling, Mono
and faders stay. Nothing else changes - the audio, the decks' faders, Mono and Bypass, the switches, the windows'
places - and the other program's file is not touched. The window asks first, naming the own presets, EQs and sounds
and what each deck will play (No is the default button; the text is `factoryResetLoss` / `factoryResetDeckLine` in
`appstate.*`, shared with the plug-in). The main window then copies the settings file to
`<name>-before-factory-reset.ini` beside it (`copyBeforeFactoryReset`: under the settings lock; a later reset replaces
it; a copy that fails resets nothing), resets, saves the usual way (`saveMerged`: the own ones deleted since `base`
leave the file), and lets the decks and the open loudness, EQ, Sound and spectrum windows follow (a window that showed
a deleted preset shows the deck's, its title too - `EditWindow::refresh` now goes through `select`). `settings_test`
"factory reset".

The plug-in's Setup window has the same button (client, 2026-12-04: "plug-in too"), for its own file
(`DJAP-Plugin.ini`; the program's is not touched). `Plugin::factoryReset`: every instance open in the process saves
first (what it holds is in the copy), the file is copied to `DJAP-Plugin-before-factory-reset.ini`, then every
instance resets its own copy of the lists - its deck by the rule from the sound it plays now (`soundName`) -, follows
with its list parameters, values (told to the host, as a choice in the window), processing and windows, and saves as
a guest: its `base_` still holds the own ones, so the merge deletes them, and no instance's deck keeps one alive (a
guest's save brings back what its own deck uses). The question names each open instance that changes sound ("DJAP Deck
2"). Not reached: a plug-in open in another DJ program at the same moment (another process) - its next save would bring
back the own sound it plays; the manual says to close those first. `settings_test` "factory reset in the plug-in" (two
instances saved as guests); the window tested in `editorhost` on a scratch file.

## 4. True-peak detection in the limiter

The handbook records that a 4x / 16-tap detector let full-band noise through by ~1.4 dB (fault 25). Plan: 8x
oversampling (planned 4x at 88.2 / 96 kHz; built: 8x at every rate), windowed-sinc prototype of odd length centred on a tap, starting
with 32 taps per phase (16 frames of detector delay, 0.36 ms) and going to 48 if the full-band noise test fails.
Built: 96 taps per phase with a Kaiser window (beta 5), plus a 0.1 dB margin at 1.5 ms look-ahead - 32 taps let
full-band noise 1.07 dB over the ceiling; the detector's delay is 48 frames, and with the window of at least 19 frames
the deck never uses less than 66 above 0 (`kMinLookFrames`, deck.h).
The limiter uses the true peak when the look-ahead covers the detector delay, else the sample peak; window
`W = look - D + 1` for a detector of delay D (generalising 10.10). Stated guarantee: sample peak always <= ceiling;
true peak <= ceiling + 0.1 dB for any input when look-ahead >= detector delay.

## 5. Latency budget

| Part | 44.1 kHz | 48 kHz |
|---|---|---|
| Limiter look-ahead 1.5 ms (0..5) | 66 frames | 72 frames |
| Every other stage | 0 | 0 |
| ASIO input + output buffer | driver (e.g. 2 x 64 frames) | |
| Input of another API with ASIO output (6.1) | capture period + drift buffer, about 10 + 19 ms, plus Windows' own audio engine and the devices | |

Shown in the GUI ("added by processing: 1.5 ms"). Changing the look-ahead: fade out 5 ms, reconfigure both decks,
refill, fade in (9.4).

## 6. Threads and data flow

- **ASIO driver thread** (`bufferSwitch` / `bufferSwitchTimeInfo` -> `AudioEngine::process`): converts the 4 input
  buffers from the driver's sample format (all little-endian PCM and float types; big-endian and DSD refused at
  start), runs deck A then deck B in chunks of at most 256 frames through fixed buffers, converts into the 4 output
  buffers (clamped, rounded, no dither), calls `ASIOOutputReady` when the driver supports it. Sets FTZ/DAZ for the
  block and restores the driver's mode. Only the 8 channels in use get buffers; outputs start silent.
- **Start without a click** (client, 2026-10-25: "a hard audio tick after starting"): every live start
  (`AudioEngine::prepare` -> `DeckProcessor::startFadeIn`) fades each deck's output in over 5 ms (the look-ahead
  change's fade); a deck input on another clock fades in over 10 ms (raised cosine) each time its buffer starts
  reading (`AsyncInput::kFadeInMs`: at the start and after an underrun). The program sets the Windows volume on the
  decks before the start at program start (`MainWindow::startSavedAudio`), so they begin at that volume; before, the
  first 50 ms played at 100 % and then glided down. Offline renders and the DSP tests start bit-exact, without fade.
  Stopping the same way (client: "also a short fade-out when the audio stops - Stop, Exit, the setup closing
  DJAP"): before a running stream stops or starts again with other choices (`AudioIO::fadeOutDecks`: Stop, Close
  driver, another API or device, Exit, Windows or a setup ending the program), each deck fades to silence over
  `kFadeOutMs` = 10 ms (raised cosine, `DeckProcessor::startFadeOut`) and stays silent; the GUI waits until every
  running deck reports silence (a deck that processed nothing for 100 ms does not run; at most 300 ms), then 50 ms
  more so the silence passes the device's buffers, then stops. The next start (`prepare`) plays normally.
- **ASIO host** (`AsioHost`, GUI thread): load + init, channel / buffer / rate query, start = set the rate (if the
  driver accepts it, else its own), buffer size (asked, else preferred), create buffers, prepare the engine at that
  rate, publish the decks' configurations, start. Driver messages: reset request and buffer-size change are flags
  that the GUI timer reports once they have stopped for 500 ms (then close and open again); resync and overload
  are counted; latency changes re-read.
- **Settings**: the GUI computes a complete coefficient set per deck and publishes it with a sequence lock (11.3);
  the audio thread takes it at the start of a chunk and ramps.
- **Meters**: per deck an SPSC ring of 10 ms records (K-weighted energy in / out, true peak per channel, gain of each
  stage); the GUI drains at 20 Hz and computes M / S / I / LRA (EBU Tech 3341 / 3342).
- **Health**: heaviest block in % of its period, blocks over half / over their period, shown in the Audio window.
- **Graphs**: per deck an SPSC ring of every frame's input and output (`TapRing`, 16384 frames); the GUI drains it
  at 20 Hz into the spectrum and stereo analyzers (`src/core/analysis.*`). The audio thread only copies four
  floats per frame; every FFT runs on the GUI thread (CPU of the decks unchanged: 3.0 %).
- ASIO COM object created and called on the GUI thread; driver reset request debounced, outputs reopened.

### 6.1 Inputs on another clock (ASIO output)

Client, 2026-10-25: with ASIO, a deck's input may come from a WASAPI, DirectSound or MME device instead of an ASIO
input pair (e.g. a player's output through a virtual cable), while its output stays an ASIO pair. "Deck inputs" in
the Audio window: ASIO input pairs, or the devices of one other API; per deck a device or its ASIO pair. Saved as
`AsioInputs` and `AsioInputDeviceA / B`; WASAPI exclusive applies to these inputs too. Input period (2026-10-28,
seventh outside review: the WASAPI input's 10 ms default period is the largest part of the latency left - about
14 ms of a measured 31.9): `[Audio] InputPeriodMs` 0 (default: Windows' 10 ms) / 8 / 6 / 5 / 4. A shared request goes on the
device's step within its shortest and longest (`SysAudio::onStep`, from IAudioClient3's GetSharedModeEnginePeriod;
eighth review: a request off the step was rounded down under itself and miniaudio kept 10 ms). The mode needs a
device that has it, running at the ASIO rate in Windows; else 10 ms, and the Setup window says so from the measured
input blocks (`AsyncInputState::steadyMs`, also the input's latency shown - the device's reported period can be
shorter than its packets; see Health's notes below). Why a choice and not "the shortest" (2026-10-28, live): the virtual cable allows 1.02 ..
10 ms; "the shortest" took 1 ms and the sound came out distorted. Measured with a 1 kHz tone through the cable's
unused second line (15-30 s per period; residual against a fitted sine per 50 ms): with the cable's timer at 3 ms,
1-2 ms gave duplicated data (-7 .. -10 dB), 3 ms -29 dB, 5 ms 33 of 280 windows bad, 6-7 ms one click, 8-10 ms
clean (-139 dB); with its timer at 1 ms, 2-3 ms 10-20 bad windows, 4-8 ms clean (twice 30 s at 4 ms). So the period
must be 3-4 timer ticks; 2 and 3 ms are not offered. Off by default. WASAPI only (DirectSound / MME have no such mode); in the
Setup window in the drift choice's place, which ASIO does not use.

The two devices run on their own crystals, so their rates differ by tens of ppm (typically up to +-100 ppm): read at
the nominal rate, a buffer between them runs dry or overflows within minutes. `AsyncInput` (`src/core/asyncinput.*`):

- The capture stream (miniaudio, capture-only, at the ASIO rate; miniaudio converts a device that runs at another
  rate) writes stereo blocks with a steady-clock time stamp into a ring of 32768 frames (lock-free, one writer and
  one reader; a block that does not fit is dropped and counted as an overrun).
- The ASIO buffer switch reads it through a 32-tap windowed-sinc interpolator (Kaiser beta 8, cut-off at Nyquist, 256
  tabulated fractional positions, linear in between). Position 0 is a unit impulse, so at a read speed of exactly 1
  the output is the input, delayed, bit-exact. Measured: flat within 0.001 dB to 18 kHz (44.1 and 48 kHz), residual
  below -90 dB to 10 kHz.
- Read speed = 1 + a PI loop on the fill, at most +-0.2 % (3.5 cents). The fill is estimated at the moment of reading
  (last block's end + time since it came, at most one block), so the capture blocks' sawtooth does not modulate the
  speed; smoothed over 0.5 s; error corrected over 4 s, the drift estimate follows over 16 s (critically damped).
  Measured with simulated clocks at -500..+500 ppm and late callbacks (capture up to 2 ms, output up to 0.5 ms):
  drift found within 2 ppm, fill on target within 0.5 ms, read-speed wobble about 15 ppm (0.03 cent), no xruns.
- Target fill = largest capture burst + output burst + 17 frames (half the taps + 1) + margin 3 ms; a burst =
  callbacks within half the last one's length, the largest of the last 20-40 s, at most 50 ms or 1.5 device periods
  (2026-10-27, fourth to sixth outside reviews: underruns after the start; a stall's catch-up kept the buffer up); the
  output's callbacks merge from its first real gap and reading starts after its second (seventh review: the start's
  priming counted as a burst when it came after the first capture block); callbacks before the first gap are not
  remembered (eighth review: a DirectSound stream's first callback is its whole buffer), and an output with no gap
  starts reading after 1 s. The target falls at most 0.3 ms/s. The PI loop's
  integral learns only while the read speed is inside its limits. An underrun fades out what is left (up to 3 ms).
  (Each underrun adds
  2 ms up to 20; each minute without one takes 0.5 ms back - 2026-10-26, after an outside review: the margin only
  grew); about 19 ms for
  10 ms capture blocks and 256-frame periods at 48 kHz. The deck gets silence until the fill is reached (start,
  after an underrun); each underrun adds 2 ms of margin (up to 20 ms). A fill far above target (the reader stalled,
  blocks dropped) moves the read position to the target (a resync): the sound first fades out over 3 ms (the
  underrun's raised cosine, from the ring), then restarts at the target with the 10 ms fade-in - no jump at full gain. A
  running fade-out is always finished before a restart's fade-in begins (no step from the fade's gain to 0).
- Shown: per deck the added latency (capture period + drift buffer), the drift in ppm, underruns and overruns, in
  the Setup window. A capture stream that stops by itself stops the audio with a message.
- Health's notes on the input (`inputNotes` in asyncinput.cpp, a pure function with a table test; tenth outside
  review): the input's period is the *median* finished burst of the last 20-40 s (`steadyMs`; histograms of 0.25 ms
  bins with their sums, so a steady stream reads exactly - the ninth round's minimum let one 16-frame burst show
  0.33 ms for up to 40 s). In shared WASAPI with a period asked for it is compared with the request on the device's
  step and with the device's default period (not a fixed 9 ms: a step of 144 frames made 8 ms 9.00 ms, as the device
  allows, and was reported as Windows' 10 ms blocks): no step fits (another rate in Windows / no low-latency mode /
  the step), the device kept its default, another length than asked, or the device's own step. Exclusive mode gets
  none of this advice. Bursts over 1.5 x the period are named (they set the drift buffer). Blocks read twice: a block
  equal bit for bit to the one before (16+ frames, not flat) starts a run; a run of 1-3 repeats ended by a new block
  counts - a test tone with whole periods per block repeats endlessly and DC or a clipped plateau is flat, neither
  counts (the ninth round's rule counted both, for good). Shown from 3 in the last 20-40 s on, and gone 20-40 s after
  the last.
- The deck's own processing is unchanged; this is the only path where an input adds buffering beyond the devices'
  own, and only by the user's choice.

### 6.2 Nothing slow on the window thread, and a log that proves it (2026-12-27)

A plug-in window runs on the host's GUI thread. Anything that waits there waits for the whole DJ program: Windows
draws the window pale after 5 s and says "not responding", and the DJ sees no DJAP at all. So no call on that thread
may wait for something it does not control - a network, a lock without a timeout, another process.

Two rules keep it that way:

- **Every wait is bounded or breakable.** `SettingsLock` takes its mutex with a 2 s timeout. `Updater::cancel` (the
  destructor too) closes the WinHTTP handles of a request still running, which makes the blocking call in the worker
  fail at once, and only then joins its thread - the thread must not outlive the DLL, so joining is not optional, but
  waiting for a dead network is. Nothing else ends such a call: WinHTTP has no cancel in shared mode, and measured
  against a socket that accepts and never answers, one check sat there 12.7 s (`updater_test --slow`); a download's
  timeouts allow 30 s. The plug-in does exactly this when its last window closes, on the host's GUI thread. Client,
  2026-12-27, after a gig: the plug-in froze, no window, "DJAP is not responding", and the DJ software's own switch
  still worked - the shape a blocked GUI thread has.
- **The thread leaves evidence.** `applog` (manual 13.1) writes a line per step that matters into `DJAP-log.txt` /
  `DJAP-Plugin-log.txt` beside the settings file, and every window timer calls `applog::beat()`. A watchdog thread
  looks every 500 ms and, after 5 s without a beat, writes how long the window has not answered and what the last
  step before it was, then again every 10 s while it lasts, and once when it answers again. The next freeze of this
  kind names itself, in the field, without a debugger. The log holds no audio, no track names and nothing personal.

### 6.3 One file to send: the system report (2026-12-27)

The log says what DJAP did; it does not say what it ran on. The Health window's **System report...** (and, in the
plug-in, its Setup window's - the plug-in has no Health window because the host owns the audio) writes one text
file beside the settings file: version, Windows, the computer, the route, the counters, the seconds of the last
hour that had something, every audio device on the machine, the end of the log and the settings file.

`src/app/sysreport.*` holds the layout as a pure function of a `ReportInput`, so `sysreport_test` checks every
section, the order, what "not known" looks like, which seconds are worth printing and where the file goes, without
any audio or any device. Only `windowsVersion()` and `computerDescription()` read the machine. The device lists
take a few hundred milliseconds per API, so the program reads them on a thread of its own and writes the file from
its one-second tick: nothing slow on the window thread (6.2). No driver is opened - the ASIO list comes from the
registry - so a report may be made while a set runs.

## 7. DJ-specific notes

- An ASIO driver usually serves one program. With DJ software on the same interface, the standalone app needs the
  signal on separate inputs (e.g. a second interface or external sources). The plug-in route avoids this.
- The deck signal should be **pre-fader** (before the channel fader / crossfader): the leveller then settles while the
  DJ pre-listens, and fader moves are not "corrected". Post-fader works, but the hold rule then carries the fades.
- EQ kills and filter sweeps look like level changes to the leveller; the hold rule catches deep cuts (a freeze switch
  exists in the DSP core; the program does not offer it).

## 8. Modules

| Module | Content |
|---|---|
| `src/core/` (static lib `apcore`, no Windows headers) | biquads, LR4, K-weighting, true-peak detector, loudness meter (M/S/I/LRA), each stage, `DeckProcessor`, params + seqlock, meter ring, profiles (key/value) |
| `src/app/` | Win32 GUI (main window with two deck strips: profile, switches, meters; parameter table per deck; Audio window), ASIO host, ini, WAV reader / writer, CLI |
| `tests/` | one executable per area, own tiny assert harness, `tools/run_tests.ps1` |
| `third_party/asiosdk/` | Steinberg ASIO SDK (GPL-3.0 option), not committed, fetched / copied by a script |

CLI: a separate console program `DJAPCmd.exe` (the GUI program is a Windows-subsystem exe):
`--render in.wav out.wav [--a <preset|off>] [--b <preset|off>] [--look <ms>] [--oversampling <2|4|8>] [--keep-delay] [--pcm24] [--trace <csv>]` (4-channel
WAV = A + B, 2-channel = A; input also MP3 / M4A / WMA / FLAC decoded by Windows Media Foundation, mono on both
channels; default per deck: its preset and processing switch in the settings; output 32-bit float
with the look-ahead delay removed unless `--keep-delay`; `--trace`: deck A every 100 ms from the deck's own meter
records - loudness in / out, momentary and short-term, the leveller gain and state (quiet, frozen, warm), the other
stages' gains), `--presets` (list), `--devices` (ASIO drivers from the
registry, none opened), `--measure <wav...>` (I, LRA, max M / S, sample peak, true peak 16x; per deck for 4
channels), `--tone <files...>` (each file's balance at 60 / 250 / 3000 / 10000 Hz against 1 kHz and the auto
tone's correction at 100 %; calibrates the reference, 3.3), `--ca` / `--cb <colour>` (colour of a deck for
`--render`), `--ini <file>` (other settings, read only). Exit code 0 / 1 wrong command line / 2 file error.

GUI main window (`mainwnd`, `meterview`): two deck strips side by side. Each strip (client, 2026-10-25): on the
title row the route on two lines (client, 2026-10-27: "in and out on 2 lines, on a small screen it does not fit"):
"In: WASAPI: Line 1 (virtual cable)" above "Out: ASIO: outputs 7-8", each side with its API, each line ending in "..."
when too long, right after the deck's name; the Analysis (until 0.1.263 "Graphs"; client, 2026-10-30) and Bypass buttons at the right (Bypass: green "Bypass Off" while processing, red "Bypass On" while bypassed - client, 2026-10-29; saved as `Processing`);
then the preset choice with its "Edit..." button and the colour choice (3.3) with its "Edit..." button; and a meter panel without buttons (its R - reset meters - and F - freeze leveller - buttons were removed,
client 2026-10-25: "not needed"). With linked presets there is one
set of controls (client, 2026-10-25): deck A's preset and colour, Edit and Bypass
count for both decks; deck B's strip then shows only its route ("linked to deck A") and its meters.
Smallest size (client, 2026-10-26: "the smallest window (one channel) where the spectrum is still visible, fixed;
larger is always allowed"): the height that shows the five stage rows of the meter panel in full and a spectrum whose
dB labels do not touch (`meterViewMinHeight`, from the panel's own layout and fonts at the window's DPI); the width
600 px (one channel) or 1080 px (two decks; 900 until the L / R faders took their column, 2026-11-17) at 96 DPI,
scaled. Switching between one channel and two decks enlarges the
window when it is smaller than the new minimum.
The bass sliders (client, 2026-10-25; on the strips until 2026-10-26, then only in the spectrum window and the
plug-in - client: "now that these are in the big spectrum window, they can go here") change the
colour or the preset, so every deck using it: Bass level (-12..+12 dB, the colour's bass shelf), Bass enhancer
(0..100 %; 0 switches the enhancer off, more switches it on), Bass width (0..100 %, 0 = mono bass; switches the
width stage on), Bass frequency (40..250 Hz: sets the colour's bass corner and, within their ranges, the preset's
enhancer frequency and width split together). Heard while dragging, saved when let go. The stage switches (ten since the noise reduction) are in
the preset window (client, 2026-10-25; they were on the strips).
**The Volume faders** (client, 2026-11-17: "make an output gain volume control on the main page, a graphically nice
slider that fits the main page", then "split the fader into a left (L) and a right (R) slider, and a link check box to
move them independently or not"; asked whether they belong with the deck or with the loudness preset: "with the
deck"; then "Volume, and volume must go from max to min - no audio"): in the meter panel between the Out bars' LUFS
scale and the stage rows, two custom-drawn faders titled "Volume" - dark slots, caps of brushed metal with their
letter, the values above - and under them the panel's own Link check box (on by default) and the deck's Mono box
(the mono row in 3; 2026-11-17, from the Setup window). Linked, one narrow fader for both (client, 2026-11-19:
"with Link checked show one narrow fader"; the column 56 px instead of 82, the stage rows move up to it): one slot, a
cap marked "LR" at the louder channel, the value of that one above, and - when the two differ - a blue mark across
the slot at the other's place; a drag, the wheel and a double-click act on the louder one and move the other as far
(`faderAt` hands the louder index; `View::single`). The range: 0 dB (the top,
the most) down to -60 dB, then off (silence: the bottom 4 % of the travel; `kVolumeOffDb`, written "off"). The scale
is a mixer fader's, piecewise linear in position (`kVolumeLaw`, `volumePosition` / `volumeAtPosition` in params.h): 0 at the top, -5 at 85 %, -10 at 70 %,
-20 at 48 %, -30 at 30 %, -40 at 18 %, -60 at 8 % - a linear dB scale down to -60 left the usable top a few pixels;
values in steps of 0.5 dB down to -20, 1 dB to -40, 2 dB below (`clampVolume`, `volumeUp` / `volumeDown`, params.h).
Linked, the other cap moves as far along its slot, each held at the ends (`linkedVolumes`; a difference stays until one reaches an
end; both drawn down are off - a rule that kept the dB difference stopped the louder one above off); a drag, a click
in a slot (the cap jumps there), the mouse wheel (a step per notch), a double-click (0 dB; linked: both). The deck's own volume
(`DeckSettings::gainL` / `gainR` / `gainLink`, `[Decks] GainLA=` ...; `DeckControl::gainL` / `gainR`): the preset's
output gain times `volumeFactor` (0 when off) after the limiter, one factor per channel with a 40 ms one-pole
(`kFaderGlideS`; 5 ms until the Windows volume keys moved them - each press was heard as a step), only down; another
sound leaves it; the bypass gets the faders alone (`DeckConfig::volumeL` / `volumeR`, the same glide; until 0.1.455
bypass left them out and a bypassed deck played at full level whatever the faders or the volume keys said; at 0 dB the
bypass stays bit-exact). Followed, the Windows volume moves them (client,
2026-11-17: "the Windows volume changes the DJAP volume fader"; 8, Windows volume). Heard while dragging (`kMeterGainMoved`), saved when
let go (`kMeterGainSet`). A first version (the same day) was one fader on the preset's Output gain: it moved with the
sound and changed shipped presets - the client chose the deck. The plug-in's window has the same faders: the
instance's own (`Plugin::setFaders`, `PluginSlot::gainL` ... in `[Plugin]`, as its other choices; not host parameters,
not shared with linked instances - as Bypass). The meter panel (client, 2026-10-25: "only IN L/R and OUT L/R, a dB and a LUFS scale; the R button is not
needed"): LED bars In L / R (sample peak, dBFS, after the preset's input gain - client: "the input slider should move the In bar"; shown by adding the gain to the measurement, which stays the deck's raw input for the offline report) and Out L / R (true peak, dBTP), segments of 5 px lit up to the
value, unlit ones dark in their zone's colour (input: amber from -6, red from -1 dBFS; output: amber in the last
3 dB under the ceiling, red over it) and a peak-hold LED for 1.5 s; across each pair the momentary loudness (white)
and the target (yellow); across In the preset's input gain (blue; client, 2026-10-30: "a line at the In meter for the
input gain that is set"), across Out the limiter's ceiling (red, 2 px across the pair; its value in dBTP under the
Limiter row - client, 2026-10-30: "at the output it is not quite clear where the limiter is set"); one axis -40..+3 with a dB scale on the left and a LUFS scale on the right; the gain of each stage (a click on a row opens the preset window on that stage's tab, a click on the In bars the General tab, on the Out bars the Limiter tab - client 2026-10-25; leveller up / down over
its range, compressor / de-esser / clipper / limiter reduction 0..12 dB, the noise reduction's most reduced band
0..24 dB (a row after the leveller, 2026-10-29: the panel one row taller); the density row was removed 2026-10-26 - the density
bands are lines in the spectrum) and the
spectrum; the two lines of numbers (M, S, I, LRA, max true peak, state) were removed at the client's request
(2026-10-25) to give the spectrum room. No menu bar (2026-10-25): a right-click opens Setup / Shutdown.
Status bar (client, 2026-10-27): the Windows volume and the program's CPU use (process time against wall time and
logical processors, over a second - as Task Manager shows it); then, only when present, a device error, a start being
retried, a failed save or a new version. The audio's state (devices, rate, latency, drift, health) is in the Setup
window, which also shows the retried start and a failed save. Per-monitor DPI aware. Every change is heard and
saved at once.

Graphs (client, 2026-10-25). In each meter panel, under the stage rows: the spectrum of the deck's input
(original, orange) and output (processed, turquoise), 20 Hz - 20 kHz on a log scale, 0 .. -96 dB (quieter is not drawn: the line leaves the graph at the bottom - client,
2026-10-27, asked about the highs of a dull recording, kept it so rather than -120 dB or a bent scale), with the
density splits and band numbers and each band's gain now (client, 2026-10-26: the density row went into the
spectrum, which got its room; the band lines in the density colour, like its label, splits and numbers - client,
2026-10-27; first lifted blue, turned down red; a line per band at its gain - of the strip, shade and lines first offered, the client kept only the lines;
the same in the spectrum window; `spectrumdraw.*` draws both).
Spectrum window (client, 2026-10-26: "all together in a separate, big spectrum graph"; `spectrumwnd.*`, a click on
a meter panel's spectrum, WM_COMMAND 105 in GUI tests): one deck's spectrum (left scale), the density bands, and the
deck's colour as an EQ curve (right scale, +-12 dB - client, 2026-10-26: "the scale is not quite right": the two
scales now share their grid, 8 lines of 12 dB on the left, 8 steps of 3 dB on the right, a label on each; `colourCurveDb` / `colourSectionDb` in `colour.*`, the
processing's own section designs, checked against it to 0.01 dB in `colour_test`): thick = now, with the auto
tone's correction (sent in the meter records, `MeterRecord::autoToneDb`), dashed = without it, thin = each section;
the sub bass's range shaded. A point per tone section in use (bass, low, low-mid, body, mid, upper-mid, presence,
high, treble, air - four to ten: 3.3 "Points per band count", "The EQ's own count") is dragged in the
parameters' own steps (`paramPositionOf` / `paramValueAt`): x = frequency, y = gain; a double-click sets the gain
to 0 dB; it edits the deck's colour preset like the colour window (heard at once, saved on release). Deck A / B
buttons with two decks; Loudness and Colour lists (client, 2026-10-26: as the main window's lists, both decks when
linked); the four bass sliders in a second row (client, 2026-10-26; `bassctl.*` holds their rule for both
windows: positions, texts, what a position changes), and two of them in the graph (client, 2026-10-26: "something
to drag in the graph"): the colour's bass point drives the sliders' Bass level and Bass frequency (all three
frequencies, as the slider); a bass zone with two bars for the enhancer and the width was tried and removed again
(client, same day: "remove these two"); a read-out of the frequency, levels and colour under the mouse
(on the graph's title row). Client, 2026-10-26 ("make
the tone bands equal to the density bands"; chosen over replacing the colour's sections by per-band gains, which
would tie a colour to a preset's band layout): a handle per density band - its fixed gain (Band N gain, -12..+12 dB)
on the EQ scale over exactly the band's range - dragged up and down (the deck's preset; double-click 0 dB); and
"Snap to bands" (`[Window] SnapToBands`): a dragged colour point within 10 px of a split (and the split within the
section's frequency range) takes the split's frequency exactly - and since 2026-12-04 (client: "couple them, also when
I change the number of bands in the MB Compressor - everything must be dynamic") the two stay coupled: a point whose
frequency is a used split's (within 0.5 %) moves with it, in every window, by one rule (`applyCoupled` in params.h,
`settings_test` "coupled"): the point moved - the spectrum window, the Tone tab, the bass frequency slider - takes its
split along (the split rules may stop it; the point stays on it); a split moved - the MB Compressor tab, or pushed by a
neighbour - takes its point along; a new band count loads that count's default splits and puts each coupled point on
the new split nearest to its old one; a split out of the point's range lets it go. The loudness preset and the EQ
both change (each used by more sounds, which change along - the client's choice, told before). Called by
`EditWindow::setValue` (when the window shows the deck's own preset; the other window follows through
`onOtherChanged` / `valuesChanged`), `SettingsSpectrum::set`, `bass::apply`, and the plug-in's `Spectrum::set` (its
own values; `Plugin::setSnapToBands` gives its loudness and EQ windows the spectrum window's switch). The earlier
design note above ("would tie a colour to a preset's band layout") is the reason it is only with Snap to bands on. Reset preset / Reset colour buttons (client,
2026-10-26): `Settings::resetPreset` of the deck's preset or colour, after the same question as the preset window's. The plug-in's meter panel
shows the bands the same way (lines); a click on its spectrum opens the Density tab.
The meter panel's spectrum: 4096-point FFT, Hann window, a frame every 2048 samples, power averaged over
0.3 s (the spectrum window's "Averaging" list - client, 2026-11-05: "is there a delay on the lines' refresh?", then
"make the averaging settable in the big spectrum window": none, 0.1, 0.2, 0.3, 0.5, 1 or 2 s, `[Window]
SpectrumAverage` for the program's decks and `PluginSpectrumAverage` for the plug-in, merged three-way as the scopes;
the meter panels follow it, the analysers are shared), shown at 256 log-spaced points (the loudest bin in a point's band; interpolated where the bins are wider
than the points, below about 300 Hz). A sine of amplitude A reads 20 log10(A) dB (on a bin; up to 1.42 dB less
between bins). The Analysis button ("Graphs" until 0.1.263) left of Bypass in each strip (client, 2026-10-25; it replaced the View menu) opens a window with a row per deck - first the signal chain (client, 2026-10-25:
"for every step a bar, to see whether a step does anything; begin and end with an input / output volume bar"): a
row per step in chain order - Input, Leveller (with the input gain), Noise, Colour, Compressor, Density, Bass enhancer,
Exciter, De-esser, Stereo width, Soft clipper, Limiter, Output gain, Output - each with a lamp (lit at 0.1 dB or
more; turquoise up, orange down) and a bar against a scale, no numbers (client: "scale on the bars", then "remove
the numbers"); "off" in the bar of a step that is off. The scale (-12 -6 -1 0 +1 +6 +12 dB; -40..0 for input and
output) goes under every bar when the rows have room, else once above and once below the panel; numbers that would
touch are left out. A click on a row (hand pointer) opens that step's settings (client, 2026-10-25): the deck's preset
window on the stage's tab (Input, Output gain, Output: General), the colour window for Colour. A Noise row after the
Leveller (2026-10-29) shows the noise reduction's most reduced band. Input and output show
the momentary loudness as a bar (-40..0 LUFS) and the peak as a white mark
on the same axis (input: sample peak dBFS, output: true peak dBTP, both held and falling 20 dB/s); the output's
target in yellow. Noise reduction, compressor, de-esser, clipper and limiter show
their own gain reduction (their level change would hide it: make-up, the clipper's drive); the other steps the
level after the step against the level before it (`MeterRecord::chain`, sums of L^2 + R^2 at 13 points of the chain
per 10 ms record, averaged over 0.4 s in the GUI), on a square-root scale (0.5 dB visible, 12 dB full). Cost: about
+0.06 % of one core for two decks (`deck_test --cpu`: 3.09 -> 3.15 %). Then the compressor's static curve for the
preset (output against input, LU to the target, 1:1 dashed) with the detector's level now as a white dot and its last 3 s as amber dots fading with age (client: "the dots in
the compressor output"; a point per GUI refresh, 20 Hz, kept while the window is closed); the last 60 s
of momentary loudness of input and output in LU to the target; the last 60 s of the leveller, compressor and
density (mean of the bands) gains and, in pink, the noise reduction's most reduced band (client, 2026-10-29: "can the
noise be made visible in the analysis window too"; `DeckAnalysis::Point::noise`); in a row tall enough for two of
its squares (one deck: one channel, the plug-in) the compressor's curve and the goniometer stand one above the other
in one column (client, 2026-10-29: "put the compressor and the stereo graph under each other"), the histories and the
scope taking the width; a scope of the last 2 s (client, 2026-10-27: "an oscilloscope of L and R to
check for clipping, of the input and the output, chosen with a right-click"; then "the sines are too close
together": 1 / 5 / 10 / 20 / 50 / 200 ms of the samples themselves - 50 by default; under 1 sample per pixel a line
through the samples - ending at the newest rising zero crossing of the left channel within the last 50 ms (at least
the span), or 2 s as buckets (the choice per deck kept in `[Window]` `ScopeA` / `ScopeB`, the plug-in's in
`PluginScope` - client, 2026-11-05: "save this value"; merged three-way by `saveMerged`, so the program and the plug-in
keep each other's); `WaveScope` in monitor.h keeps the last 32768 frames and 400 buckets of 2 s with
each channel's lowest / highest sample and the samples at |x| >= 0.9999; linear -1 .. +1, red where they clipped, the
limiter's ceiling for the output; the clip count always over 2 s); a goniometer of the output's last 43 ms (mono vertical, L / R on the
diagonals) with, in the same panel right under it (client: "the three values in the same stereo graph, not
taller"), bars for the output's correlation (0.3 s) and the input's and output's width (side level against mid
level, 0 % = mono). History points every 0.1 s; every start of the audio clears it.

Placement (`src/app/placement.*`). Remembered windows (client, 2026-10-26, replacing "dialogs in the middle of the
application" of 2026-10-25: "when no position is known: centre in the middle of the screen; after that remember every
change of every window - position and size - and write it into the ini file"): the main, Setup, loudness, colour,
analysis, spectrum and About windows each have a line in `[Window]` (`Main=x,y,width,height,maximised`, screen
pixels, the normal rectangle). A window opens at its line's place - with its size when it can be resized - if its
title bar is still on a monitor; else, and without a line, centred on the work area of its owner's monitor (the main
monitor for the main window). Every move, resize, maximise or restore is written at once (a drag once, when it ends;
a subclass of the window watches `WM_EXITSIZEMOVE` and `WM_WINDOWPOSCHANGED`); hiding or minimising is not a change. A
window last maximised opens maximised. The main window's `X` / `Y` of earlier versions become its place. The
plug-in's windows (client, 2026-10-29: "the plug-in does not remember all the windows' places and sizes"; they were
only centred) are remembered the same way under names of their own - `PluginSpectrum`, `PluginAnalysis`,
`PluginLoudness`, `PluginColour`, `PluginSetup`, `PluginAbout` - in one store per DLL while a window of it is open,
saved as a guest: `Settings::saveMerged` merges the places per window (a window the writer moved is written, every
other line stays), so the program and the plug-ins keep each other's places; the loader reads every place line of
`[Window]` (it read a fixed list of the program's names, so `PluginAbout` was never read back). A plug-in's remembered
place counts only on its owner's monitor - the DJ program's screen - else the window is centred there
(`setStore(..., ownersScreen)`; client, 2026-12-12). The plug-in's own window is the DJ software's frame, which the
client's DJ program opens where it likes, also on another screen than its own (client, 2026-12-12: "it opens outside
the main screen where VDJ runs, so I cannot adjust it - let it always open in the middle of the screen where VDJ
runs", then "make it work with several monitors too", and with 0.1.485, whose window went to the middle of the
monitor beside a DJ program that did not fill it: "both decks side by side in the middle of the VDJ application
window"; his DJ computer has one 1920 x 1080 screen). When that frame is first shown, the plug-in moves it - never
sizes it - to its seat in the middle of the DJ program's main window (`PluginView::followFrame` / `placeFrame`,
`placement::frameSpot`): the instances loaded in the process (`Plugin::slotsInUse`, by number: deck 1, deck 2, ...)
have a seat each in one row of windows of this frame's size, side by side, centred on the part of the DJ program's
main window that lies on its monitor's work area (centred in height too) and pushed into that work area; a row wider
than the screen is squeezed onto it, the windows then overlap. The seats do not depend on which window opens first,
so an open window never moves when the other opens; with one instance loaded its window is in the middle. The DJ
program's main window (client, 2026-12-12: "the best way is to find out on which monitor VDJ runs"; `programWindow`
in pluginview.cpp): the window the frame belongs to (its root owner); else the window that was in front when the
plug-in's window was attached (where the user clicked to open it), taken to its root owner; else the process's
front-most top-level window that is shown, has no owner, has a taskbar button and does not keep itself on top
(`placement::programWindowOf` - not the largest window, which with a second screen can be the DJ program's video
output, often kept on top); without one, the middle of the work area of the monitor under the mouse. When the seat
covers another deck's window open at that moment (the user moved it there), the frame goes beside that one at the
same height - a higher slot to its right, a lower one to its left, the other side when that covers more, pushed into
the work area - the place that covers the least. Every opening is placed anew; nothing is kept (until 0.1.479 the frame went back to
`PluginWindow1`, `PluginWindow2`, ..., wherever that was - also on a screen the client could not reach; those lines
stay unread in old files). On a monitor of another scale the plug-in's window takes that scale's size and asks the
host to fit its frame (`WM_DPICHANGED_AFTERPARENT`, `resizeView`); for a second after the move a new frame size
places it in the middle again. No subclass on the host's window (the DLL may be unloaded while it lives on), and only
a frame little larger than the plug-in's window (at most 100 x 200 px more at 96 DPI): a host that shows the plug-in
inside its main window is never moved. `placement_test` checks the rule's geometry (other monitors, too large, the
DJ program on part of a wide screen, near its edge, the client's full HD screen at 100 %, a laptop at 125 %, a narrow
screen, three decks and a gap in the numbers, a window moved onto a seat) and the choice of the main window (a video
output kept on top, a tool window, a dialog, a hidden one, the plug-in's own); `plugin_test --frames` (not in
`run_tests.ps1`: it shows a few small windows for about five seconds) opens two frames around a host window near its
screen's top left - side by side in that window's middle -, moves, closes and opens them again, and one without an
owner: alone in the middle of the host window it finds. The plug-in's spectrum and analysis windows name their deck in the title bar ("Spectrum:
DJAP Deck 1", "Analysis: DJAP Deck 2"; in 0.1.272 also the loudness preset and colour, which the window's lists show - client, 2026-10-30; `AnalysisSource::windowTitle`,
the plug-in's `deckName` from its instance number); the loudness and colour windows likewise: "Settings Loudness: DJAP
Deck 1", "Settings Colour: DJAP Deck 1" (client: the preset's name in the title is superfluous; `EditWindow::setWindowTitle`, the
program keeps "Loudness: <preset>"); `--frames` checks the four titles of instance 2. The name prompt and every message box
stay centred on the window that asks (a CBT hook moves the box), kept inside that monitor's work area; while the
main window is minimised or in the notification area its normal position counts.

Look (client, 2026-10-25: "a brushed aluminium background, a random brushed pattern, and 3D buttons"): the main,
preset and Audio windows stand on brushed aluminium (`src/app/theme.*`) - a slightly warm grey (darker at the
client's request: about 152 / 150 / 145 on average, the client's sample), a lighter-to-darker vertical gradient with
a soft sheen in the middle, under a random pattern of fine horizontal strokes (a 1024 x 512 tile from a fixed seed:
per-row grain, strokes of random place, length 16-600 px and strength, soft ends, smeared along the rows; it wraps
without a seam). Each window renders its client area once per size; labels, check boxes and sliders get the same
bitmap as an aligned pattern brush, so the strokes run on behind them. Push buttons are owner-drawn 3D buttons (dark
metal face with a highlight on the upper edge and a shadow below; lighter while the mouse is over them; pushed in
while pressed; Bypass green "Bypass Off" or red "Bypass On" (`theme::setBypass`), About green with an update; grey when disabled; a dotted ring for the keyboard focus). The meter
panels, the analysis graphs and the small name prompt keep their own look. Fields are a light grey in the metal's
tint instead of white (client, 2026-10-25): edit fields and lists through their colour messages, the drop-down
lists and the preset window's tabs drawn by the program (rounded tabs, the chosen one joined to a line under the
strip).

Deck colours (client, 2026-12-12, with the plug-in's two windows over the DJ program: "deck 1 a blue and deck 2 a
red background, the same as the VDJ decks", "keep a strong contrast with the title text"; asked which windows: "all
windows of a deck"): the title bar of every window of one deck in the DJ program's deck colour - deck 1 / A
RGB(21, 108, 137), deck 2 / B RGB(172, 47, 55), measured on the DJ program's deck effect slots in the client's
screenshot - with white text (5.9 : 1 and 6.6 : 1; black would give 3.5 and 3.2) and the border in the same colour.
`theme::setDeckColour(hwnd, deck)`: Windows 11's DWM attributes `DWMWA_CAPTION_COLOR`, `DWMWA_TEXT_COLOR`,
`DWMWA_BORDER_COLOR`; deck 0 blue, 1 red, any other `DWMWA_COLOR_DEFAULT`; true when Windows took all three (before
build 22000 the call fails and the title bar stays). Drawing the title bar ourselves (WM_NCPAINT, a custom frame) was
not chosen: the caption buttons, snap layouts and scales redone, and impossible for the host's frame. Program: the
Sound, loudness, EQ and spectrum windows by the deck they show (one window serves both decks: set at every `show`,
the spectrum window with its title, and at every `refresh` - Setup can change the deck count while they are open),
only with two decks; the main window, the analysis window (both decks' rows),
Setup, Health, About and the name prompt keep Windows' colours. Plug-in: its number - 1 (`PluginView::titleDeck`, the
same number as its seat): the host's frame around it (in `followFrame`, once it is the plug-in's own; only its DWM
colours change, and Windows' own come back in `teardown` when the view leaves it - only a frame it coloured,
`coloured_`) and its Sound, loudness, EQ, spectrum and analysis windows (`setTitleDeck`, `SpectrumSource::titleDeck`,
`AnalysisSource::titleDeck`); a third or fourth plug-in leaves the host's frame as it is (a colour the host set
stays), and its windows, Setup and About have Windows' colours (`theme::deckCaption` / `deckCaptionText`: decks
other than 0 and 1 get `kWindowsColour`). Tests: `theme_test` (the colours, the contrast, the rule for other decks,
Windows taking them); `plugin_test --frames` reads the frames' and both instances' windows' title bars as they draw
themselves
(`PrintWindow` with `PW_RENDERFULLCONTENT`, in the window's own DPI awareness - read from the screen, another window
sometimes lay over the point; a read that fails is no colour) - blue, red, and after the view left its frame the
colours of a frame that never had a view; a third instance in a frame the host coloured green leaves it green; the
program's windows were read from the screen by GUI tests (deck A / B, the spectrum's A again, one channel, the main
and analysis windows; Setup's deck count changed while the Sound and loudness windows are open).

Icon (client, 2026-10-25: a nice icon in the style of the client's own player): a dark brushed-metal tile with rounded corners, a
round dark dial with a light ring and on it a compressor curve - the input in amber going straight up, the output in
teal bending over at the knee towards the ceiling - and three level bars rising at the top right (teal, teal,
amber). The small sizes (16-32 px: the notification area, title bars) are drawn bolder without the bars.
`tools/make_icon.py` writes `assets/DJAP.ico` (16-256 px; bitmaps below 256, PNG at 256) and the setup's
header images; the program, its windows and the setup use it. It also draws the wide logo `assets/logo.png` (4:1:
the icon and the name - "Audio" dark, "Processor" in teal, engraved - on a light brushed plate, over "Loudness and
dynamics for two decks"). About ("About DJAP..." in the right-click menus of the main window and the notification-area icon - a button in the Setup window until 2026-10-27, client; `aboutwnd.*`, client 2026-10-25: the large logo there, as in the client's
player) shows it at the top on the metal, then the version, what the program does, the settings file (one line,
shortened in the middle), the licence and the ASIO notice, and an OK button; modal.

Notification area (client, 2026-10-25: "the application sits in the system tray"): the program shows its icon
there while it runs; the tooltip says whether the audio runs and each deck's preset (and colour, or "bypass").
Closing or minimising the main window hides it with its own windows (Audio, preset, analysis) and the audio goes
on; the first time a notification says so (`TrayHintShown`). A click on the icon shows the window again; its menu:
Open DJAP, Setup..., Shutdown (client, 2026-10-26: "change Exit into Shutdown"). The right-click menu's Shutdown, the icon's Shutdown, the end of the Windows session and setup
(Restart Manager) really close it, saving as before. Only one program runs on the user's own settings: a second
start shows the first one's window and ends (named mutex `DJAP.Running`, which setup also checks; test runs
with `--ini` or `--simulate` are exempt). At the first start - no audio device chosen yet
(`Settings::audioConfigured`) - the Audio window opens by itself, so after the installation the user sets up the
audio first.

Tooltips (client, 2026-10-25): every control in the main window, the Audio window and the preset window says what
it does when the mouse rests on it (`src/app/tooltips.*`, shown for 30 s, wrapped at 440 px). The meter panel has
one tip per part (each bar, each stage row, the numbers); each row of the preset window shows its full explanation
and range, its reset button the reset value. One switch for all of them (client, 2026-10-26: "an option to turn all
tooltips on or off, in Setup"): the Setup window's "Show tooltips", `[Window] Tooltips` (default on);
`Tooltips::setEnabled` sends TTM_ACTIVATE to every tooltip control of the module and to those made later. The
plug-in reads it from the settings file when it is loaded (it never writes it).

Preset window (`editwnd`, "Edit..." beside a deck's preset choice): the preset choice, Save as / Rename / Delete (own
presets only) / Reset preset (shipped values; for an own preset "Reset to saved": the values it was saved with), and a tab per stage
(client, 2026-10-25: the one long table was hard to read; a stage that is switched off says "(off)" on its tab).
The stage's on / off switch is the first row of its tab, a check box (client, 2026-10-25: it was a bar of nine
buttons above the tabs). Each tab has a row per parameter: name, a
slider, the value (bold when it differs from its reset value; a value can be typed and taken with Enter or by
leaving the field - a comma counts as the decimal sign, "auto" for make-up, "off" for the side-chain high-pass),
the unit, a small reset button (back to the reset value; enabled only when the value differs, its tooltip names
the reset value) and what it does (the full text and the range in the row's tooltip). Switches (the stage's own,
catch-up) are check boxes with a reset button too. Under a tab's rows a short text says what the stage does to
the sound and what more or less of its values sounds like (client, 2026-10-25; `kStageSound` in `editwnd.cpp`).
A tab whose stage holds a value that differs from its reset value is drawn in orange instead of grey (client,
2026-11-14: "give a tab whose settings are not the default ones another colour, in loudness and EQ"): the same test
as a row's bold (`referenceValues`), over the values the tab shows (`visible`: not the splits and band gains of bands
not in use), also those set in its graphs; `EditWindow::markTabs` after every change, the mark in the tab's item data
(`theme::setTabMarked`, TCIF_PARAM), drawn by the tab control's own paint.
Every text wraps (client, 2026-10-26: "make all text lines wrappable" - the note was cut off with "..."): the
description and the note under the choice, each row's name and what it does (a row grows with its longest text),
the stage's effect on the sound. Smallest size (client, 2026-10-26, as for the main window): 800 px wide at 96 DPI,
and as high as the tallest tab with all its texts needs at the window's width (`EditWindow::place` measures without
moving; `WM_WINDOWPOSCHANGING` raises a smaller height, so a narrower window, whose texts take more lines, gets
taller), never more than the monitor's work area; a window too small after a change (more density bands) grows.
Under the preset (or colour) choice a line says what the chosen one does to the sound (client, 2026-10-25): a
description per shipped preset and colour (`kShippedSound`), plus "Some values are changed" when they differ from
the shipped ones; an own preset or colour gets a summary of its values (target and stages on; tone gains, auto
tone, sub bass, contour). Sliders move in the parameter's steps; times and frequencies that span a
factor of 8 or more (density splits, releases, attacks) move on a log scale (300 positions, rounded to the step);
make-up has "auto" and the side-chain high-pass "off" at the left end. A change is heard at once; a dragged slider
is saved when it is let go. Values outside the range are clamped, text that is no value gives a warning. Only the
splits and band gains of the
band count in use are listed; a new band count brings its default splits; a split change keeps the splits in
order (>= 1.25x apart). Reset values of splits are the default splits of the band count in use (an own preset:
the splits it was saved with while it has the band count it was saved with, and they come back with that count's
reset). "Save as" moves
the deck the window was opened from to the new preset; deleting a preset moves its decks to Medium. The colour
window (`editwnd` with the colour kind, "Edit..." beside the colour choice) is the same window for colours: no stage switches, and
deleting a colour moves its decks to Neutral.

The Compressor tab's graphs (`compgraph.*`; client, 2026-11-13: "turn these sliders into a graphical view, so it is
clearer what they do to the audio - maybe the live audio in the background", then "build them all, as compact as
possible so they fit in the compressor screen, sizable", "the make-up too"): one custom-drawn child window between
the tab's rows and the text under them, five panels - the curve (in against out, LU to the level the threshold is
relative to, -30 .. +18: the threshold goes to +15; the knee as a band, the make-up in the curve's height, a histogram
of the last 5 s of the compressor's level, a trail of the last 0.5 s and the working point with its reduction), the
attack (a hit 10 dB over the threshold, its first 150 ms, in against out), the release (the gain after that hit,
1.1 s), the level and the reduction of the last 4 s, and the side chain (the deck's input spectrum and that spectrum
through the side chain's high-pass, the filter's curve over it). Six round marks are dragged with the mouse:
threshold, ratio (the ratio that brings the curve's right end to the mouse, found by bisection) and make-up (under 0:
auto) on the curve, attack, release, and the high-pass's corner (left of 34 Hz: off); a mark's value goes on one of
its slider's positions and through the window's own `setValue` (heard at once, saved when the button is let go). The
live data: `DeckAnalysis::comp`, a ring of the compressor's detector level and reduction per meter record (10 ms,
5 s; the 0.1 s history was too coarse), and the spectrum the meter panel uses, through the analysis window's
`AnalysisSource` - so the plug-in's loudness window has them too (its view hands the source to the plug-in's
editors). Size: at least 132 px high (it never makes the window taller: the MB Compressor tab is the tallest), and
whatever the window has left under the rows, which stay at 26 px there; a strip more than 1.9 times as tall as a
panel is wide (a narrow window) gets two rows - curve, attack, release above, the two live ones below. Drawing: what
does not move with the audio is drawn once (GDI+, anti-aliased) into a bitmap and again only when a value, the size
or the DPI changes; each refresh (the owner's timer, 20 Hz) copies it and draws the live parts - the large areas as
plain GDI polygons in colours blended beforehand. Drawn whole at every refresh the strip took 24 % of a processor
core (27.8 % against 3.8 % with another tab in front, measured on a test instance); now it is within the noise of that
measurement (6.6 % against 6.9 %). No tempo is known, so the release graph has no "next beat" line (the sketch had
one). A tooltip per panel says what it shows.

The attack and the release have no row on the tab (client, 2026-11-13, with a picture of the two rows: "the attack
and release slider can go, make a small reset icon in the graph"): `EditWindow::shownOn` leaves out the parameters
of `CompressorGraphs::resetParam`, and their graphs carry what the rows had. Setting: the mark (on the slider's
positions, as before) and the mouse wheel over the graph - one notch is the parameter's own step, 1 ms and 10 ms,
not a slider position: on these logarithmic scales a position often is the same value (200 ms + 1 position is still
200 ms), and at the long end a position skips values. That wheel is the fine control the slider's arrow keys were;
a typed value is no longer possible for these two (the wheel reaches every value). Reset: the rows' arrow, small, in
the title line's right corner of each of the two panels - lit when the value differs from its reset value
(`setValues` gets the reset values: the shipped ones, or what an own preset was saved with), a click (button down
and up on it) sets it back and saves; the hand cursor over a lit one. Tooltips: the strip's rectangles do not
overlap (the tooltip control keeps the tool the mouse is in), so a panel with an icon is two rectangles around the
icon's own, whose text names the reset value and comes from the window (`EditWindow::updateGraphs`,
`Tooltips::addRect` again = a new text). `setValue` now ends in `updateGraphs`: until then the graphs followed a
typed value, a reset and a dragged mark, but not a dragged slider (0.1.338).

The threshold, the ratio and the make-up followed (client, the same day, with a picture of the three rows: "these
three sliders are in the curve graph, they can go too; make-up: a horizontal line in the graph; ratio: a horizontal
line in the graph; give all three the same name in the graph and a reset icon"). The tab keeps three rows: the
switch, the knee (a band in the curve, not something to take hold of) and the side-chain high-pass. In the curve
each of the three is a dashed line through its mark: the threshold upright (as it was), the ratio level through the
curve's loud end (the level an input of +17 LU comes out at: lower = a higher ratio, found by bisection as before),
the make-up level through the curve's quiet end (-25 LU in, under any knee: the make-up lifts that end and the whole
curve with it; under 0 = auto, as the slider's first position). A line is taken anywhere along it (`lineAt`, within
5 px; a mark first, the threshold's line first where two cross) and carries its name at the end away from its mark.
The curve's panel has a legend of three lines - the same names, the values, a reset icon each - beside the square
plot or above it (then as wide as the panel, its icons in the panel's right corner like the attack's), whichever
leaves the larger square (`layoutPanels`, from the small font's measured widths). The wheel over a line of the
legend is one slider position - one step on these linear scales: 0.5 LU, 0.1, 0.5 dB, the make-up's first being
auto; over the curve itself the wheel does nothing (it could mean any of three). The strip is at least 196 px high
now (the curve under its legend) and, with five rows gone, usually tall enough for two rows of panels at the
window's default size (from 2 x 130 px). Tooltips: 17 rectangles that do not overlap - the curve's panel is three
around its legend, a legend line has the text its row had (what the value does, its range), an icon names its
reset value.

And the last two (client, the same day, with a picture of the Knee and Side-chain high-pass rows: "remove these two
as well and integrate them in the graph. Let the side chain graph run to 1 k instead of 10 k"). The tab now has the
stage's switch alone; all seven values are set in the graphs. The knee was the curve's shaded band already: the band
got thin edges and a mark at the top of its right edge (on the threshold's line when the knee is 0, so it can still
be taken there), dragged left / right - the knee is twice the distance to the threshold, so either edge of the band
does the same - and a fourth line in the legend (Threshold, Ratio, Knee, Make-up: the rows' order). At the plot's top
the threshold's name now stands left of its line and the knee's right of its mark. The side-chain high-pass had its
graph and its mark: the graph's title became the value's name, it got the reset icon in its corner (like the
attack's and the release's) and the wheel anywhere over it (one slider position = 5 Hz, the first = off). Its
frequency axis ends at 1 kHz instead of 16 kHz - the high-pass goes to 200 Hz, so the bass it is about gets the
width (grid at 50, 100, 200, 500 Hz). The strip is at least 214 px high (four legend lines); 21 tooltip rectangles.

Then the curve went into the level graph (client, the same day: "can the curve graph be integrated in the Level and
reduction graph?"; a sketch with the two side by side in one panel - "not beside each other but in each other, give
an example"; a second sketch - "yes build this one, with: ratio text left of the mark, threshold text left of the
mark, make-up text right of the mark"; while it was built: "the side chain graph can be narrower", then "make the
attack, release and side chain windows equally wide"). Four panels are left. **Level and curve**: one plot whose
vertical axis is the level (LU to the level the threshold is relative to, -30 .. +18) for both pictures in it -
behind, the last 4 s over the plot's whole width (level in as a grey area, level out as a thin line, the reduction
from the top), dimmed; in front, the curve (level in to the right over the same width, so it is stretched, not
square: the price of one plot). On that shared axis the four values are level lines across both: the threshold
(music above it is compressed; its mark where the line crosses the 1:1 diagonal, the input level at which the curve
bends), the knee's band around it (mark on its upper edge at the left; on the threshold's line at 0), the ratio
through the curve's loud end and the make-up through its quiet end, as before. All four are dragged up / down, by
the mark or anywhere along the line; the upright threshold line and the left / right drag are gone. The names stand
at the lines beside the marks as the client asked - the threshold's and the ratio's left of the mark on the line,
the make-up's right of its mark under the line (above it the curve rises through the text), the knee's right of its
mark. The white dot of "now" is joined to the newest music at the right edge by a thin dotted line; the histogram
of levels is gone (the level behind shows it). The legend moved into the panel's header - on the title's line
between the title and the reduction's number, or in columns under the title when that does not fit - off the
graph. Layout: this panel across the top (58 % of the height) with attack, release and side chain under it,
equally wide; all four side by side (2.2 : 1 : 1 : 1) when the strip is too low for two rows or so wide that the
top panel would be wider than 4.6 times its height. Drawing: the curve is still but lies over what moves, so the
"still bitmap, live parts on top" order no longer held; drawn with GDI+ at every refresh its long dashed and dotted
anti-aliased lines took 29 % of a processor core (measured, test instance). It now has a layer of its own - a 32-bit
premultiplied DIB that GDI+ draws when a value, the size or the DPI changes (`renderCurve`) and `GdiAlphaBlend`
lays over the level at every refresh: 5 % (the whole test instance, default size), as before the merge. 20 tooltip
rectangles.

The MB Compressor tab went the same way (client, the same day, with a picture of its sixteen rows: "can a similar
graph be made for the MB Compressor? No sliders, everything in the graph. Give examples"; two sketches; "yes, build
it"). What the two tabs share became a base, `graphstrip.*` (`GraphStrip`): the window, the fonts, the still bitmap
and the layer with transparency, the marks, the reset icons, the steppers, the legends, the layout of four panels,
the attack and release graphs, the mouse and the wheel; a strip says what its panels are, draws them and says what
a dragged mark means (`compgraph.*`: `CompressorGraphs`, `mbgraph.*`: `MbGraphs`). The edit window holds both
(`strips()`), shows the one of the tab in front, leaves out the rows of the parameters a strip owns and gives the
tooltips their texts (a strip's own for a panel; for a parameter what its row said, for a reset icon the value it
goes back to). A reset icon goes through the window's `resetParam`, so the number of bands of an own preset comes
back with the splits it was saved with, as the row's button did.
The MB strip's four panels: **Bands** - the deck's input spectrum behind (its own scale), a frequency axis 20 Hz ..
20 kHz and a gain axis -18 .. +18 dB; the splits are upright dashed lines with a mark at the top (left / right; the
window's rule keeps them in order and 1.25x apart and the strip takes the pushed neighbours back while dragging -
`setValues` no longer waits for the drag to end) with its frequency beside the mark - right of the line, else left
of it, between the neighbouring marks and off the other texts; where it does not fit there (splits close together,
a narrow window: client, 2026-12-04, "the labels lie over each other") a line lower, under the marks, where it may
cross a neighbour's line but no text, or lower again - three lines, each as high as a reset icon, so a moved split's
text keeps its icon), each band's fixed gain an orange line with a mark (up / down), and
the band's gain at this moment a thick line with the stretch between the two filled (the stage's dynamic part from
the meters: turned down orange, lifted teal). The number of bands: "Bands 5 - +" in the panel's header (steppers;
the wheel over it). The still lines lie over the moving spectrum: the layer again. **Curve per band** - the stage's
rule drawn as level in against level out, both to the band's own recent level (-26 .. +14 dB): the zone in which
nothing happens shaded between "lift below" and "down above" (upright dashed lines, left / right), the largest lift
as a level line through its mark near the curve's left end (up / down; where the curve begins when the lift is at
its largest there), the amount as the slope outside the zone - a level line through its mark at the curve's right
end (up / down: the ratio that brings the end there, 1:1 .. 4:1 = 0 .. 100 %). The names in the graph (client,
2026-11-13, after seeing it: "'down above' at the bottom, left of its line; 'amount' a level line, its text at the
far left; 'max lift' a level line, its text at the far right" - until 0.1.353 the largest lift was a dotted line
parallel to the diagonal and the amount a mark only; and after seeing 0.1.356, where "down above" stood in the
bottom row with "lift below" a row over it: "'down above' left of the line but all the way up"): "down above" at the
top and "lift below" at the bottom, each left of its line (right of it where it would reach the edge, "lift below"
also where it would reach the largest lift's mark), "Amount" under its line at the far left, "Maximum lift" over
its line at the far right; where two names would meet the level line's name moves clear of the other. An orange
line gives way to a name it would run through (drawn in stretches around the names' rectangles).
A dot per band where it is now: the stage reports a band's gain, not its level, so the dot stands where on the
curve that gain belongs (a band left alone: small, in the middle of the zone) - no change to the audio path for it.
Its legend stands over the graph or in a column beside it, whichever leaves the square larger. **Attack**,
**Release** - the Compressor's graphs with the MB values (a hit 10 dB over "down above"; 300 ms and 2 s wide).
Reset icons: fixed ones for the number of bands, the curve's four and the attack and release; a split or a band
gain - up to thirteen - gets one beside its value in the graph when it differs from its reset value (no legend
could hold them; these have no tooltip of their own, they lie in the graph). The wheel: the gain of the band under
the pointer or the split the pointer is on; a split steps to the next value its slider has (one position of its
logarithmic scale often is the same value). 21 tooltip rectangles. Not built: a value typed in (as on the Compressor
tab).

The Leveller tab followed (client, the same day: "make the same for the leveller"; and while it was being built: "use
horizontal and vertical lines here too"): `levgraph.*` (`LevellerGraphs`), the tab keeps its switch alone. **Level and
gain** - the last 30 s of the deck from the 0.1 s history (`DeckAnalysis::history`), all in dB to the level the chain
brings the output to (target + input gain + output gain): grey the output's momentary loudness with the leveller's
gain taken out (the music as it would come out without the leveller - what the leveller's detector measures), orange
the gain itself around the target's line (so grey + orange = what comes out, and the gain mirrors the music), a line
for the 3 s average of what comes out, and the gain now as a number ("quiet" before it: `mfQuiet`). Five values are
lines in it: the range's two level lines (either sets it), the window's band around the target (either edge, or its
mark), the hold line under the target (shaded under it), "after silence" as a level line on the gain's scale (dragged
under the target's line: hold - its mark then stands 2 dB under the target, without a line), and the quiet wait as an
upright line that long before "now" (the time axis is the history's), with a thick stretch on the hold line. The
hold line is compared with the output here, the stage compares its own output's level: close, not the same.
"After silence" at the top (12 dB) and the range's upper line lie on each other, and the one whose mark and
name are nearer is taken (left / right of the middle between the marks). At its default, hold, its mark stands under
the target and there is no line. Names at the lines, lines give way to names
(`GraphStrip::lineAround`, moved there from the MB strip); a legend of five in the header (`Legend::kMax` 6; five
that do not fit on one line go three and two). **Attack**, **Release**, **Speed** - the leveller's gain moves at a
steady number of dB per second, so the graphs are ramps, not the compressor's exponentials: an example difference
(10 dB too loud, 10 dB too soft; for the speed 3 dB too loud - not yet "clearly" too loud, which is more than 3 dB)
closing at max(10 / attack, speed) dB/s, at max(10 / release, speed) and at the speed, on one logarithmic time axis
0.15 .. 40 s (the times span 0.2 .. 20 s; the straight ramp is bent by it); the upright line at the time is the
value (the speed: 3 dB / time), taken anywhere along it. Left out of the ramps: the last 0.5 / 1 dB of a fast move
go at the speed. The wheel: over a small graph its value, over a legend item that value; the three times step by
the parameter's step (their sliders are logarithmic). 22 tooltip rectangles. Processor use of the test instance on
this tab: 3 - 6 % of a core.

Values at the names (client, 2026-11-13, with a picture of the Compressor's curve: "put the set values behind the
text in the leveller, compressor and MB compressor"): every name at a line in the three strips carries its value -
"Threshold +2.0 LU", "Range 12.0 dB", "Down above 3.0 dB" - from the same function as the legend's value
(`valueText` per strip), so the two never differ. The rules for where a name stands are unchanged and work with the
longer texts' measured widths (`GraphStrip::textWidth(std::wstring)`); new: the knee's name goes over the
threshold's where the two would meet (a narrow window, a knee of a few dB), "after silence" under its line where it
would meet another name, and in a small curve-per-band graph a name whose text with its value does not fit beside
its line stands alone (the legend beside that graph has the value). The legends stay: they carry the reset icons
and the wheel.

The Noise tab followed (client, the same evening: "make a graphical view of the noise tab too"): `noisegraph.*`
(`NoiseGraphs`), the tab keeps its switch alone. **Bands** - the deck's input spectrum behind (its own scale, as the
MB strip), a frequency axis 20 Hz .. 20 kHz and a level axis -90 .. +6 LU to the working level (the threshold's
scale; the dotted 0 line is called "target", as the threshold's row always said). The three splits are upright dashed
lines with a mark at the top (left / right; the window's `enforceNoiseSplits` keeps them in order and apart), the
threshold a level line with its mark at the left, shaded under it. Each band's level at this moment is a thick line
across the band and what the stage takes off it an orange block under it with the number. Those levels are new in
the meter record: `MeterRecord::noiseIn` - each band's detector level at the record's end (`fastPowerToLufs` of the
bank's `det`, the value the stage compares with its threshold), -120 when the stage does not run - and
`DeckMeters::noiseIn`, the power mean of the records since the last poll. Nothing in the audio path changed for it;
the stage's rule moved into `noiseReductionDb` (deck.h) so that the graph draws the same curve (the same arithmetic
in the same order: the deck stays bit-exact). The number of bands (1 or 4) in the header - with - and + at first, a toggle of two segments 1 | 4 since
2026-11-14 (client: "make this a toggle 1 / 4 bands, no plus and minus"; `GraphStrip::Stepper::choice`: the segment
whose step gives the value now is drawn orange) -, and the legend
of threshold, depth and ratio on that line (in columns under it where it does not fit) - the small curve panel keeps
its height for the curve. **Curve per band** - the gain (up, -48 .. +6 dB) against a band's level (to the right,
-90 .. +6 LU): the threshold an upright line through the bend, the depth the floor's level line, the ratio a level line
through its mark on the slope 5 LU under the threshold (1:1.5 .. 1:10 = -2.5 .. -45 dB; dotted on under the floor
where the depth cuts the slope off first). Where the depth's and the ratio's lines lie on each other the one whose
mark is nearer is taken. A white dot per band: its level and its gain now (the gain lags the level by the attack,
hold and release - shown, not hidden). **Attack** - the band, turned down by the depth, opening when the music comes
back: a one-pole to 0 dB on a logarithmic axis 0.2 .. 100 ms. **Hold and release** - the music stops at the left: flat
for the hold, then a one-pole down by the depth; the axis logarithmic in (ms + 20) up to 5 s, so a hold of 0 sits at
the edge. Both upright lines are taken anywhere; the wheel steps the one nearer the pointer; a legend of the two in
the header. Names carry their values throughout. 22 tooltip rectangles.

Five more tabs followed (client, 2026-11-14: "make these graphical too", after a review that named the De-esser,
Stereo width and Limiter tabs and the EQ window's Tone and Auto tone as the ones where a graph helps; General, Bass
enhancer, Exciter, Soft clipper, Sub bass and Contour keep their sliders - one or two plain values). `GraphStrip` got
`layoutThree` (as `layoutFour`, weights 2 : 1 : 1), marks dragged both ways (`markParam2` / `dragValue2`: an EQ point,
frequency left / right and gain up / down) and a reset icon for two values (`partner`). The EQ window creates the
strips of its own tabs (`EditWindow::stripOfKind`: where a strip's stage's parameters are) and gets the deck's live
audio and the timer like the loudness window, in the program and in the plug-in.
- **De-esser** (`dessgraph.*`, three panels): the high band of the last 4 s - the de-esser's detector level, new in
  the record (`MeterRecord::deEsserIn`, `fastPowerToLufs(dessDet_)`, the scale of its threshold) and in
  `DeckAnalysis::CompPoint` with its reduction - on a -42 .. +6 LU scale with the threshold as a level line and the
  reduction from the top; the reduction curve (4:1 over the threshold, cut off at the maximum, the maximum a level
  line); the frequency: the input spectrum from 1 kHz, what the detector hears (its 4th-order high-pass), the shelf at
  the maximum (dashed) and now (solid), the frequency's mark on the dashed shelf.
- **Stereo width** (`widthgraph.*`, four panels): the width over the frequency - (bass width + width r^4) / (1 + r^4)
  with r = f / split, the deck's in-phase Linkwitz-Riley pair - with the three values as dashed lines (the width right
  of the split, the bass width left of it, the split upright) over the faint input spectrum; the goniometer of input
  and output; side / mid and the correlation of the last 60 s, input and output - new in the 0.1 s history
  (`DeckAnalysis::Point::widthIn / widthOut / corrIn / corrOut`, from the stereo analysers at each point).
- **Limiter** (`limgraph.*`, three panels): the output's true peak per 10 ms and the limiter's reduction
  (`CompPoint::peak`, `limiter`) - the peaks going in drawn as out + reduction, so what was cut shows orange - with the
  ceiling as a level line; the release (`drawRelease`, a 6 dB example); peaks in -> out with the ceiling's second mark
  where the line bends. The look-ahead stays in the Setup window.
- **Tone** (`tonegraph.*`, one panel): the EQ curve over the input (area) and output (line) spectrum - each section
  with `colourSectionDb`, the total thick, the contour grey, the sub bass's range shaded as in the spectrum window, the
  curve with the auto tone's corrections now dashed; four points in the spectrum window's colours dragged both ways; a
  legend of four (name, gain and frequency) whose arrows set a point's gain and frequency back. Since 2026-12-04 a
  point per section in use - four to seven, 3.3 "Points per band count"; since the EQ's own count four to ten - with
  the spectrum window's names and colours
  (`spectrum::nodeName` / `nodeColour`); the legend is measured for all ten once and laid out with those in use, and
  the strip's tooltips stay ten names and ten icons in the points' order (a point out of use: an empty
  rectangle), so the tooltip control's tools keep their numbers. Behind the title the count, "Bands MB (6)" or "8",
  with - and + (`steppers_`), the mouse wheel and a reset icon (`icons_[0]`) - they give one point less or more, and
  the count the MB Compressor gives is MB again (`toneBandsStepped`; client, 2026-12-04, at "MB (6)": "bands +
  springt van 6 naar 4 ipv 7, bands - is grijs" - they stepped the list MB, 4 .. 10 until 0.1.473); the header's
  tooltips are cut around it
  so their number stays the same whether the legend fits on the title's line or not. Then (client, the same
  day, with a picture of the points: "add horizontal and vertical drag lines, and add the values"): through each point
  an upright dashed line over the whole height (marks 4..7, with seven points 7..13, with ten 10..19: the frequency
  alone) and a level one over at most half the way to the nearest other point (marks 8..11, then 14..20, now 20..29:
  the gain alone), taken
  anywhere along them (`lineAt`), giving way to
  the names; each name carries "+3.0 dB 100 Hz", over its point - under it where the top or the name before it is in
  the way. Found with it: a changed value adds "Some values are changed (bold)." to a shipped preset's description,
  whose second line was cut off until the next resize - its height is now measured with that sentence from the start
  (`EditWindow::aboutMeasure_`), so a drag never moves the rows, and an own preset's summary is laid out again when
  the drag ends.
- **Auto tone** (`autograph.*`, four panels): the corrections of the last 60 s per section (`Point::autoTone`) with the
  maximum as level lines (the treble's half dotted); the amount - correction against the song's difference from the
  reference, a slope cut off at the maximum, the mark on its dotted continuation 10 dB out - with the four sections now
  as dots (since phase 2 of the EQ's own count, 3.3: a line and a dot per point in use, in the spectrum window's
  colours, the names under the lines in more rows when the panel is narrow; the half maximum is that of treble and
  air; a dot's height is the summed correction at the point's read frequency per dB of the point's own response there,
  so the shared points lie on the slope) (`MeterRecord::autoToneWant`: the reference minus the song's balance,
  `ColourProcessor::wantDb`); the time
  as a one-pole step response (63 % at the time); the correction now as an EQ curve. The points, their read
  frequencies and the fit are those of the EQ the deck plays (`AutoToneGraphs::played`, `AnalysisSource::values`):
  the window's list can show another EQ, and the corrections are the deck's; the names under the lines are drawn
  again when the deck's points in use change (`GraphStrip::stillStale`). The half maximum of treble and air is one
  rule, `toneAutoMax` in colour.h, for the deck and `DJAPCmd --tone`.
Nothing in the audio path changed: the new record fields only read state the stages already keep (the deck stays
bit-exact, `deck_test`).
Every upright time or frequency line is taken anywhere along it, like its mark, with the left-right cursor (client,
2026-11-14, on the Compressor tab: "the mouse does not change over the line"): `GraphStrip::uprightAt` in the
Compressor's attack, release and side-chain graphs, the MB Compressor's attack and release, the De-esser's
frequency, the Limiter's release and the Auto tone's time (the Leveller and Noise tabs had it). The side chain's
dashed line was a GDI dash drawn at every refresh, coarser than the attack's and the release's: it is the same GDI+
line now, in the strip's layer with the filter and its mark ("the side chain line is coarser than the others, make it
the same").

Linked presets (client, 2026-10-25): a switch in the Audio window, "Deck A and deck B use the same preset". When
on, deck B takes deck A's preset at once, the main window shows one set of preset controls (deck A's preset
choice, Edit, Bypass; deck B's strip shows only its
route and meters), and that choice (or "Save as") sets both decks; deck B's processing switch follows deck A's
(saved so). Processing / bypass stays per deck. Saved as `LinkPresets`; a
settings file with the link on and two different presets is read with deck B on deck A's preset.

Two decks or one channel (client, 2026-10-25): the Audio window's first choice, "Processing" - two decks (for DJs:
deck A and deck B, each its own input, output and preset) or one channel (one stereo processor, e.g. for what
Windows plays, through a virtual cable or a loopback input). Saved as `Decks` (2 / 1). With one channel deck B is
not part of any route (ASIO: no buffers for its pairs, `AsioChannels` with 0; other APIs: no stream; the engine
skips a deck without inputs and outputs), the Audio window shows "Input" / "Output" without deck B's rows and the
link switch, the main window shows one strip ("Channel") over the whole width, the analysis window one row; linked
presets have no effect. Changing it while the audio runs starts the audio again.

Windows volume (client, 2026-10-25: "the volume keys on my keyboard do nothing"). The keys, the taskbar and the
volume flyout change the volume of Windows' default playback device; Windows applies it only to streams into that
device - not to ASIO, not to the program's output devices - and if it turned down the cable the program reads, the
leveller would bring the level back up (up to its range). So the program follows that volume itself: a switch in
the Audio window, "The outputs follow the Windows volume", one choice per mode (`FollowWindowsVolumeOneChannel`,
default on; `FollowWindowsVolumeTwoDecks`, default off - a key on the keyboard should not move a DJ's outputs).
When on, the GUI reads the default playback device's level (in dB, as Windows or the driver applies it, at most
0 dB) and mute every 15 ms (`src/app/winvolume.*`, a timer of its own; 20 times a second until 2026-11-12; the default
device is looked up again every second; one read costs about 35 microseconds - `winvolume_test`). The level moves
the decks' Volume faders (client, 2026-11-17: "the Windows volume changes the DJAP volume fader"): a change of it -
and its first look, at the start or when the switch is turned on - sets each deck's louder fader to it and the other
one as far along its slot. What "it" is (the same day: "the volume knob on my keyboard jumps from -35 to off, and it is
jerky - make it more even"): first Windows' own dB, whose bottom is coarse (2 % = -34 dB, the next press silence; a
press near the top 0.2 dB); since 0.1.422 the slider's position (`GetMasterVolumeLevelScalar`, what the keys change by
2 %) as the faders' position from the last law point to the top (`windowsVolume`): 100 % = 0 dB, 50 % = -17.5, 20 % =
-33, 2 % = -56, then off - at most 4 dB a press, six presses from -40 dB to off; the same Windows position is quieter
than before (14 % was -19 dB, now -38). With that the faders glide 40 ms instead of 5 (`kFaderGlideS`): a held key
(about 30 presses a second) is one ramp, not a staircase (deck_test: the factor after 40 ms is the one-pole's, the
click test of the faders 1.00). (`masterVolume`, the Link's rule:
`linkedVolumes`), so a balance between L and R stays; by hand they move as before, until the next change; saved once
the volume has rested for a second (`MainWindow::updateVolume`). The faders are after the limiter (only down, so the
ceiling holds), and the Out bars show them. Until then each deck multiplied its output by the level after the clip
guard, a volume of its own that the faders and the meters did not show; that place now carries only the mute
(`DeckProcessor::setVolume`'s output: 0 or 1, 20 ms one-pole; 1 = bit-exact), and the faders stay where they are
during it. When the default
playback device is the deck's own input (same device name - a virtual cable whose two ends share a name) and
Windows applies its volume in software (the driver reports no volume of its own), the deck's input is multiplied
by the inverse (at most +40 dB), so the processing sees the music's own level and the volume counts once; a cable
that handles the volume in its driver is not compensated (the program cannot know what that driver does). The
status bar shows "Windows volume N %" or "muted".
The input factor cannot move at the moment the music with the new volume reaches the deck: that music is still on
its way (Windows' mixer, the cable, the input's period and the drift buffer - 30-60 ms with WASAPI), and until
2026-11-12 the program noticed the change up to 50 ms late. So for some tens of milliseconds the chain got the old
level with the new factor. Measured in `deck_test` (Loud, the factor 40 ms before the music): after a jump from
100 % to 25 % the chain got 12 dB too much, the compressor and the MB compressor took it for music, and the output
sagged 4.9 dB and needed 0.45 s to come back; the jump back up (12 dB too little for 40 ms) did nothing (0.08 dB).
Two things since 2026-11-12: the volume is read every 15 ms, so the factor is never later than the music (only
early), and for `kVolumeHoldS` (100 ms) after a raised input factor the compressor, the MB compressor and the
de-esser keep their gain and the leveller's detectors and the MB compressor's levels leave the blocks out - the sag
is 0.9 dB. Not when the factor falls: holding costs something too (the stages do not follow the music meanwhile:
0.3 dB). Not measured on a real cable (it needs the Windows volume moved while music plays); a route with a much
longer way than 100 ms (DirectSound, MME) is covered only for its first 100 ms.
Mute (client, 2026-11-12): Windows' mute on such a cable - or its volume at 0 - is silence at the deck's input, and the
deck took it for a stopped deck: after 2 s the leveller went to After silence (+12 dB then) and the music came back
that much too loud. Measured (`deck_test`, Medium with the auto tone, a song at -9 LUFS, 5 s of mute): +6.2 dB over the
same music unmuted in the first second after it, 7.6 dB at most. Since 2026-12-16 After silence holds by default, which
takes the jump away (+0.8 dB, 1.2 dB at most) but not the rest: the compressors and the auto tone still let go, so the
deck is still told. Now the program tells the deck
(`setVolume`'s `inputMuted`: the default playback device is the deck's input, Windows applies the volume in
software, and its gain is 0): for as long as it lasts, and `kVolumeHoldS` after it, the same hold as above - the
leveller's detectors get their own 1.5 s level, the compressor, the MB compressor and the de-esser keep their
state, the auto tone does not learn. The music comes back as it would have played: +0.4 dB, 0.5 dB at most. The
input factor now stays what the volume asks during the mute (it went to 1 and jumped back afterwards;
`WindowsVolume::level`). A deck whose music stops while it is muted is seen as stopped only after the mute.

Audio APIs (client, 2026-10-25): one API for the whole program (except deck inputs of another API with ASIO
output, 6.1) - ASIO, WASAPI (shared, or exclusive with a switch),
DirectSound or MME. ASIO: one driver, a channel pair per deck input and output, one synchronous buffer switch for
both decks (below). The other APIs (through miniaudio, `src/app/sysaudio.*`): each deck runs from its own input
device to its own output device (Windows shows most interfaces as stereo devices per pair) as one duplex stream
on its own thread; a deck with "(none)" does not run. The decks run at the sample rate chosen; miniaudio converts
when a device runs at another rate or channel count. These paths add the devices' buffering (input period plus
output buffer, shown as an estimate) and, when input and output are different devices, their clocks drift apart:
miniaudio's duplex stream of these synchronous backends has no drift correction, so a growing or emptying backlog
ends in a glitch now and then (outside review). Hence **Drift correction** (`[Audio] DriftCorrection`: 1 = Auto, the
default; 2 = Always; 0 = Off - client, 2026-10-27: "look at this one especially"): a deck is then a capture stream into its `AsyncInput`
and a playback stream that reads it with the drift loop of 6.1 - the same code as the ASIO case, at the cost of its
buffer (input block + output period + 3 ms margin: about 23 ms at 10 ms periods, about 8 ms at 128 frames; the
input block is a burst - callbacks that come straight after each other count as one, so a 10 ms packet cut into
128-frame callbacks or 1024 frames in two callbacks of 512 is held whole). The playback stream of this route has 2
periods with WASAPI (it only reads the buffer), 3 with DirectSound and MME. WASAPI recognises an input and output of
the same physical device by their container id (not the computer's own container, which every built-in and software
device shares) and, on Auto, leaves them the duplex stream: one clock, nothing to correct (fourth outside review);
Always corrects them too, for a device that holds two clocks after all (fifth review). Off: always the duplex
stream. Any other ini value is Auto. The processing itself still adds only the look-ahead; `sysaudio_test` runs both
routes on miniaudio's null devices, Auto and Always for one device (`SysAudio::assumeOneDevice`), and a start with a
device that is not there.

Health window (`healthwnd`; client, 2026-11-05: "the health part in a window of its own, from the right-click menu, with
line graphs of the health values"): the main window's and the tray's menu, `Health...`. On the metal what runs (per deck
the route, the latency, the drift; the text `AudioWindow::healthState` also builds the Setup window's status from), the
counters (periods, heaviest / last % of a period, over half, late, answered with silence, driver resyncs and overloads),
Reset counters and the time shown (1 minute, 10 minutes, 1 hour); under them four line graphs in a dark panel, painted
through a bitmap: processing (peak and average per second, % of a period, the lines at 50 and 100 %), problems per second
with their totals in the time shown, clock drift (ppm per deck) and drift buffer (fill and target per deck). `HealthHistory`
(`src/core`, tested) keeps a point per second for an hour, fed from the main window's timer also while the window is
closed; its counts are the counters' growth, so Reset counters or a new stream leave no spike. The audio thread's new
`takePeakPercent` (one more relaxed atomic, a store only when it grows; the GUI's exchange can lose one period, harmless
for a graph) gives the peak per second: the counters' `heaviest` is the worst since the last reset. A screen column of
several seconds keeps the highest for peaks and problems, the mean for the rest. Timing (client, 2026-11-05: "a latency
monitor, without endangering the performance / latency itself"; options 1 and 2 of three): the engine and each
WASAPI / DirectSound / MME stream note when each period begins and keep the most it came late against the last one plus
a period (`takeLateMs`: a time stamp the period already took, one relaxed atomic; a gap of a second - a stop - does not
count); and `LatencyProbe` (`src/app/latencyprobe.*`, `latencyprobe_test`): a thread of its own sets a high-resolution
waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, Windows 10 1803+; never `timeBeginPeriod`) to 1 ms, 1000 times a
second, and keeps the most it woke late - at above-normal priority, below the audio threads (MMCSS / time-critical), so it
can never push them aside; its values include other threads' time. Switch `[Window] MeasureLatency` (on), the Health
window's check box. Per-driver DPC / ISR times (kernel ETW, administrator rights) were left out. `DJAP_HEALTH_DEMO` (only in a test run:
`--ini` / `--simulate`) fills the history with example values for a picture of every line (`docs/images/health.jpg`).

Setup window (`audiodlg`; client 2026-10-25: "all settings in one window, no Audio / Help menus; a right-click on the main window: Exit and Setup" - the main window has no menu bar, a right-click anywhere on it opens Setup... / Shutdown (called Exit until 2026-10-26); the window was the Audio window): limiter look-ahead (0..5 ms, both decks), start with Windows (a check box; greyed in test runs), and the audio API (client 2026-10-27: Start / Stop right under
Look-ahead / Oversampling, the switches below them - the daily update check among them, without a heading - and a
status at the bottom: whether the audio runs and any message, as high as its lines; until 2026-11-05 a Health section,
now the Health window, below; between the switches and the status since 2026-12-04 Factory reset..., 3.4) and, for
WASAPI, the exclusive switch. ASIO:
"Deck inputs" (ASIO input pairs, or WASAPI / DirectSound / MME devices, 6.1), the driver (installed drivers from the
registry), Open /
Close driver (opening asks first: it takes the interface from other programs), Control panel, the input and
output channel pair of each deck (with the driver's channel names once it is open; pairs must differ), sample rate
(the driver's own when it refuses the one asked for), buffer size (ASIO: the driver's preferred, or the sizes its
granularity allows; a shared WASAPI route: the sizes the deck's output device itself allows - `SysAudio::outputPeriods`
and `sharedBufferSizes`, IAudioClient3, asked without opening a stream, each of a fixed list snapped up onto the
device's step within its shortest and longest period, its own default among them and marked. A size that is not one of
these is not what the stream would get: Windows' low-latency mode is taken only for a request on the step, and
miniaudio otherwise falls back to the default period without saying so - outside reviews 5 and 10. The list is made
again whenever the output device, the rate or the exclusive switch changes, since all three change the answer;
DirectSound, MME and exclusive WASAPI have no such query and keep the fixed list), Start / Stop audio, beside them Audio properties and Sound settings (client, 2026-11-05: Windows'
Sound window, `control.exe mmsys.cpl,,0`, and its settings page, `ms-settings:sound`), and a LED before each device list (client, 2026-11-05: "a LED that shows green or red
whether the interface is online": deck A / B input and output, the two fallback outputs; green = among the devices now, red
= not, grey = not known - an ASIO driver installed but not open; ASIO pairs follow the driver). The devices are read
every 3 s while the window shows, on a thread of their own (`std::async`: a list of one API takes up to a few 100 ms,
the window would stall). Choices are saved at once; while the audio runs, a new device, channel pair, sample rate, buffer size,
deck-input API or the exclusive switch is applied at once by starting the audio again (client, 2026-10-25: a deck
input changed while running had only been saved, so the deck kept recording the old device); `StartAudio` remembers the user's last Start (1) or Stop / Close driver /
other API (0) and starts the audio with the same choices at the next program start (client, 2026-10-25: "the audio
processing must start with the interfaces used last"); a failed start there, and a device that goes away while the
audio runs, are handled by one rule (client, 2026-11-05: "a default output device I can choose: first try again for a
certain time, 5 minutes for example, then fall back on it"; a device that went away used to stop the audio until the next
Start). `DeviceRecovery` (`src/core/recovery.*`, `recovery_test`; the main window asks it every 5 s while `StartAudio`
is 1): try the chosen devices for `RetryMinutes` (1, 2, 5, 10, 30; default 1 since 2026-11-17 - client: "make the first Try again 1 minute by default too" -, 5 before, a saved 5 stays; `StartAudio` stays 1), then, with WASAPI / DirectSound /
MME and a chosen output that is not among the devices, start with `FallbackOutput` in the place of the outputs that are
gone; every 5 s look whether they are back, and start the chosen devices again (a return that fails: the fallback again,
a next try after 30 s). No fallback chosen: go on trying. ASIO: stop trying after the time - each try opens a driver,
which may take the interface from DJ software. A fallback of the same name as an input is refused: a virtual cable's
two ends carry one name, and DJAP would hear itself. Whether it runs on the fallback is read from what runs
(`SysStreamInfo::output` against the choice), no state to go stale after a Start in the Setup window. The main window's
Out line and the message say so; in the Setup window the fallback row sits right under the device rows, with a
countdown behind Try again for ("4:32", "On fallback", "Trying" - client, 2026-11-05; `MainWindow::retryStatus`, read
every refresh). A second fallback (client, 2026-11-17: "can a 2nd fallback output be made?", then "Input - Output, Try
again - Fallback 1 Output, Try again - Fallback 2 Output"): two rows under the device rows, each the time to try again
on the left (with its countdown) and the fallback on the right, under the outputs (`FallbackOutput` / `RetryMinutes`
as before, `FallbackOutput2` / `RetryMinutes2`, default 1 minute; `Settings::fallbackOutput[2]`, `retryMinutes[2]`).
Fallback 2 comes when fallback 1 cannot play - not chosen, not there, or gone while it played: from that moment
(`DeviceRecovery::since2_`; the main window asks every 5 s, so up to 5 s late) the second time, then fallback 2; fallback 1
back meanwhile: to it at once. On fallback 2 the sound moves up to fallback 1 as soon as that is there
(`Action::StepUp`; failed: fallback 2 again, the next step after 30 s, as a return), and back to the chosen output
first when that returns. Which fallback runs is read from what runs, as before. Without a fallback 2 the rule is the
old one; with ASIO there are none. `recovery_test` has the cases with a simulated clock. Stop audio stays enabled while it tries, and ends it. Start audio in the Setup window (client, 2026-11-05: "no countdown,
and at the start it falls back on the headset that was off already"): a chosen output that is not among the devices
goes to the first fallback that is there at once (`fallbackRoutes`, the same rule as the recovery's) - and so at the program's start (client,
2026-11-05: "an output not found at the start: jump to the fallback at once and start the audio"; `Facts::atStart`, set by
`startSavedAudio`; a fallback not there yet just after logging on: the tries as ever), and a Start that fails (WASAPI /
DirectSound / MME) no longer clears `StartAudio` nor shows a message box - the recovery takes over at once (the Setup
window's `onChange_` calls `recoverAudio`) with its countdown and its message in the status. ASIO keeps its message box. `SysAudio::recoverInputs` (2026-11-12): an input stream of its own - a drift-corrected deck's, or an ASIO route's input from
another API - that runs but delivers no block for 10 s (a device that hangs instead of stopping: `stalled` does not see
it, the output plays on with silence) is opened again, that stream alone, on a thread of its own (the GUI never waits
for a device); the other deck and the output play on, and the deck's drift buffer goes on as after any underrun (a
fade-in when it fills again). The wait doubles after every reopening, up to 120 s, and starts at 10 s again when blocks
come: an input that is only idle is hardly touched. An input that cannot be opened counts as failed (the device is gone:
the recovery below). `sysaudio_test` on null devices: 110 blocks before the hang, 260 after the reopening, for both
kinds of stream; not tried on a real device that hangs. `SysAudio::stalled`: a stream that
plays without a period for 10 s counts as stopped - miniaudio stops only a default device on a state change, and warns
that a disconnected playback device can hang; not sooner, a Bluetooth device may take seconds to wake up.

Start with Windows (client, 2026-10-25: "the application must start automatically after Windows starts"): Audio ->
Start with Windows (a check mark) writes the value `DJAP` = `"<program>" --autostart` under
`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, or removes it; checked only when the value names this program
and Windows' startup apps list has not switched it off (switching it on clears that mark). The setup offers the same
(ticked) and its uninstall removes the value. With `--autostart` the program starts hidden in the notification area
(the window only when no audio device has been chosen yet). Greyed out in test runs (`--ini`, `--simulate`). A driver reset request (or buffer-size change) fades a running
stream out, closes, opens and starts the driver again with the same choices; when that fails (the driver not ready
yet) it is tried every second for a minute, the status bar saying so; the user's own Start or Stop ends those tries.
A settings file that cannot be read at the start is tried for about 2 s; then the program runs on its defaults and
saves nothing until it is started again (a message says so) - its first save would have written the defaults over
the user's driver and devices. Start with another driver chosen than the one
that is open closes the open one first (it played on the old driver while the new name was saved). Once the driver is open the window shows the rate the interface runs at: Start
switches the rate only when another one is chosen. Compact (client, 2026-10-25: "less vertical white space"):
rows 6 px apart, each text block as high as its lines (driver info 2, state 3 with one channel or 5 with two decks,
health 3, note 2) and the window as high as its content, so it is lower with one channel than with two decks.

Updates (client, 2026-10-25: "check daily, report, install after one click - not while audio runs - and an off
switch in Setup"; 2026-10-26: "after the online update, start the audio again automatically"; `src/core/release.*`, `src/app/updater.*`): with `[Updates] CheckUpdates=1` (default; Setup ->
Updates) the program asks GitHub's API for the latest release of the public repository 15 s after the start and then
once a day (also Check now in the About window). A newer version (`compareVersions`, numeric parts) is reported once per version
by a balloon at the notification-area icon (a click opens About), and shown in the main window's title bar (client,
2026-11-14: "show in the title bar whether there is an update"; `updateTitleNote`: " - update 0.1.382 available
(right-click: About DJAP)" while the last answer named a newer version - also during the next check and after a failed
one -, the download's percentage, or nothing), in the status bar and in the About window; nothing
is downloaded before the user clicks Install update there (client, 2026-10-27: the update buttons moved from Setup to
About; Setup keeps the daily switch). While the audio runs it asks first (the audio stops during the update); the audio then stops
with the program's usual fade-out, `StartAudio` stays 1, and the restarted program starts it again (`startSavedAudio`,
tried again as above). Not during a simulation.
The setup asset `DJAP-Setup-<version>.exe` is downloaded into `%TEMP%\DJAP-update` and checked against the SHA-256
GitHub publishes for it (the asset's `digest`, else a `<setup>.sha256` asset); without a checksum, or when it does
not match, nothing is installed; a `.sha256` file counts only when it is clear which hash is the setup's (the line
naming it - the name compared whole, after a "*" and a folder - or its only hash), and a download not as long as GitHub says is refused. Where WinHTTP's redirects
ended is checked against the same hosts (GitHub's asset storage). `[Updates] Url` (a local test server) counts only
in a test run (`--ini` / `--simulate`): in the user's own settings it would let anything that can edit the file point
the updater elsewhere. Right before starting it, the
program checks the file once more through a handle that lets nobody change or replace it until the setup runs (the
download folder is the user's %TEMP%). The setup is not signed (no code-signing certificate). Then the program starts the setup with `/SILENT /SUPPRESSMSGBOXES /NORESTART
/UPDATE=1 /DIR=<its folder> /LOG=%TEMP%\DJAP-update\setup.log` (`/CURRENTUSER` when not under Program Files; Windows
asks for permission for Program Files) and ends with the usual fade-out. In update mode the setup waits up to 30 s for
the program's mutex to go, keeps the Run value and skips the Media Feature Pack, and starts DJAP again as the original
user. GitHub's API answers 60 questions an hour per network without a login (every program behind the same router
counts; client 2026-10-27: "403"): when it refuses (403 / 429) the check asks the release's web page
(`github.com/<owner>/<repo>/releases/latest`), which has no such limit and redirects to `.../releases/tag/v<version>`;
the setup and its `.sha256` are then taken from their fixed addresses under it (`releaseFromTagUrl`; no size, so no
progress percentage - the checksum is still required). Only https from github.com, api.github.com and
*.githubusercontent.com is fetched; a test ini may set `[Updates]
Url=http://127.0.0.1:<port>/...`, and that host (only 127.0.0.1 / localhost) is then allowed too, and the restarted
program gets the test ini back (`/RESTARTINI`). The next check removes old setups from the folder (the log stays).
A release is made by `tools/publish.ps1 -Release` (the setup built from the published commit and its `.sha256`). The
setup carries no `.pdb` files (they hold build paths; `make_installer.ps1` keeps them in `release\DJAP-<version>-symbols`)
and the programs are linked with `/PDBALTPATH:%_PDB%` (no build path in the exe).

Presets are stored in `DJAP.ini` next to the exe (fallback `%APPDATA%\DJAP\`; at the first start of DJAP the settings file of versions up to 0.1.57 is copied there once and the old file stays), one section per
preset (`[Preset X]`) and per colour (`[Colour X]`), readable and editable by hand, saved at once after every change.

## 9. Test plan (acceptance)

| Area | Test | Pass |
|---|---|---|
| Loudness | EBU Tech 3341 cases 1-5, 9, 10, 12, 13 and LRA at 44.1 / 48 kHz; silence = -inf | +-0.1 LU; LRA +-1 |
| K-weighting | 44.1 kHz re-rated vs 48 kHz response | 0.005 dB to 16 kHz |
| True peak | cases 15-19 | +0.2 / -0.4 dB |
| Compressor | static curve; step response | exact; 63 % in ~14 ms |
| Limiter | single +12 dBFS samples at look 1.5 / 0.2 / 0.1 / 0 ms; +6 dBFS sine; fs/4 square; +9.5 dBFS full-band noise bursts | sample peak <= ceiling; true peak (16x reference) <= ceiling + 0.1 dB |
| Bypass | master off = input delayed by look-ahead | bit-exact |
| Mono | a deck in mono; bypassed; off | L = R in every sample; the input; bit-exact |
| Volume faders (`deck_test`) | L at -6 dB, R at 0; +6 dB asked; R off; the scale's points both ways and every step back from its position; the linked move and its ends; the Windows volume's rule (equal faders, the louder one, mirrored, off and back); the Windows volume a 2 % press at a time; L 0 -> -12 dB while playing | ratio within 1e-5, R bit-exact; as 0 dB; silent, L unchanged; exact, 71 of 71; as calculated; as calculated; every press down, at most 4 dB, 2 % at -56 dB; the factor after 40 ms the one-pole's (+-0.03), after 300 ms within 0.003 |
| Device recovery (`recovery_test`) | a simulated clock: the time to try again, fallback 1, the return (and a failed one, the pause), fallback 1 lost, the program's start, no fallback, ASIO, Stop; fallback 2 after both times, the step up to fallback 1 (and a failed one), the chosen output first, fallback 1 lost while it played, fallback 2 not there, only fallback 2 chosen | the action of every tick as the rule says |
| Settings (`settings_test`) | every part of the file written and read back; the faders' values ("off", odd ones); Mono per deck and the old `[Audio] Mono`; the fallbacks' keys, odd times, a saved 5 minutes; the merge of program and plug-ins | the same values back; odd values held or the default; nothing of another writer lost |
| Windows volume | volume 0.5 from the start; input / 4 with an input factor of 4; mute and unmute while playing; the input factor 40 ms before the music with the new volume (100 % -> 25 % and back); 5 s of Windows mute in a song at -9 LUFS, the deck told and not told | half of every sample, bit-exact; the original output, bit-exact; no gain step > 0.01, silent after 0.3 s, bit-exact after unmute; the output within 1.2 dB of an unchanged run from 60 ms after the music arrived (measured 0.86 and 0.08 dB; 4.89 without the hold); told: within 1 dB of the same music unmuted for the 2.5 s after the mute (0.54 dB; not told +6.13 dB in the first second) |
| Neutral | -6 dBFS sine through a neutral chain | unchanged (< 0.01 dB) |
| Density | band-sum flatness for every band count 1..7; tone two bands away | 0.01 dB; 0.001 dB |
| Noise reduction (`noise_test`) | band sum while open (depth 0; depth 12 with the bands a tone does not reach closed); one band open; pink noise 19 dB under the threshold, depth 12 / 30, 4 bands and 1, and the meter; a 500 Hz tone at -20 dBFS with hiss; a tone stepping -20 -> -80 -> -20 dBFS; each of its values changed on a 1 kHz tone it turns down part of the way; the split rule, off in every shipped preset | 0.001 dB; 0.05 dB (the tone's leak into a closed band); bit-exact; the depth within 0.3 dB, the meter within 0.1; tone within 0.05 dB, hiss above 8 kHz down > 18 dB with 4 bands, unchanged with 1; open through the detector's fall and the hold, 63 % of the depth one release time later, open again within 10 ms; click ratio < 1.5 (measured 1.00); rising, 1.25x apart |
| Band count | switch 3 -> 7 -> 1 bands on a sine while playing | no step larger than the signal's own |
| Presets | all 8 shipped presets render a test playlist; reset restores shipped values; own presets survive a restart | output I within 1 LU of each preset's target at -18 and -9 LUFS in (Gentle also -6); TP <= ceiling; Gentle -> Very Loud rising loudness; FM Station and Web Stream / DAB+ within 1 LU of target + output gain, true peak <= their ceiling |
| Width | left tone at 200 % / 0 %; mono stays mono | L 1.5 / R 0.5; 0.5 / 0.5 |
| Graphs | FFT against a DFT; sines 50 Hz - 18 kHz; correlation and width of mono, opposite, unrelated and half-side signals | 1e-12; 20 log10(A) +0 / -1.5 dB within a bin; +-0.05 / 1 % |
| Colour (3.3) | every tone section against its analog prototype; loudness contour at 100 %; neutral again; auto-tone correction and hold; sub bass on a 60 Hz tone and on silence; changing every colour parameter while playing (`deck_test` clicks); the points in use for 1..7 MB Compressor bands, each new bell alone at +6 dB, the four unchanged by the band count; the high point at +6 dB going out of use and back (bands 7 -> 4 -> 7); Snap to bands with a point out of use (`settings_test`); the EQ's own count: MB and 4..10 at 1 / 5 / 7 bands, body, upper-mid and air alone at +6 dB, MB bit-exact against the fixed count it stands for, the count read from an ini (missing, 1, nan, 99, 6.4) and saved, the air and the body point at +6 dB going 10 -> 4 -> 10 points, Snap to bands with two counts | 0.02 dB; +8.9 dB at 30 Hz, +3.9 dB at 16 kHz; bit-exact; reference - balance, clamped; 30 Hz -2.3 dB at 100 %, nothing; no click; max(4, bands) points, +6.00 dB in use and exactly 0 out of use; no click; it rests, the splits move alone; the count's points, +6.00 dB / exactly 0, bit-exact, MB / MB / MB / 10 / 6, no click (1.00, 1.01), the body point moves with its split |
| Colour stages | 50 Hz, 5 kHz, 7 kHz, 1 kHz selectivity | handbook 10.6-10.8 numbers |
| Robustness | NaN / Inf input; FTZ restored | recovers within a block; MXCSR unchanged |
| Real time | global `operator new` counter during processing, parameter changes, switches, profile changes | 0 allocations |
| Clicks | every parameter change on a sine | no step larger than the signal's own |
| Decks | A processing does not change B; equal latency | bit-exact B; same delay |
| CPU | both decks full chain, 48 kHz | goal < 3 %, fail > 7 % of one core (client, 2026-10-24; was < 1 % / > 2 %, measured 2.8-3.0 %: the deck is latency-bound; fail 5 -> 7 % on 2026-10-27, client: "CPU is not a problem" - 4.3 % with 4x oversampling; an outside review measured 5.1-5.9 % on a busier machine) |
| Offline | render synthetic + copied music, check with `audiotool.py measure / compare` | I within 1 LU of T, TP <= ceiling, bypass bit-exact |
| Input on another clock | simulated clocks -500..+500 ppm, late callbacks, capture pause, output pause; read speed 1; fractional speed 1.0001 with tones; engine with one deck from an async input | no xruns in normal running, drift within 3 ppm, fill within 0.5 ms; recovers; bit-exact; +-0.1 dB to 16 kHz, residual < -85 dB to 10 kHz; 0 allocations |

Not verified by Claude: listening, and any live test on audible outputs (only with the client's OK).

## 10. Plug-in

Client, 2026-10-26: plug-in support for DJ software (R6), in the same setup with a choice of components ("1 setup
with a choice"), a small window of its own at once ("directly a small window"), every value a parameter ("all"),
and the format's name only at the downloads, with its logo ("only plug-in in the texts; VST3 at the downloads and
the logo"). Steinberg's plug-in SDK (v3.8.1, MIT since 3.8) in `third_party/vst3sdk` (not committed;
`tools/get_vst3sdk.ps1`); `src/plugin/`.

- **One deck per plug-in**: stereo in, stereo out (other bus layouts are refused), 32-bit float, any sample rate
  and block size. The audio path is `DeckProcessor::process` on the host's buffers in place - the program's deck,
  bit for bit (`plugin_test`). Activation prepares the deck (allocations happen there, never while processing) and
  fades in over 5 ms like a live start.
- **Processor and controller in one object** (the SDK's single-component effect): the window reads the deck's
  meter and tap rings directly (`DeckMonitor`, `src/core/monitor.*`, shared with the program). Such a plug-in
  cannot be split over two computers by a host; DJ software does not do that.
- **Parameters**: the 98 chain values (91 until the EQ's own count and its body, upper-mid and air bells, 85 until its three bells of 5 - 7 bands, both 2026-12-04 - new ids from their new keys; 72 until the noise reduction, 2026-10-29), each with the program's slider positions as its host steps
  (`paramPositions` / `paramValueAt` / `paramPositionOf` in `params.*`: the same log scale for times and
  frequencies, "auto" / "off" at the left end), grouped by stage (14 units). Ids are a hash of the ini key (`pluginids.h`), so
  values can be added or reordered without breaking a host's project. Four more: the preset list and the colour list
  (the presets and colours of the plug-in's `%APPDATA%\DJAP\DJAP-Plugin.ini`, or the shipped ones; a last entry "(other values)"; they
  grow and shrink with the preset window, announced with `restartComponent(kParamTitlesChanged)`), Bypass (the
  host's bypass flag: the input delayed by the look-ahead, at the window's Volume faders - at 0 dB, their default, bit-exact) and the look-ahead (a list of the window's choices 0, 1.5,
  2, 3, 5 ms - so the host shows what runs; an old project's 0.5 or 1.0 ms runs as 1.5 - and the latency reported
  follows). All can be automated.
- **Choosing a preset or colour** (window or host): the controller loads that preset's values, tells the host to
  read them again (`restartComponent(kParamValuesChanged)`) and hands them to the processing as a whole (the
  processor never reads the lists: they change on the GUI thread). Choosing the preset that is already chosen loads
  its values again (back after changes). A value set by the host is the value of its step; the controller keeps the
  exact values of a preset or a project (an 800 Hz split stays 800, not the 810 of the nearest step).
- **Preset window** (client, 2026-10-26: "the edit buttons for preset and colour" were missing; the presets saved in
  the program's settings file, shared): the Edit buttons beside preset and colour, and a click on a row of the meter
  panel, open the program's preset window (`editwnd.*`, the same code, the plug-in's module set with
  `EditWindow::setModule`), owned by the host's top-level window, on a `Settings` of the plug-in's own (one deck).
  A change of the chosen preset's or colour's values reaches the plug-in's parameters (only the values that changed
  in the preset: a bass slider or the host's automation of another value stays) and the processing. Saving is a merge
  (`Settings::saveMerged`): the file is read again, this writer's own additions, changes, renames and deletions since
  its last read or write are applied to it, everything else in it stays - so any number of plug-ins keep each other's
  presets. The plug-in saves as a guest: only the preset, colour and sound lists, its instances' choices, its
  windows' places and its two switches. A preset a deck of the writer uses is kept even when the other side deleted
  it. Nothing new = nothing written (opening the window only reads). Each writer writes through a temporary file of
  its own and renames it.
- **Its own settings file** (client, 2026-11-14: "make the Windows and VST settings independent of each other"; until
  0.1.387 the plug-ins saved into the program's `DJAP.ini` as guests, so a preset, sound, tooltip or update switch
  changed in one changed the other): `%APPDATA%\DJAP\DJAP-Plugin.ini` (`appstate.*` `pluginSettingsFile`). Where it
  does not exist yet, it is made as a copy of the program's `%APPDATA%\DJAP\DJAP.ini` (`startPluginSettings`, under
  the settings lock), so the own presets, EQs and sounds and the plug-ins' kept choices and window places of before
  are in both; from then on neither reads the other's file. A portable program's `DJAP.ini` (next to the exe) is not
  copied, as it was never read. `DJAP_PLUGIN_INI` still points a test at a scratch file; `plugin_test` sets one for
  the whole run (`appstate_test` tests the copy).
- **Edits reach the processing directly** (client's DJ program, 2026-10-26: the plug-in processed, but no edit in
  its window changed the sound - the program never passes a parameter change to `process()` for a plug-in whose
  controller and processor are one object; found with a temporary log of the host's calls): every edit in the window
  also hands the controller's whole state to the processing through a second sequence-locked slot. Values the host
  sets on the controller go the same way as long as the host has never delivered a parameter change to `process()`
  itself; once it has, its own sample-accurate changes are used alone, so the controller's later copies never
  overtake its automation.
- **The coefficients** (`makeDeckConfig`) are designed on the audio thread when the host changed a value - no
  allocation, a few microseconds, once per block; the program designs them on its GUI thread.
- **Latency**: the look-ahead in samples, reported to the host (`getLatencySamples`), and a new value announced
  (`kLatencyChanged`) when the look-ahead or the sample rate changes, so the host keeps the decks in time.
- **State** (a project, a host preset): a version, the preset and colour names, look-ahead, Bypass and every value
  by its ini key - the values themselves, so a project sounds the same on a computer where that preset does not
  exist; unknown keys of a newer version are skipped. Since 0.1.251 (state version 4; client, 2026-10-29: "some
  settings are not taken over in the graphs after the plug-in starts - noise and stereo": a DJ set kept the values
  of before its preset was changed) it also stores the preset's and colour's values as the plug-in last took them
  over (`applied_`), and a load merges three-way as the preset window's edits do: a value the project left as that
  base takes the preset's or colour's value in the settings file now, a value changed in the project stays. A project
  without the base (before 0.1.251) takes the named preset's and colour's values now; a preset or colour that is not
  in the file leaves the stored values (`plugin_test` 4d). An EQ value the project does not have (one of a version
  before it - ToneBands, Air, Body, Upper-mid were new after 0.1.458) gets its default, how the project sounded, not
  the instance's own value; a named EQ in the file still takes over (`plugin_test`: an old project with an unknown
  EQ). The client's DJ program never calls `setState` (a log of
  0.1.251, 2026-10-29): it keeps the parameters' values for its set and, right after `initialize`, sets back each one
  that differs - so it restored the values of before the preset was chosen or changed in the plug-in's window, which
  the plug-in had changed without telling it. Since 0.1.253: (1) a preset or colour chosen in the window, and a change
  in the preset window, tell the host each value they change (`tellHost`: beginEdit / performEdit / endEdit); (2) a
  parameter "Preset state" (id 7, not automatable) holds a 16-bit stamp of the preset's and colour's values as last
  taken over; such a host restores it with the set, and at activation (or when the window opens) a stamp that is not
  the one of the preset in the file now - the preset changed since - loads the preset's and colour's values again,
  told to the host; with the stamp unchanged the set's own values stay (`plugin_test` 4e copies such a host). In
  the next release (client: "nope" - 0.1.253 still showed Noise off): the stamp starts at 1, a value no stamp has, so such a host
  always restores a kept stamp (it skipped one equal to the fresh value), and values restored without any stamp - a
  set kept before 0.1.253 - also load the preset's values once; the real stamp is set at the first activation. Choosing
  the item that is already chosen in the window's lists (no CBN_SELCHANGE for it: CBN_SELENDOK) loads its values
  again.
- **Choices per instance** (client, 2026-10-30: "noise and stereo are kept now, but not the loudness and colour preset"
  - the plug-in came back on Medium and Neutral after every restart of the DJ program). A load log of the next release
  showed what that program does: it keeps nothing of the plug-in - no state, no parameter values - and right after
  `initialize` sets every parameter whose value is not its default back to the default (the values it "restored" were
  the same at every start, and only those that differ from the parameters' defaults; never the lists, whose default is
  the chosen item). So the plug-in keeps its own choices: each instance takes the lowest free number in the process at
  `initialize` (1 = the first one open - deck 1 in a DJ program that opens its decks in order) and frees it at
  `terminate`; a loudness preset, colour, look-ahead, oversampling or Mono chosen in its window or its Setup window is
  written for that number in the settings file's `[Plugin]` section (`Loudness1=`, `Colour1=`, `LookAhead1=`,
  `Oversampling1=`, `Mono1=`; `Settings::pluginSlots`, merged per instance by `saveMerged`, kept by the program), and
  read at the next `initialize`. Look-ahead, oversampling and Mono start there and are also those parameters'
  defaults (as the lists' are), so such a host's reset leaves them. In 0.1.261 / 0.1.263 the chain values kept their
  generic defaults: the host set them back at its start and the controller took the kept preset again at activation
  (`checkStamp`) - but the host also hands its reset to the processing with the first block, so the window showed the
  kept preset while the sound ran the generic defaults (client, 2026-10-30: "the leveller starts at -12 and does not
  come back"). Since then the start's values - the kept preset and colour - are every chain parameter's default too:
  such a host has nothing to set back (`plugin_test` 4f: a host that hands its reset to the processing, bit-exact
  against the program's deck with the kept preset). Only the window's choices are kept - a host's
  automation or a project load never writes the file; a project's `setState` still sets its own choices
  (`plugin_test` 4f).
- **Linked plug-ins** (client, 2026-10-30: "a check box in the Setup window that keeps all audio settings of deck A
  and deck B the same - deck A leading - as in the program"): the plug-in's Setup window has "Deck 1 and deck 2 keep
  the same settings". `[Plugin] Link=1` (`Settings::pluginLink`, merged three-way as the two shared switches). The
  instances of one process find each other through the registry of their numbers; linked, every one starts with
  instance 1's kept choices, switching the link on gives every instance the first one's whole state, and a change in
  any instance's windows - a list choice, a value (bass slider, spectrum window, preset window), look-ahead,
  oversampling, Mono - is handed to the others (`shareState` / `takeState`: the names, every chain value exactly,
  told to each host and published to each processing). Bypass stays per deck. `plugin_test` 4g: two instances,
  linked and not.
- **Window** (`pluginview.*`, 600 px wide at 96 DPI and as high as the program's smallest one-channel window without its status bar (client, 2026-10-29; was 820 x 640), scaled to the host window's DPI): the program's deck strip -
  DJAP and the version, oversampling, look-ahead, Graphs, Bypass, About; preset and colour with their Edit buttons; the four bass sliders (as in the program: bass level
  in the colour, enhancer and width in the preset, bass frequency in both); the meter panel (`meterview.*`, the same
  code). Graphs (client, 2026-10-29: "I miss the Graphs button in the plug-in") opens the program's analysis window
  (`analysiswnd.*`) with one row: it reads its decks through `AnalysisSource` - the program's settings and audio, or
  the plug-in's `DeckMonitor` and parameters; refreshed by the plug-in's 50 ms timer, closed with the plug-in's window.
  A click on the meter panel's spectrum (client, 2026-10-29: "the plug-in does not follow the program: a click on the
  spectrum does not give the big one, nor the bass settings"; it opened the Density tab) opens the program's spectrum
  window (`spectrumwnd.*`) for the channel: it reads and changes its deck through `SpectrumSource` - the program's
  `SettingsSpectrum` (the presets and colours in the settings: every deck using them changes) or the plug-in's
  parameters (a dragged point, a band handle, a bass slider, a list: the project keeps them, the presets stay as they
  are; Reset loudness / colour = the chosen preset's or colour's values again; Snap to bands not saved). The bass
  sliders' rule is one function for both (`bass::changes`). A right-click anywhere on the window (client, same day:
  "a right-click with the Setup window and the About", as in the program): Setup... and About DJAP.... Setup is the
  plug-in's own (`pluginsetup.*`): look-ahead and oversampling (its parameters, as in its window) and the two
  switches it shares with the program - Show tooltips and the update check - merged into the settings file
  (`saveMerged` takes a switch's change since the writer's last read, else keeps the file's; `settings_test`);
  since 2026-12-04 Factory reset... of its own file (3.4). No
  devices: the DJ software chooses the plug-in's input and output. On the brushed metal (`theme.*`); tooltips on every control. Its own common controls 6 through the DLL's
  manifest and `ISOLATION_AWARE_ENABLED`. The window classes and GDI+ live while a window of the DLL is open and are
  removed with the last one (a class left behind would point into an unloaded DLL).
- **Fewer controls** (client, 2026-10-29: "they can all go, they are in other windows"): the bass sliders, the
  oversampling and look-ahead lists and the About button left the window - they are in the spectrum window, the
  Setup window and the right-click menu. The window: DJAP and the version (a newer version's note; until 0.1.261
  a click on it opened About - client, 2026-10-30: "that should be the right-click only"), Analysis (until 0.1.263 "Graphs"), Bypass, the two lists with their Edit buttons, the meter panel.
- **About and updates** (client, 2026-10-28: "an About (with the update) in the plug-in" - an installation of the
  plug-in alone has no program to report updates): About DJAP (the right-click menu; an About button until 0.1.237) opens the program's
  About window (`aboutwnd.*`, plug-in mode: not modal, its own placement `PluginAbout`) with the version, the settings
  file, the licences, the GitHub link and the update check. One `Updater` per DLL (created with the window classes,
  removed with them); it asks GitHub once per load of the DLL, when a window first opens and `[Updates]
  CheckUpdates` in the settings file is on (default; hosts open and close a plug-in often, and GitHub answers 60
  questions an hour per network), and on Check now. A newer version is named on the version line (About DJAP from
  the right-click menu has the details; until 0.1.237 the About button turned into a lit "Update").
  The plug-in never downloads or runs a setup (it lives inside the DJ software, whose module the setup can only
  replace at the next Windows start): Download opens the release's GitHub page, only a `https://github.com/` page.
  `DJAP_NO_UPDATE_CHECK` in the environment stops the automatic check (tests with the editor host).
- **Build**: `src/plugin/CMakeLists.txt` in its own directory, so the SDK's compiler options (`/fp:fast`, `/W3`) do
  not reach the program; the plug-in's own files are compiled with `/W4 /WX /fp:precise`. The SDK is added with
  `EXCLUDE_FROM_ALL`: its validator and editor test host are built only for the tests. The build never copies or
  links anything into the computer's plug-in folder (`SMTG_CREATE_PLUGIN_LINK` off). Output:
  `build/VST3/Release/DJAP.vst3` (a bundle folder: the module, `moduleinfo.json`, the program's icon; the setup
  installs only the module).
- **Setup**: a "Select Components" page - DJAP (the program) and the plug-in, both chosen by default; the plug-in
  only in an installation for all users, as one file in a folder of its own: `{commoncf64}\VST3\DJAP\DJAP.vst3`
  (client, 2026-10-26: the bundle folder `VST3\DJAP.vst3` of 0.1.106 hid the module three folders deep; hosts read
  the single-file form too; the setup removes that old folder, a module still loaded at the next Windows start). Restart Manager closes only DJAP's own
  programs (`CloseApplicationsFilter`); a plug-in module held by DJ software is replaced when Windows starts again
  (`restartreplace`), never by closing that software.
- **Tests**: `plugin_test` loads the built bundle like a host (the SDK's hosting classes) - bit-exact against a
  `DeckProcessor` with the same values for 8 s at block sizes 512 / 333 / 1024 / 64 / 1 with a target change
  half-way; a state stored and loaded into a new instance (98 of 98 values, bit-exact output); Bypass = the input
  delayed by the look-ahead, bit-exact; the latency at 1.5 and 3.0 ms. The SDK's validator: 47 tests, and 537 in
  its extended mode, all passed. The window was driven in the SDK's editor host (no audio): preset, Bypass, a slider;
  the two Edit buttons and a click on the meter's density row open the preset window (on its Density tab) and the
  colour window, and the settings file stays untouched. `settings_test` (`merged`) checks the merge: both sides'
  presets kept, renames and deletions on either side, a preset in use kept, the program's settings never written by
  the guest, no write when nothing is new.
  Not tested by Claude: a real DJ program, an installation into the computer's plug-in folder (needs
  administrator rights).

### 10.1 The plug-in for VirtualDJ (2026-12-28)

Client: a native VirtualDJ plug-in beside the VST(R)3 one, never instead of it. `src/vdjplugin/`, `DJAP-VDJ.dll`.

- **A shell, not a second plug-in**: it implements VirtualDJ's `IVdjPluginDsp8` and holds the plug-in above - its core and
  its window, compiled into this DLL as plain objects. The sound is the same bit for bit (`vdjplugin_test`), and the
  settings file, the memory per deck and the link of the decks are shared.
- **Audio**: one interleaved stereo buffer, processed in place; split and written back through buffers made in `OnStart`.
- **Window**: VirtualDJ shows the window it is given as it is, without a frame. It has a title bar of its own in the
  deck's colour, VirtualDJ's main window as its owner (it stays in front and is minimised with it), and a close box that
  hides it. Its tooltips have no owner: with an always-on-top window in each of two owner chains, Windows put one deck's
  window behind the main one.
- **Parameters**: Bypass, Sound, Look-ahead and Mono for VirtualDJ's mappers. VirtualDJ keeps one set per plug-in, not one
  per deck, and puts it back at a load: DJAP's own file wins.
- **Setup**: a component of its own, shown only when VirtualDJ's home folder is found (its registry entry, else the
  default places), into `Plugins64\SoundEffect` there. Not chosen by default: with the VST(R)3 one on the same deck the
  music would be processed twice. A DLL already there is updated.
- **SDK**: two header files, (c) Atomix Productions, used with their permission and not in the repository
  (`THIRD_PARTY.md`).
