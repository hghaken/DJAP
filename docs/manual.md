# DJAP user manual

DJAP (DJ Audio Processor) is a loudness and dynamics processor for Windows. It sits between a sound source and the
amplifier or recorder and makes every song come out at the same loudness, with a controlled sound and peaks that
never pass a set ceiling. This manual explains how to install it, connect it, and use every window, control and
setting. How the processing works inside is described in the separate technical manual (`DJAP-Technical-Manual.pdf`
in the installation folder; `docs/technical.md` on <https://github.com/hghaken/DJAP>).

This manual describes DJAP from version 0.1.96 on (the first version with updates from GitHub); the plug-in for DJ
software (chapter 9) came with the version after 0.1.100, the one made for VirtualDJ with 0.1.537.

## Contents

1. [What DJAP does](#1-what-djap-does)
2. [Installing, updating and removing](#2-installing-updating-and-removing)
3. [Connecting DJAP](#3-connecting-djap)
4. [The main window](#4-the-main-window)
5. [The Setup window](#5-the-setup-window)
6. [Loudness presets and the loudness window](#6-loudness-presets-and-the-loudness-window)
7. [EQs and the EQ window](#7-eqs-and-the-eq-window)
8. [The analysis, spectrum and Health windows](#8-the-analysis-spectrum-and-health-windows)
9. [The plug-in for DJ software](#9-the-plug-in-for-dj-software)
10. [Latency and real-time health](#10-latency-and-real-time-health)
11. [Updates](#11-updates)
12. [The command-line program DJAPCmd](#12-the-command-line-program-djapcmd)
13. [The settings file](#13-the-settings-file)
14. [Troubleshooting](#14-troubleshooting)
15. [Glossary](#15-glossary)

---

## 1. What DJAP does

DJAP has two independent stereo channels, **deck A** and **deck B**. In a DJ set-up each deck of the DJ software or
each channel of the mixer is sent through its own DJAP deck, so both decks are processed separately and come out at
the same loudness. For other use - for example everything Windows plays - DJAP can also run as **one channel**: one
stereo processor. The **plug-in** (chapter 9) brings the same processing into DJ software itself, one deck per
plug-in; for VirtualDJ there is one of its own.

Each deck runs the same chain of processing stages:

| Step | What it does for you |
|---|---|
| **Leveller** | A slow, automatic hand on the volume: quiet and loud songs come out at the same loudness. It does not follow the music within a song and holds still during fades and short pauses; a quiet part that stays (a soft verse, a breakdown) comes up to the target after a few seconds. After 2 seconds of silence (a stopped deck) it keeps the gain it has, so a new song starts as calmly as the last one ended; set "After silence" to a number if you would rather have the next song start from there. |
| **Noise** | Noise reduction (off unless you switch it on): hiss, hum and rumble are turned down in pauses and quiet passages, in four bands; the music above its threshold passes untouched. |
| **EQ** | The tone of the music: bass, low-mid, presence and treble - and up to six more bells (low, body, mid, upper-mid, high, air): as many points as the MB Compressor has bands, or a count of its own up to ten -, an automatic tone correction per song, a sub-bass generator and a contour for quiet listening. |
| **Compressor** | Evens out the loud parts within a song. |
| **MB Compressor** | A multiband stage (1 to 7 frequency bands): a band that sticks out is turned down, one that falls away is lifted - the full, dense "radio" sound. |
| **Bass enhancer** | Overtones of the bass, so the bass is heard on small speakers. |
| **Exciter** | Overtones in the highs: shine and air. |
| **De-esser** | Takes the sharpness off "s" and "t" sounds. |
| **Stereo width** | A wider or narrower stereo image; the bass can be made mono. |
| **Soft clipper** | Rounds off the highest peaks, without delay. |
| **Limiter** | The safety net: the output never passes the ceiling (true peak, default -1 dBTP). |
| **Output gain** | A last trim, only downwards. |

What each step does and how much is set by the deck's **loudness preset** (the loudness and dynamics) and its **EQ**
(the tone). DJAP ships with 8 loudness presets and 9 EQs; every value can be changed and saved under your own name.

Things to know up front:

- **Low latency.** The only latency DJAP adds is the limiter's look-ahead: 1.5 ms by default (0, 1.5, 2, 3 or 5 ms), the same for
  both decks so they stay in time with each other when mixed.
- **Bypass is exact.** With a deck on Bypass its input goes out unprocessed, delayed by the same look-ahead - so
  switching between processed and unprocessed never shifts the sound in time. Only the deck's Volume faders still
  apply (4.3); at 0 dB the input goes out bit for bit.
- **No clicks.** Every change - a loudness preset, an EQ, a slider, a stage switched on or off - glides in over a few
  milliseconds. Starting and stopping the audio fade in and out.
- **Everything is saved at once.** There is no Save button: every change is stored in the settings file.

## 2. Installing, updating and removing

### 2.1 What you need

- Windows 10 or 11, 64-bit.
- For two decks: an audio interface with an **ASIO®** driver and at least 4 inputs and 4 outputs (two stereo pairs
  each way).
- For one channel (Windows' own sound): any sound card. To run Windows' sound through DJAP you need a virtual audio
  cable, such as VAC (Virtual Audio Cable®; the free Lite version is enough) - see 3.2.

No other software is needed: the programs carry their own runtime.

### 2.2 Installing

Run `DJAP-Setup-<version>.exe`. The setup is not signed, so Windows SmartScreen may warn before the first run
("More info", then "Run anyway").

The setup checks the computer first and shows what it found on the last page before installing:

- **Windows components** the programs use. If one is missing the setup stops and says which.
- **Media Foundation.** The "N" editions of Windows lack it. DJAP itself runs without it, but the command-line
  program DJAPCmd needs it to read MP3, M4A, WMA and FLAC files. The setup offers to add Microsoft's Media Feature
  Pack from Windows Update.
- **VAC.** Only needed for Windows' own sound with one channel. When it is missing the setup explains what it is for
  and can open its download page at the end. The setup never installs it.
- **ASIO drivers** found on the computer, and whether VirtualDJ is there (only its own plug-in needs it).

Options on the way:

- **Select Components**: *DJAP* (the program) and the *VST® plug-in for DJ software* (chapter 9); both are chosen by
  default, each can be left out. When VirtualDJ is on the computer there is a third: *Plug-in for VirtualDJ*, made for
  that program alone and not chosen by default. The list at the top of the page makes the usual choices at once, such
  as *DJAP and the plug-in for VirtualDJ* or *Only the plug-in for VirtualDJ*. Use this plug-in or the VST® one on a
  deck, not both; the guide [DJAP in VirtualDJ](virtualdj.md) has the particulars.
- **Create a desktop shortcut** (off by default).
- **Start DJAP in the notification area when Windows starts, with the audio devices used last** (on by default).
  This can be changed later in the Setup window.

DJAP is installed in `C:\Program Files\DJAP`. Installing a newer version over an older one keeps all settings and
own loudness presets. If DJAP is running, the setup asks to close it first.

### 2.3 The first start

At the very first start no audio device has been chosen yet, so the **Setup window** opens by itself. Choose the
processing (two decks or one channel), the audio API and the devices, then press **Start audio** - see chapter 3 and
chapter 5.

### 2.4 The notification area

DJAP lives in the notification area (the icons next to the clock). Closing or minimising the main window hides it
there; **the audio goes on**. The first time this happens a message says so.

- **Click** the icon to show the window again.
- **Right-click** the icon for its menu: *Open DJAP*, *Setup...*, *Health...*, *About DJAP...*, *Shutdown*.
- The icon's tooltip shows whether the audio runs and each deck's loudness preset and EQ (or "bypass").

DJAP really ends only with **Shutdown** (from the icon's menu or the main window's right-click menu), when Windows shuts
down, or when a setup closes it. Before it stops, the audio fades out over 10 ms, so there is no click.

Only one DJAP runs at a time: starting it a second time brings the running one to the front.

### 2.5 Starting with Windows

With "Start DJAP when Windows starts" on (Setup window, or the setup's option), DJAP starts hidden in the
notification area when you log on, and starts the audio with the devices of the last session if the audio was
running when it was last closed. Devices that are not ready yet right after logging on are tried again every 5
seconds (5.1, *Try again for*). If you stopped the audio before closing DJAP, it stays stopped at the next start.

Windows' own list of startup apps (Settings > Apps > Startup) can switch it off too; DJAP shows that as off.

### 2.6 Updating

DJAP checks once a day whether a newer version has been published and tells you; installing it takes one click.
See chapter 11.

### 2.7 Removing

Use Windows' Settings > Apps > Installed apps > DJAP > Uninstall. The uninstaller removes the programs, the
shortcuts and the "start with Windows" entry. It then asks whether to delete your settings and own loudness presets too
(`%APPDATA%\DJAP`); answer No to keep them for a later installation.

## 3. Connecting DJAP

### 3.1 DJ set-up with an ASIO interface (two decks)

DJAP needs the two decks as separate stereo signals and gives back two processed stereo signals:

```
deck A source -> interface inputs 1-2 -> DJAP deck A -> interface outputs 1-2 -> mixer / amplifier
deck B source -> interface inputs 3-4 -> DJAP deck B -> interface outputs 3-4 -> mixer / amplifier
```

The channel pairs can be chosen freely in the Setup window (any input pair and any output pair per deck, as long as
the two decks use different output pairs).

Where to take the deck signals from:

- **Before the channel fader and crossfader (pre-fader)** is best: the leveller then settles on a song while you
  pre-listen, and your fader moves are not "corrected".
- **After the fader** also works: the leveller's hold rule keeps fades and cuts from being pumped up, but it is
  never as clean as pre-fader.

EQ kills and filter sweeps look like level changes to the leveller. Deep cuts are caught by its hold rule; with
lighter EQ moves the leveller may make up part of the cut over a few seconds. A slower leveller (loudness window,
Leveller > Speed) makes that less noticeable.

**An ASIO driver usually serves one program at a time.** If your DJ software uses the same interface through ASIO,
DJAP may not be able to open it, or opening it may take the interface away from the DJ software. Use a second
interface, or route the DJ software's deck outputs to the inputs DJAP reads through the interface's own mixer
software. DJAP always asks before it opens a driver.

### 3.2 Windows' own sound (one channel)

To process everything Windows plays (browser, music player, video):

1. Install a virtual audio cable (VAC). It adds a playback device ("Line 1") and a recording device of the same name
   connected to it.
2. Make the cable's playback device the **default playback device** in Windows' sound settings (the **Sound settings**
   button in DJAP's Setup window opens them). All Windows sound now goes into the cable.
3. In DJAP's Setup window choose **Processing: One channel**, **Audio API: WASAPI**, as **Input** the cable's recording
   device and as **Output** your speakers or headphones.
4. Press **Start audio**.

With one channel, DJAP follows the Windows volume by default: the keyboard's volume keys and the taskbar slider move
the Volume faders (4.3, 5.2). Without this, the volume keys would turn down the cable and the leveller would turn it
back up.

You can also keep an ASIO interface as the output and take the input from a WASAPI device: choose **Audio API: ASIO**
and **Input from: WASAPI devices** (see 5.1, "Deck inputs"). The two devices run on separate clocks; DJAP corrects
the drift between them at the cost of a buffer (about 15-25 ms with a 10 ms WASAPI input, by the ASIO buffer size;
less with a shorter *Input period*; see chapter 10).

### 3.3 Which audio API?

| API | Latency | Use it for |
|---|---|---|
| **ASIO** | lowest | Audio interfaces with an ASIO driver; the only API where both decks run in one synchronous stream. Best for DJs. |
| **WASAPI** shared | low to medium | Windows' own audio system, shared with other programs. Each deck has its own input and output device. |
| **WASAPI** exclusive | low | As shared, but DJAP takes the devices for itself while the audio runs (DJAP asks first). |
| **DirectSound**, **MME** | higher | Older interfaces; for devices without a good driver. |

With every API the processing itself adds only the limiter look-ahead; the rest of the latency is the devices'
buffers (chapter 10).

With WASAPI, DirectSound and MME a deck's input and output device usually run on clocks of their own (a virtual
cable and a USB headset, a recording device and the PC's speakers), and two clocks always drift apart a little. With
**Drift correction** (Setup window) on *Auto*, the default, DJAP reads the input a little faster or slower - at most
0.2 %, inaudible - so they never drift apart, at the cost of a buffer of about 8 ms (128-frame periods) to 23 ms
(10 ms periods), shown while running. With WASAPI an input and output of the same device (one clock, for example the
inputs and outputs of one USB interface) are recognised and run without the buffer, as one stream - 5 to 13 ms less.
Should such a device still give a short glitch now and then, choose *Always*: then it is corrected too. *Off*: the
input always goes straight to the output with no buffer, and devices on different clocks give a short glitch now and
then.

### 3.4 Test safely

Opening a driver or a device in exclusive mode takes it from other programs, and outputs you think are silent may
still be routed to speakers. For a first test, use outputs nobody listens to, start with a low volume on the
amplifier, and watch the meters before you turn up.

### 3.5 Sample rate, bit depth and the virtual cable

Two numbers describe digital audio:

| | Sample rate (for example 44,100 or 48,000 Hz) | Bit depth (for example 16 or 24 bits) |
|---|---|---|
| What it is | How often per second the signal is measured | How finely each measurement is stored |
| What it sets | The highest frequency that can pass: half the rate | How far the noise floor lies under full scale: about 6 dB per bit |
| 44.1 kHz / 16 bits | up to 22.05 kHz | about 96 dB |
| 48 kHz / 24 bits | up to 24 kHz | about 144 dB in theory (real converters reach 110-120 dB) |
| Audible difference? | No: hearing ends around 16-20 kHz | Only when the sound is turned down and later up again along the way |

**Sample rate: one rate through the whole chain.** 44.1 and 48 kHz both cover all you can hear; the difference
between them is inaudible. What can be heard is a conversion between rates: every device or program that runs at
another rate than the music resamples it, and a simple resampler (the virtual cable's own is linear) dulls the
highest tones or adds faint tones that do not belong to the music. Choose the rate of your music - 44.1 kHz for CDs
and most MP3s, 48 kHz for video - and set it everywhere: the player or DJ software, Windows' default format of the
cable (both its playback and its recording device), the cable's format range, and DJAP's Setup window. Higher rates
(88.2 or 96 kHz) are not needed for DJAP: the soft clipper and the exciter already work at 2 to 8 times the rate
inside (5.1, Oversampling). At the same buffer size in frames a higher rate gives a little less latency in
milliseconds, but the difference is tiny (64 frames: 1.45 ms at 44.1 kHz, 1.33 ms at 48 kHz).

**Bit depth: 24 bits on the cable.** As a final format 16 bits is enough - a CD's noise lies 96 dB under full scale.
The trouble is a level that is turned down along the way and up again later: the noise of 16 bits comes up with it.
With Windows' sound through a virtual cable that happens: the Windows volume turns the sound down before the cable
(at 30 % by roughly 20 dB), DJAP undoes that at its input when the outputs follow the Windows volume (5.2), and the
leveller may lift a quiet passage by up to 12 dB more. In 16 bits the noise floor can then come up from -96 to
about -65 dB, audible in quiet passages, fades and breaks. With 24 bits it starts about 48 dB lower and stays far
under hearing. DJAP itself computes in 32-bit floating point and asks Windows for 32-bit floating-point samples;
nothing is lost there. The virtual cable carries no floating-point formats: 24 bits is its best.

The virtual cable's settings, step by step and with pictures, are in 3.6.

### 3.6 Setting up the virtual cable (VAC), step by step

<img src="images/vac-logo.png" width="64" alt="Virtual Audio Cable">

A virtual cable brings sound from one program to another inside the computer: what a player or Windows plays into
the cable's **playback** device comes out of its **recording** device, where DJAP picks it up. VAC (Virtual Audio
Cable, by Eugene Muzychenko - <https://vac.muzychenko.net/en/>) adds one or more such cables, called *Line 1*, *Line 2* and so on. The Lite version has one cable; the full
version more - two decks from one DJ program that sends each deck to its own output need two.

The settings below were measured with DJAP: a 1 kHz tone through the cable, recorded at each setting (chapter 10
and the technical manual, 17).

**Step 1 - VAC's Control Panel.** Start *VAC Control Panel* from the Start menu (*Virtual Audio Cable*), as
administrator (right-click: *Run as administrator*) - a change of the number of cables restarts the driver, which
needs it. Stop DJAP's audio and the player first: most cable settings cannot change while the cable is in use. Click
the cable in the list (for example cable 1), set the values in the *Cable* group as in the table, and click **Set**
in that group.

![VAC's Control Panel: cable 1 selected and in use at 44100 Hz / 24 bits, both cables at Ms per int 1 (for a 4 ms input period in DJAP)](images/vac-control-panel.png)

| Setting | Choose | Why |
|---|---|---|
| **Cables** (Driver group) | as many as you need, usually 1 or 2 | each cable is a pair of Windows devices; more than needed only slows Windows' device lists |
| **SR** (format range) | your music's rate at both ends, for example 44100 .. 44100 | one rate, so nothing in the cable or in Windows has to convert (3.5) |
| **BPS** (format range) | 16 .. 24 | the cable may carry 24 bits; it has no floating-point formats, so 24 is its best (3.5) |
| **NC** (format range) | 1 .. 2 | stereo |
| **Ms per int** | **3** with DJAP's *Input period* at Windows' 10 ms or 8 ms; **1** for 6, 5 or 4 ms | the cable's own timer: it fills its buffer this often. DJAP's input period must span 3-4 ticks of it - measured: at 3 ms an 8 ms period or longer is clean, at 1 ms 4 ms or longer; shorter periods click or sound distorted. 1 gives the system more timer work: use it only for a short input period |
| **Max inst** | leave it (20) | how many programs may open the cable at once |
| **Capture port / Render port** | Auto (it shows **WR**: WaveRT) | the most efficient kind, with notification events - what Windows' low-latency mode needs |
| **Min RT buf** | No | a minimum buffer for programs that talk to the driver directly; it does not affect Windows' audio engine, which DJAP uses |
| **Packet mode** | off (both) | on, it guards against lost data but makes the driver report false over- and underflows when the margin is short, and the resynchronisation clicks |
| **Stream fmt limit** | Cable range | streams may use only the formats set above |
| **Clock corr ratio** | 100.0000000 | DJAP measures and corrects the drift between the cable and the output itself; a second correction would work against it |
| **Volume control** | off | the samples pass unchanged (bit for bit) and it costs no CPU |
| **Channel mixing** | on | the standard conversion when a program plays mono into a stereo cable |
| **Enable spk pin**, **Use PortCls** | off | not needed |
| **Worker threads**: Up to, Prio (Driver group) | Auto, Auto | the driver's own choice per processor |

**Step 2 - Windows' Sound settings.** Open *Sound settings* (the button in DJAP's Setup window or in VAC's panel, or
right-click the speaker in the taskbar) and then *More sound settings* for the classic Sound dialog (or directly: the
**Audio properties** button in DJAP's Setup window).

- On the **Playback** tab, double-click the cable (*Line 1 (Virtual Audio Cable)*), tab **Advanced**: *Default
  Format* **24 bit, 44100 Hz (Studio Quality)** - or the rate of your music. Leave the two *Exclusive Mode* boxes on.
  On the tab *Enhancements* (if it is there): all off.

![The cable's playback device, Advanced tab: 2 channel, 24 bit, 44100 Hz (here the cable was renamed "VAC-Line 1" in Windows; the name does not matter). Used with permission from Microsoft.](images/windows-line-playback.png)

- On the **Recording** tab, double-click the same cable, tab **Advanced**: the same format, **24 bit, 44100 Hz**.
  Tab **Listen**: *Listen to this device* **off** - on, Windows plays the cable to the speakers itself as well, and
  you hear everything twice (once without DJAP's processing).

![The cable's recording device, Advanced tab: the same format (the Listen tab next to it: "Listen to this device" off). Used with permission from Microsoft.](images/windows-line-recording.png)

- For **Windows' own sound** through DJAP (one channel, 3.2): make the cable's playback device the **default
  playback device** (right-click it: *Set as Default Device*). For a **player or DJ software**: choose the cable as
  that program's output instead, and keep your normal default device.

**Step 3 - DJAP's Setup window.** With an ASIO interface for the output:

![DJAP's Setup: ASIO output, WASAPI input from the cable](images/setup-wasapi-input.png)

1. **Audio API: ASIO**, the interface's driver.
2. **Deck inputs: WASAPI devices (drift-corrected)**; as each deck's input the cable's recording device (*Line 1
   (Virtual Audio Cable)*; with two cables deck B on *Line 2*).
3. **Input period**: *Windows' default (10 ms)* is always safe. With **Ms per int 1** in VAC, **4 ms** saves about
   12 ms of latency; with **Ms per int 3**, at most **8 ms** (saves about 4 ms).
4. **Sample rate**: the same as in steps 1 and 2. **Buffer size**: the interface's preferred one, 64 or 128 frames
   for low latency.
5. **Start audio**.

Without an ASIO interface (WASAPI as the whole route): **Audio API: WASAPI**, each deck's input the cable's
recording device and its output the speakers; *Drift correction* on *Auto* (3.3).

**Step 4 - Check.**

- In VAC's panel the cable's row shows *Current format* **ExtPCM/44100/24/2** (the format in use), *Rc stms* and
  *Pb stms* 1 or more (DJAP recording, the player playing), and empty **Oflows / Uflows** columns. Counts there mean
  the cable was not served in time.
- In DJAP's **Health** window (8.3): per deck the latency, *input* about the chosen period (4.0, 8.0 or 10.0 ms), the drift
  in ppm (tens of ppm are normal: the cable and the interface run on clocks of their own), and **underruns 0**. Two
  messages can appear: "the input runs at Windows' default period" (Windows' short periods need the cable at the
  same rate in Windows as the interface - the message says when that is the cause) and "N input blocks came twice
  lately" (the cable's timer is too slow for the period: choose a longer period, or Ms per int 1). The second goes
  away by itself 20-40 s after the last such block.
- Press **Reset counters** and let it run while you listen; after half an hour *underruns* and *late* should still be 0.

**When something is wrong**

| What you notice | Cause | What to do |
|---|---|---|
| Distorted or crackling sound right after choosing a short input period | the cable's timer is slower than the period needs | Ms per int 1 in VAC, or a longer input period (8 or 10 ms) |
| Everything twice, once unprocessed | *Listen to this device* is on for the cable's recording device | turn it off (step 2) |
| DJAP's input shows "(not found)" | the cable was renamed, reinstalled, or chosen under another API | choose it again in Setup |
| Muffled highs, or noise in quiet passages | the cable at 16 bits, or another rate than the music | steps 1 and 2: 24 bits, the music's rate everywhere |
| Counts in VAC's *Oflows* / *Uflows* | a program did not keep up with the cable | they may appear when a stream starts or stops; growing counts while playing: a longer input period |

## 4. The main window

![The main window with two decks: deck A playing the sound Zwolle (Medium with Auto), its volume linked - one fader for both channels at -3.5 dB, the blue mark the right channel's -10 dB; deck B on Groningen (Very Loud with Bass+) without input yet, two faders, unlinked, R off and Mono on: the whole sound on the left speaker](images/main.jpg)

The main window shows one strip per deck (one strip, "Channel", over the whole width with one channel). The window has
no menu bar: **right-click anywhere in it** for *Setup...*, *Health...* (what runs, the counters and their graphs:
8.3), *About DJAP...* (the version, the settings file in use,
the copyright and licences with the ASIO Compatible logo, the updates, a link to DJAP's GitHub page - source, releases and manuals - and a Disclaimer button) and *Shutdown*. Every control has a tooltip that explains it
when the mouse rests on it. The window can be made as large as you like; it cannot be made smaller than the size
that still shows every meter row and a readable spectrum.

With two decks, on Windows 11, a window that belongs to one deck has a title bar in that deck's colour with white
text: deck A blue, deck B red. That is the Sound window, the loudness and EQ windows and the spectrum window. Such a
window opened again for the other deck takes that deck's colour, and the spectrum window changes colour with its
A / B buttons. The main window, the analysis window (both decks), Setup, Health and About keep the normal title bar,
and so does every window with one channel and on Windows 10. When Setup switches between two decks and one channel,
the open windows change at once.

### 4.1 The deck strip

- **Title row.** The deck's name and its route on two lines, for example `In: ASIO: inputs 1-2` above `Out: ASIO:
  outputs 1-2`, or with other APIs the device names (a name too long for the window ends in "..."; the Setup window
  shows it whole). With linked presets deck B shows "linked to deck A".
- **Analysis** opens the analysis window (8.1).
- **Bypass Off / Bypass On.** Green "Bypass Off": the deck is processed. Red "Bypass On": the deck's input goes out
  unprocessed, delayed by the look-ahead, at the deck's Volume faders (they and the Windows volume still work). The processing runs on unheard, so that switching back is seamless - the
  leveller and the compressors are already where the music needs them. The deck's graphs turn grey meanwhile: the
  analysis window (8.1), the graphs of the loudness and EQ windows (6.2) and the spectrum window (8.2). A
  click switches it; saved per deck.
- **Sound** and its **Edit...** button: the deck's sound - a loudness preset (the loudness and dynamics, chapter 6)
  with an EQ (the tone, chapter 7) under one name - and the Sound window (4.6). Beside the button the sound's two
  parts, for example "Medium, Auto" - and "(10 bands)" after the EQ when its Bands is a count of its own (7.3).

A new sound is heard at once, without a click.

### 4.2 The bass settings

Four settings for the most-used bass values, in the spectrum window (8.2: a click on the meter panel's spectrum
opens it) as sliders - the bass level and frequency also as the blue point in its graph - and in the plug-in's window (9). They change the loudness preset or the EQ itself, so every deck using that
loudness preset or EQ changes with it. A change is heard while dragging and saved when the slider is let go. Arrow keys and
Page Up / Page Down step the slider that has the focus.

| Slider | Range | What it does | Belongs to |
|---|---|---|---|
| **Bass level** | -12 .. +12 dB | More or less bass below the bass frequency (the EQ's bass shelf). The leveller keeps the loudness, so this changes the balance, not the volume. 0 dB = off. | EQ |
| **Bass enhancer** | 0 .. 100 % | Strength of the bass overtones, so the bass is heard on small speakers. 0 % switches the enhancer off; more switches it on. | loudness preset |
| **Bass width** | 0 .. 100 % | Stereo width of the bass: 0 % = bass in mono (tighter in a club, safe on mono systems), 100 % = as recorded. Moving it switches the stereo-width stage on. | loudness preset |
| **Bass frequency** | 40 .. 250 Hz | Where "bass" ends for the three sliders above: the EQ's bass corner and, within their own ranges, the enhancer's frequency (60-160 Hz) and the width stage's bass split. Each can be set separately in the loudness preset and EQ windows. | both |

### 4.3 The meter panel

The dark panel under the Sound list shows what the deck is doing.

**LED bars, left.** *In L / R* is the input level (sample peak in dBFS, including the loudness preset's input gain); *Out L /
R* is the output level (true peak in dBTP). Lit segments show the level; the zone colours show amber and red near the
top (input: amber from -6, red from -1 dBFS; output: amber in the last 3 dB below the ceiling, red above it). A
single LED holds the peak for 1.5 s. Across each pair a **white** line shows the momentary loudness and a **yellow**
line the target loudness. Across *In* a **blue** line shows the loudness preset's input gain (dB: at -3 dB the input's
0 dBFS lands there); across *Out* a **red** line shows the limiter's ceiling, whose value (for example -1.0 dBTP) is
also written under the **Limiter** row. The scale on the left is in dB, the one on the right in LUFS; they share one
axis, so the white line can be compared with the bars and with the target directly.

**Volume faders.** Beside the Out bars: the deck's volume, an **L** fader for the left channel and an **R** fader for
the right one, with their values above them. At the top, **0 dB**, is the most - the level the processing makes; at
the bottom is **off**: no audio. The scale is a mixer's: fine near the top (0, -5, -10, -20 dB), where a volume is
set, coarser further down (-30, -40, -60 dB), then off. The faders turn the output down after the limiter - only
down, so the ceiling holds - and the Out bars and their loudness line show the result at once, without a click. Drag
a fader, click in its slot to move it there, or turn the mouse wheel over it (0.5 dB a step near the top, larger
steps lower down); a double-click sets it back to 0 dB. With **Link** (the check box under them, on at first) the
panel shows one narrow fader for both channels, its cap marked **LR**: it moves both, as two faders under one hand. A
difference between them stays - the cap stands at the louder channel, and a blue mark in the slot shows where the
other one is - until one reaches the top or the bottom; drawn all the way down, both are off. Without Link there are
two faders, **L** and **R**, each moving on its own, for example to even out a louder speaker on one side. The faders are the deck's own: choosing another sound leaves them
where they are, and they are saved with the deck (13). They work while the deck is bypassed too: its input then goes
out at their volume (at 0 dB bit for bit). They are not the loudness preset's **Output gain** (6.3), which goes with the preset; the two add up.
With **"The outputs follow the Windows volume"** on (5.2) the Windows volume moves them - the keyboard's volume keys,
the taskbar slider. Windows' slider is the faders' travel: 100 % is the top, 0 % is off, about 50 % is -17 dB and 20 %
-33 dB, and every press of a volume key (2 %) moves the faders as far - a small step near the top, larger ones low
down, -56 dB at 2 % and only then off. The louder fader of each deck goes there, the other one as far, as with Link,
so a difference between left and right stays. By hand they move as before, until the Windows volume changes again.
A change of the faders - by hand, by a key - glides in over about 40 ms, so a held key is a smooth ramp.

**Mono.** The box under Link, off (stereo) by default. On: the deck's left and right are mixed, (L + R) / 2, and both
of its outputs carry that one sound - for a mono sound system, or a speaker on one side only (with the other fader
off, as deck B in the picture). It works from the deck's input on, so the leveller keeps the loudness on target (a
mono mix of wide music is a little quieter before it) and the limiter its ceiling. Switching glides in over 20 ms.
Bypass stays the stereo input (the box is grey then). Each deck has its own; it is saved with the deck (13).

**Stage rows, right.** What each stage does now:

- **Leveller** - its gain, up (right of 0) or down (left), over its range.
- **Noise** - how far the noise reduction has turned its most reduced band down, 0 to 24 dB (6.3). Mostly empty
  while music plays; it fills in pauses and quiet passages.
- **Compressor**, **De-esser**, **Clipper**, **Limiter** - gain reduction, 0 to 12 dB.

A stage that is switched off in the loudness preset is shown greyed out.

**Spectrum.** The frequency content of the input (**original**, orange) and the output (**processed**, turquoise),
20 Hz to 20 kHz. The MB Compressor is drawn in it: its bands (dotted lines at the splits, band numbers at the top)
and each band's gain now as a line over the band's range (purple, like the bands), up or down by up to 12 dB. The **EQ**
(yellow) is the deck's EQ as one curve on the same scale, the auto tone's corrections of the moment included
(its points and per-section curves are in the spectrum window, 8.2); in Bypass it is not drawn.

**Clicking in the panel** opens the setting behind it: a stage row opens the loudness window on that stage's tab, the
In bars open the General tab (input gain, target), the Out bars the Limiter tab (ceiling), the spectrum the spectrum
window (8.2).

### 4.4 The status bar

The Windows volume (or "muted") and DJAP's CPU use, as a share of the whole computer as Task Manager shows it (two
decks take a few percent of one processor core, so well under 1 % on a computer with many cores). While the audio
runs, then *audio X % of core N*: the processing's share of the one core the audio thread runs on, averaged over a
second, and which core that is - with "(P-core)" or "(E-core)" on a processor with both kinds (Windows may move the
thread between cores; the number is where the last period ran). With WASAPI each deck has its own thread: the share
is that of both together, the core deck A's. This share against 100 % is the room left; *heaviest* in the
Health window (8.3) shows the worst single period. After them, only
when there is one: an error, a start that is being retried, a settings file that could not be saved, a new version.
The audio's choices - devices, sample rate, buffer size - are in the Setup window (chapter 5); what runs, its latency and
drift and the health counters are in the Health window (8.3).

### 4.5 Linked presets

With "Deck A and deck B use the same loudness preset and EQ" on (Setup window), the main window shows one set of controls - deck A's
sound, its Edit button and Bypass - and they count for both decks (the spectrum window's bass sliders
too). Deck B's strip shows only its route
and its meters.

### 4.6 Sounds and the Sound window

![The Sound window: Zwolle with its loudness preset and EQ](images/sound.jpg)

A **sound** is a loudness preset and an EQ together under one name: what a deck plays. Twelve are shipped, named
after the provincial capitals of the Netherlands, from the quietest loudness to the loudest. The output is the
loudness preset's target (6.1); the EQ changes the tone, not the loudness (7.1):

| Sound | Loudness preset | EQ | Output | What you hear, and when |
|---|---|---|---|---|
| **Leeuwarden** | DAB+ | Neutral | -23 LUFS | Broadcast the EBU R 128 way: every song keeps its dynamics and its own tone, only moved to the target slowly. For music that must stay natural. Quiet next to the others: turn the amplifier up. |
| **Den Haag** | Gentle | Warm | -18 LUFS | Background music and dinner: calm, gentle levelling, most of the dynamics kept, and a fuller, softer tone that does not tire. |
| **Middelburg** | Gentle | Quiet | -18 LUFS | Den Haag's calm levelling for music played softly (a shop, a restaurant, late at night): deep bass and highs are added so the music stays full when turned down. At a normal volume that is too much bass - choose Den Haag. |
| **Haarlem** | Light | Vocal | -16 LUFS | Speech and singing in front - announcements, karaoke, vocal music: a little more even than Gentle, still natural, with the de-esser on and the voices lifted out of the mix. |
| **Maastricht** | Light | Oldies | -16 LUFS | Old recordings of the 60s and 70s: Light's natural dynamics, and each song's thin or flat tone filled out (the auto tone, a little sub bass). |
| **Assen** | Web Stream | Less mid | -16 LUFS | An internet stream, or a recording that will become an MP3 / AAC file: no clipping and the ceiling at -2 dBTP, so the coding does not distort; a cleaner, less boxy middle. |
| **Zwolle** | Medium | Auto | -14 LUFS | All-round, for a playlist of mixed origin: the loudness of the streaming services, even and full, and each song's tone pulled towards a well-balanced production - a thin record gets more bass, a dull one more highs. |
| **Lelystad** | Medium | Neutral | -14 LUFS | The plain middle, and what a new deck plays: Medium's loudness and density with each song's own tone untouched. For well-produced music, and the start for a sound of your own. |
| **Arnhem** | FM Station | Bright | about -13 LUFS | The sound of an FM station: dense and fast, a full low end and a bright, open top. It sounds like FM; it is not a signal for a transmitter. |
| **Utrecht** | Loud | Bass+ | -12 LUFS | Parties and noisy rooms: dense and punchy, harder compression and more clipping, with 5 dB more bass. |
| **'s-Hertogenbosch** | Loud | Warm | -12 LUFS | Parties, warmer: as loud and dense as Utrecht, but fuller and softer instead of only more bass - for bright or thin mixes and a long night. |
| **Groningen** | Very Loud | Bass+ | -10 LUFS | Clubs and loud venues: close to modern club masters, very dense with little dynamics left, and 5 dB more bass. On long listening it can tire. |

Two decks on sounds of different output play at different loudness: from Zwolle (-14 LUFS) to Groningen (-10 LUFS)
the mix jumps 4 dB. For a mix from deck to deck, give both decks sounds of the same output, or turn the louder
deck down with its Volume faders (4.3).

Your own sounds follow in the list. A deck's **Edit...** button opens the Sound window on its sound:

- **Sound** - the sound shown (choosing one here only shows it; the main window's list chooses what a deck plays),
  with **Save as...** (a new sound of these two parts - the deck it was opened from moves to it), **Rename...** and
  **Delete** (your own sounds; a deck that used a deleted sound goes to Lelystad) and **Reset sound** (a shipped sound
  back to its shipped two, your own to the two it was saved with). The line under it says who uses the sound.
- **Loudness** and **EQ** - the sound's two parts, each with its list and an **Edit...** button that opens the
  loudness window (6.2) or the EQ window (7.2) on it, and what the chosen one does. A part that differs from the
  sound's reset is in bold.

A change is heard at once on every deck that uses the sound, and saved at once - the sounds are kept in the settings
file with the presets (13). The plug-in has its own sounds and presets (9.3). A settings file of a version before the sounds keeps what each
deck played: the deck shows the sound that holds its loudness preset and EQ, or - when none does - the two in
brackets, for example "(Gentle, Bright)"; Save as makes a sound of them.

## 5. The Setup window

![The Setup window](images/setup.jpg)

Right-click the main window (or the notification-area icon) and choose **Setup...**. Every choice is saved at once.
While the audio runs, a new device, channel pair, sample rate, buffer size or input API is applied at once by starting
the audio again (a short fade-out and fade-in).

### 5.1 Audio

| Row | What it does |
|---|---|
| **Processing** | *Two decks* (deck A and deck B, each its own input, output and loudness preset) or *One channel* (one stereo processor, for example for what Windows plays). |
| **Audio API** | ASIO, WASAPI, DirectSound or MME (see 3.3). Choosing another API stops the audio. **Exclusive** (WASAPI only): lower latency, but the devices are taken from other programs while the audio runs. |
| **Drift correction** (WASAPI, DirectSound, MME) | *Auto* (default): each deck's input is read a little faster or slower so that an input and output device on different clocks never drift apart; adds a buffer of about 8-23 ms (smaller with a smaller buffer size). WASAPI leaves an input and output of the same device as one stream without it. *Always*: also those. *Off*: no buffer, but a glitch now and then unless input and output are the same device (see 3.3). Changing it while the audio runs starts the audio again. |
| **Deck inputs** / **Input from** (ASIO only) | Where the decks' inputs come from: *ASIO input pairs*, or devices of WASAPI, DirectSound or MME (drift-corrected; adds a buffer of about 15-25 ms with a 10 ms input, by the ASIO buffer size). The outputs stay ASIO. |
| **Input period** (ASIO with WASAPI inputs; in the place of Drift correction) | How often Windows hands over the input's sound. *Windows' default (10 ms)*, the default. *8, 6, 5 or 4 ms*: through Windows' low-latency mode - the period counts twice (the input's own latency and the drift buffer), so they save about 4, 8, 10 or 12 ms. It needs a device that has that mode, set in Windows' sound settings (*Advanced*) to the same sample rate as the ASIO interface; otherwise the input keeps 10 ms, and the Health section then says "the input runs at Windows' default period" with the cause it found (another rate in Windows, no fitting step, or the device kept its default). When the device runs another length than chosen (its own step), Health shows both; when input blocks arrive twice - the device read faster than it is filled - Health counts them and, from three in the last 20-40 s on, advises a longer period or a faster cable timer (a steady test tone or a constant offset is not mistaken for this). A virtual cable's own timer must tick at least 3-4 times per period - measured with a tone through the cable: with its timer at 3 ms (VAC: *Ms per int*) clean from 8 ms, at 1 ms clean from 4 ms; shorter periods give clicks and distorted sound (see 3.5). The input's latency in Health is the block size measured as it arrives. `DJAPCmd --devices` lists the periods Windows allows each input. Try it while you listen and watch the underruns; changing it while the audio runs starts the audio again. |
| **ASIO driver** | The installed ASIO drivers. **Open driver** opens it (DJAP asks first: it may take the interface from other programs); **Close driver** releases it; **Control panel** opens the driver's own settings (buffer size, clock source). Under it: the driver's state. |
| **Deck A / B input**, **output** | ASIO: a channel pair per deck, with the driver's channel names once it is open. Other APIs: an input and an output device per deck; *(none)* = the deck does not run. A saved device that is not connected shows "(not found)". |
| **Sample rate** | 44.1, 48, 88.2 or 96 kHz. ASIO uses this rate if the driver accepts it, else the interface's own rate. Other APIs convert when a device runs at another rate. |
| **Buffer size** | ASIO: the driver's preferred size, or a size it allows. WASAPI (shared): the sizes the deck's output device itself allows, so the size you pick is the one the stream gets; the device's own period is marked. DirectSound and MME: the period asked of Windows. Smaller = less latency, more risk of dropouts (watch Health). |
| **Look-ahead** | The limiter's look-ahead: 0, 1.5 (default), 2, 3 or 5 ms, the same for both decks. Longer handles peaks more gently. Every choice above 0 limits the true peak; at 0 ms the limiter holds only the sample peak (true peaks can pass the ceiling) and adds no delay. Changed at once with a short fade. (The former 0.5 and 1.0 ms were too short for the true-peak detector and are now 1.5 ms.) |
| **Oversampling** | 2x, 4x (default) or 8x, both decks: how many times the sample rate the soft clipper and the exciter work at. Their overtones above the audio band would fold back as harsh tones that do not belong to the music; 2x leaves a rest on hard-driven high tones (about 40 dB under a 15 kHz tone), 4x and 8x take it away (60 to more than 100 dB under) at a little more CPU. Adds no latency. Changed with a short fade of those two stages. |
| **The LEDs** before the input, output and fallback lists | **Green**: the device is there (online). **Red**: it is not among the devices now - switched off, unplugged, out of reach. **Grey**: not known - an ASIO driver that is installed but not open. DJAP looks every 3 seconds while the Setup window is open. |
| **Try again for**, **Fallback 1 output**, **Fallback 2 output** (WASAPI, DirectSound, MME) | Two rows right under the input and output rows, each with *Try again for* on the left and a fallback output on the right, under the outputs. When a device goes away while the audio runs - a Bluetooth headset switched off - DJAP tries the chosen devices again every 5 seconds, for the time of the first row (1 (default), 2, 5, 10 or 30 minutes). After it, the sound goes to **fallback 1** if a chosen output is still gone, and back by itself as soon as that output returns; the main window's route and the status say so. When fallback 1 cannot play either - not there, or gone too - DJAP tries again for the time of the second row (also 1 minute by default), counted from that moment, and then plays on **fallback 2**. While it plays on fallback 2, the sound moves up to fallback 1 as soon as that is there, and back to the chosen output as soon as that returns. Behind each *Try again for* a countdown shows the time left before its fallback
(*On fallback* while it plays there, *Trying* when there is nothing to go to). *(none)*: no fallback in that row; with neither, DJAP goes on trying. When the audio starts with DJAP and a chosen output is not there, or you press **Start audio** while it is not there
(the headset is off), the sound goes at once to the first fallback that is there, and to the
chosen output as soon as it is there. A Start that fails (WASAPI, DirectSound, MME) shows why in the status and keeps
trying, with the countdown. **Stop audio** ends the tries. Do not choose the virtual cable you use as an input: DJAP would hear itself, so it does not use such a fallback. With ASIO there is no fallback (the driver is the only output); a stopped input is tried again for 5 minutes. |

### 5.2 Options

- **Deck A and deck B use the same loudness preset and EQ** - linked presets (4.5).
- **The outputs follow the Windows volume (volume keys, taskbar) and mute.** The volume of Windows' default playback
  device moves the Volume faders of the main window (4.3): Windows' slider is their travel (100 % the top, 0 % off,
  every press of a volume key as far); the louder fader of each deck goes there, the other one as far, so a
  difference between left and right stays; by hand they move as before, until the Windows volume changes again. Switched on, the faders take the Windows volume at once. The mute silences the outputs after the processing
  and leaves the faders where they are. Never up: the ceiling holds. If the default playback device is the virtual
  cable DJAP reads, and Windows turns that cable down in software, DJAP undoes that at its input, so the processing
  still sees the music's own level. One choice per mode: on by default with one channel, off with two decks (a key on
  the keyboard should not move a DJ's outputs).
- **Start DJAP when Windows starts** (2.5). Stored in Windows' list of startup programs, not in the settings file.
- **Show tooltips** - on (the default): every control explains itself when the mouse rests on it. Off: no tooltips
  in any window. The plug-in follows the setting the next time it is loaded.

### 5.3 Updates

- **Check GitHub for a new version once a day** (among the switches) - on by default.

The rest is in the **About DJAP** window (right-click the main window or the notification-area icon: *About
DJAP...*):

- **Check now** asks at once.
- **Install update** downloads and installs a newer version (chapter 11). Greyed when there is nothing newer.
- The text beside the buttons shows this version and what the last check found.

### 5.4 Start and stop

Right under Look-ahead and Oversampling:

- **Start audio** starts the audio with the choices above (with WASAPI exclusive it asks first).
- **Stop audio** fades out and stops.
- **Audio properties** opens Windows' Sound window (playback and recording devices, their levels and formats) and
  **Sound settings** Windows' Sound settings page (where Windows plays its sound, its volume). Both are Windows' own:
  DJAP changes nothing there.

### 5.5 Factory reset

Under the switches, **Factory reset...** puts the loudness presets, EQs and sounds back as they were shipped:

- every shipped loudness preset and EQ gets its shipped values back, and every shipped sound (the twelve, 4.6) its
  shipped loudness preset and EQ;
- your own loudness presets, EQs and sounds are deleted;
- a deck that plays one of your own sounds (or a loudness preset and EQ chosen apart) goes to Lelystad (Medium,
  Neutral); a deck on a shipped sound keeps it, with its shipped loudness preset and EQ.

Nothing else changes: the audio settings, the decks' Volume faders, Mono and Bypass, the switches and the windows'
places stay. The plug-in keeps its own settings (9.3); its Setup window has a Factory reset of its own (9.2). DJAP
asks first and names what will be deleted (*No* is the default button). Before the reset it keeps a copy of the
settings file as it is, beside it:
`DJAP-before-factory-reset.ini` (in `%APPDATA%\DJAP` for an installation; a later reset replaces it). To go back:
close DJAP (right-click: *Shutdown*), delete `DJAP.ini` and rename the copy to `DJAP.ini` (chapter 13).

### 5.6 Status

At the bottom of the window: whether the audio runs, and a message when it could not start or the settings could not
be saved. The latency, the drift, the counters and their graphs are in the Health window (8.3).

## 6. Loudness presets and the loudness window

### 6.1 The shipped loudness presets

A loudness preset holds the target loudness and every value of every stage. Five loudness presets are named by strength, three by the
medium they imitate. In the loudness preset lists they appear from the quietest output to the loudest:

| Loudness preset | Output | Character |
|---|---|---|
| **DAB+** | -23 LUFS | Digital radio the EBU R 128 way: the music keeps its dynamics; songs are moved to the target slowly instead of squashed; only passages above -18 LUFS are compressed; no MB Compressor, clipping or exciter. Quiet next to the others: turn the amplifier up. |
| **Gentle** | -18 LUFS | Easy listening: songs are brought to one loudness slowly and gently, most of the dynamics stay. Light compression, 3 MB Compressor bands, no clipping. For background music and quiet rooms. |
| **Light** | -16 LUFS | A little more even and present than Gentle, still natural. 4 MB Compressor bands, the de-esser and a touch of clipping. |
| **Web Stream** | -16 LUFS | Internet radio, podcasts, MP3 / AAC files: like Light but without clipping and with the ceiling at -2 dBTP, because lossy coding raises peaks and turns clipping into audible distortion. |
| **Medium** | -14 LUFS | The usual loudness of streaming services: even and full without sounding squashed. 5 MB Compressor bands, a little exciter, the de-esser. A good start for most music. |
| **FM Station** | about -13 LUFS | The sound of an FM station: processed like a loud station (fast, dense 5 bands, full low end, slightly wider, hard clipping, highs held down) and then turned down 4 dB, as the transmitter's power limit does. It sounds like FM; it is not a signal ready for a transmitter. |
| **Loud** | -12 LUFS | Dense and punchy: earlier and harder compression, 6 MB Compressor bands, bass enhancer and exciter, more clipping. For parties and noisy rooms. |
| **Very Loud** | -10 LUFS | Close to modern club masters: very dense and loud, little dynamics left. 7 MB Compressor bands, the strongest compression and clipping. For loud venues; on long listening it can tire. |

All loudness presets have a limiter ceiling of -1.0 dBTP except Web Stream (-2.0 dBTP).

The main values (`DJAPCmd --presets` lists them for the loudness presets on your computer, including your own):

| Loudness preset | Target LUFS | Leveller range / speed | Compressor threshold / ratio | MB Compressor bands | Clipper drive | Ceiling dBTP |
|---|---|---|---|---|---|---|
| DAB+ | -23 | 15 dB / 0.5 dB/s | +5 LU / 2.0 | off | off | -1.0 |
| Gentle | -18 | 12 dB / 0.5 dB/s | +6 LU / 1.5 | 3 | off | -1.0 |
| Light | -16 | 12 dB / 1.0 dB/s | +4 LU / 1.8 | 4 | 1 dB | -1.0 |
| Web Stream | -16 | 12 dB / 1.0 dB/s | +4 LU / 1.8 | 4 | off | -2.0 |
| Medium | -14 | 12 dB / 1.0 dB/s | +2 LU / 2.0 | 5 | 2 dB | -1.0 |
| FM Station | -9 (out -4 dB) | 12 dB / 2.0 dB/s | -3 LU / 3.5 | 5 | 6 dB | -1.0 |
| Loud | -12 | 12 dB / 1.5 dB/s | 0 LU / 2.5 | 6 | 3 dB | -1.0 |
| Very Loud | -10 | 12 dB / 1.5 dB/s | -2 LU / 3.0 | 7 | 4.5 dB | -1.0 |

These values are starting points; change them to taste.

### 6.2 The loudness window

![The loudness window on the Bass enhancer tab of an own loudness preset, opened from deck B: Amount differs from the value it was saved with - bold, its reset button lit, the tab orange](images/preset.jpg)

In the Sound window (4.6), click **Edit...** next to the loudness preset. At the top:

- **Loudness** - the loudness preset shown; choosing another one here also moves the deck it was opened from to it.
- **Save as...** saves the current values under a new name; the deck moves to the new loudness preset. The values
  it is saved with are its reset values from then on: right after saving nothing is bold. Saving over one of your own
  (Save as with its own name) makes the values of that moment its reset values.
- **Rename...** and **Delete** - for your own loudness presets only. Deleting a loudness preset moves the decks that used it to Medium.
- **Reset loudness** - back to the shipped values. For an own preset the button reads **Reset to saved**: back to
  the values it was saved with.
- Under it, what the loudness preset does to the sound, and "Some values are changed" when they differ from the shipped ones.

Below that, a **tab per stage**. A stage that is switched off says "(off)" on its tab. A tab in **orange** holds
values that differ from their reset values (the bold values below, or a lit reset arrow in its graphs); a tab whose
values are all at their reset values is grey. The EQ window's tabs work the same way. On each tab:

- The stage's **On** check box first.
- A row per value: name, **slider**, the **value** (it can be typed - press Enter or leave the field; a comma counts
  as the decimal sign), the unit, a small **reset** button (back to the reset value; only enabled when the value
  differs, and its tooltip names the reset value) and a short explanation. A value in **bold** differs from its reset
  value: the shipped value of a shipped loudness preset, the value an own one was saved with. The row's tooltip has
  the full explanation and the range. (The Leveller, Noise, Compressor, MB Compressor, De-esser, Stereo width and
  Limiter tabs have no rows but their switch: their values are set in graphs, see below.)
- Under the rows, what the stage does to the sound and what more or less of its values sounds like.

The window can be made as large as you like; it cannot be made smaller than the size that shows every row of the
largest tab and all texts in full (a narrower window is taller, because its texts take more lines).

Every change is heard at once; a dragged slider is saved when it is let go. Values outside the range are limited to
it; text that is not a value gives a warning. Times and frequencies that span a wide range move on a logarithmic
scale.

While the deck is bypassed the tabs' graphs are grey: the stage runs on unheard (4.3, Bypass). Their marks and lines
still drag, so a value can be set before Bypass goes off again. The EQ window's graphs do the same.

### 6.3 All values of a loudness preset

Defaults below are those of Medium.

**General**

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| Target loudness | LUFS | -24 .. -8 | -14 | The loudness every song is brought to (at input gain 0). Higher sounds louder and denser; lower keeps more dynamics. |
| Input gain | dB | -15 .. +18 | 0 | Drives the compressor, clipper and limiter harder: more punch and density; the output gets louder by the same amount. High values squash the sound. |
| Output gain | dB | -15 .. 0 | 0 | A last trim after the limiter, only down, so the ceiling holds. To match another source without changing the sound. (The main window's L and R Volume faders, 4.3, are the deck's own volume on top of it.) |

**Leveller** - the slow hand on the volume.

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | on | |
| Range | dB | 0 .. 15 | 12 | The largest boost or cut. Larger evens out bigger differences between songs. |
| Speed | dB/s | 0.1 .. 6 | 1.0 | How fast the gain may move. Higher reaches a new song's level sooner but can be heard as the volume drifting within a song. |
| Attack | s per 10 dB | 0.2 .. 20 | 1.0 | How fast the gain comes down when a song comes in clearly too loud (after a quiet intro, a break or a silence). Shorter: the loud part is down sooner; longer: a gentler turn of the knob. |
| Release | s per 10 dB | 0.2 .. 20 | 1.5 (Gentle, DAB+: 5) | How fast the gain goes up when the music is clearly too soft (a soft intro, a quiet song after a loud one). Shorter: on level sooner, but the rise is easier to hear; longer: a gentler turn of the knob. |
| Hold below | LU | 5 .. 20 | 10 | Holds the gain while the music is this far under the target: fades and pauses are not pumped up. A quiet part that stays this low for the Quiet wait without fading (a soft intro or verse, a breakdown) is levelled like the rest. |
| Quiet wait | s | 0.5 .. 10 | 1 (Gentle, DAB+: 3) | How long such a quiet part waits before it is levelled. Shorter: a soft intro comes up sooner; longer: the start of a breakdown or a fade is surer to be left alone. |
| After silence | dB | hold, 0 .. 15 | hold | The gain after at least 2 seconds of silence (a stopped deck), where the next song starts (at most the Range). "hold" (the default; its line dragged under the target's line): the gain stays where the last song left it - every song starts as calmly as the last one ended. A number instead: higher means a soft intro is on level at once but a loud song is too loud for its first moments, lower means a gentler start and a soft song that comes up a little later. |
| Window | dB | 0 .. 3 | 1 | While the music stays within this many dB of the target the gain rests: it only drifts, at a tenth of Speed. When the level leaves the window the gain moves at Speed again, all the way to the target. 0: the gain follows every small move (more even, but the gain never stands still); wider: a calmer gain that leaves a song's own ups and downs alone. |

The Window keeps the leveller from working all the time. A song's level wanders a decibel up and down from phrase to
phrase, and a gain that follows all of it is a hand that never leaves the volume knob. On 25 test songs the gain
travelled about 30 dB per minute of music without the window, and about half of that with it at 1 dB - what is left are
the moves that matter, such as a soft intro or a loud chorus.

Attack and Release never move slower than Speed. The Attack also works when the compressor is on: a loud entry that
the compressor would otherwise hold down for many seconds is turned down by the leveller within about a second. After at least 2 seconds of silence (a stopped deck) the gain goes to
After silence. That is "hold" by default: the gain stays where the last song left it, so a new song starts as calmly as
the last one ended and the leveller walks to the target from there at the Attack or Release speed. Set to a number
instead (at most the Range), the gain goes there inside the silence, whatever it was: a soft intro is then on level
from its first moment, but a loud song is too loud for its first 1 to 2 seconds (with the limiter holding the peaks) -
a shorter Attack or a lower After silence shortens that. A shorter gap changes nothing. The defaults were
chosen on 18 songs with soft intros: they bring such an intro to the target about a quarter sooner than before,
without a song coming in louder at its loud part.

![The Leveller tab: the stage's switch and, under it, the four graphs](images/leveller.jpg)

The Leveller tab has no sliders: only the stage's switch, and under it four graphs in which every value is set, with
the music of the deck in them. Every value is a level line (drag it up or down) or an upright line (drag it left or
right); a line is taken anywhere along it, or by its round mark.

- **Level and gain** - the last 30 seconds of the deck, in dB to the target (the dotted line). Grey: the music as it
  would come out without the leveller. Orange: the leveller's gain - above the target's line it turns the music up,
  under it down. The line: the level that comes out, averaged over 3 seconds - what the gain brings to the target.
  The number at the top right is the gain at this moment; "quiet" before it means the music is under Hold below.
  - **Range** - the two outer level lines: the gain stays between them.
  - **Window** - the band around the target: drag one of its edges, or its mark.
  - **Hold below** - the level line under the target: music under it is left alone.
  - **Quiet wait** - the upright line near the right edge, that long before "now"; the thick stretch on the Hold
    below line shows the same time.
  - **After silence** - the level line the gain goes to after a silence. By default it is "hold": the mark sits
    under the target's line and there is no line. Dragged up to a number it can land on the Range's upper line
    (both 12 dB); there the line whose name is nearer is taken (After silence left of the middle, the Range right
    of it).
  - Every line's name carries its value ("Range 12.0 dB"). The legend over the graph lists the five values too;
    the mouse wheel over one of them is one step.
- **Attack**, **Release** and **Speed** - an example and how it comes out over time: music that is 10 dB too loud,
  10 dB too soft, and 3 dB too loud (a small difference, which the gain closes at Speed). Dashed: the music as it
  comes in; the line: as it comes out; the upright line: the time it takes. Drag the upright line, or turn the mouse
  wheel over the graph (0.1 s, 0.1 dB/s). The time axis is logarithmic, so 0.2 s and 20 s both have their room; with
  Speed, further left is faster.

Reset: every value has a small arrow - behind its value in the legend, or in the corner of its graph -, lit when the
value differs from its reset value.

**Noise** - the noise reduction: takes hiss, hum and rumble away where the music does not cover them. Off in every
shipped loudness preset; switch it on for old or noisy recordings (tape hiss, vinyl transfers, a hum).

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | off | |
| Bands | | 1 or 4 | 4 | 4: rumble / hum, low, mid and hiss are each turned down on their own, so music in one band does not keep the noise in another. 1: one gate for the whole sound (for example the pauses between songs). |
| Threshold | LU | -80 .. -20 | -45 | Relative to the target loudness: a band quieter than this is turned down. Higher takes more noise but can also take the highs (or lows) of quiet music; lower works only in near silence. |
| Depth | dB | 0 .. 40 | 12 | How far a band goes down at most. 12 dB takes hiss out of hearing in a pause; 30-40 dB is a gate. |
| Ratio 1: | | 1.5 .. 10 | 2 | How hard: under the threshold every dB less in gives this many dB less out. 2 is gentle (the band fades as the music fades), 10 nearly a gate. |
| Attack | ms | 0.5 .. 50 | 2 | How fast a band opens when the music comes back. Short keeps the first beat after a pause; too short can tick on deep bass. |
| Hold | ms | 0 .. 500 | 50 | How long a band stays open after its level fell under the threshold, so it does not chatter between notes. |
| Release | ms | 20 .. 2000 | 250 | How fast a band goes down after the hold. Long lets a note's tail fade naturally; short takes the noise away sooner. |
| Split 1 / 2 / 3 | Hz | 20 .. 16000 | 80 / 1000 / 5000 | Where the bands meet: rumble and hum under split 1, hiss above split 3. Always rising and at least 1.25x apart; hidden with 1 band. |

It adds no delay. It sits right after the leveller, so the threshold means the same for a quiet and a loud song.
Within about an octave of a split, loud music in one band also keeps the next band open - the hiss band closes under
quiet music and in pauses, not under a full mix. Watch the bands graph (below) or the **Noise** row in the meter
panel (4.3) while setting the threshold: the bands should fall under it in the pauses, not while the music plays.

![The Noise tab: the stage's switch and, under it, the four graphs](images/noise.jpg)

The Noise tab has no sliders: only the stage's switch, and under it four graphs in which every value is set, with
the music of the deck in them. Every value is a level line (drag it up or down) or an upright line (drag it left or
right), taken anywhere along it or by its round mark; every line's name carries its value.

- **Bands** - the noise reduction's bands over the music's spectrum (grey).
  - The number of bands: the **1 | 4** toggle in the graph's top line - 4, or 1 for the whole sound; click the
    other one (the chosen one is orange).
  - The **splits** are the upright dashed lines, each with its frequency: drag a line left or right. As on the MB
    Compressor tab they keep their order and their distance, and a split that was changed gets a small arrow beside
    its value that sets it back.
  - The **Threshold** is the dashed level line, in LU to the target (the dotted line): drag it up or down.
  - The thick line in each band is the band's level at this moment, on the threshold's scale. A band under the
    threshold is turned down: orange shows how far, with the number. In a pause the bands fall to the bottom. With
    the stage off there are no levels: the detector only runs when the stage is on.
  - The legend in the top line lists Threshold, Depth and Ratio; the mouse wheel over one of them is one step, over
    the graph it steps the split the pointer is on, else the threshold.
- **Curve per band** - the gain a band gets (up) against its level (to the right, in LU to the target). Above the
  threshold nothing happens; under it the band goes down, by Depth at most.
  - **Threshold** is the upright line where the curve bends: drag it left or right.
  - **Depth** is the level line of the floor: drag it up or down.
  - **Ratio** is the level line through the slope 5 LU under the threshold: lower is steeper (1:10 nearly a gate).
    When the depth cuts the slope off before that, the slope goes on dotted to the ratio's mark. Where the two level
    lines lie on each other, the one whose mark is nearer is taken.
  - The white dots are the bands at this moment, each with its number: its level, and the gain it has now - which
    follows the level with the attack, the hold and the release.
- **Attack** - a band that was turned down by Depth, when the music comes back (dashed): how fast it opens. Drag the
  upright line, or turn the mouse wheel over the graph (0.5 ms). The time axis is logarithmic, 0.2 to 100 ms.
- **Hold and release** - the music stops at the left edge: the band stays open for the Hold, then goes down by Depth
  in the Release time. Drag either upright line; the mouse wheel over the graph steps the line nearer the pointer
  (10 ms). The legend in the top line lists both. The time axis is logarithmic, up to 5 s.

Reset: every value has a small arrow - behind its value in a legend, in the corner of the Attack graph, beside a
changed split -, lit when the value differs from its reset value.

**Compressor** - evens out the loud parts within a song.

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | on | |
| Threshold | LU | -10 .. +15 | +2 | Relative to the target: material louder than this is compressed. Lower = more compression. Set in the Level and curve graph (below). |
| Ratio | :1 | 1 .. 8 | 2.0 | How strongly. Higher is more even and more "in your face"; too much sounds flat and tired. Set in the Level and curve graph (below). |
| Knee | dB | 0 .. 12 | 6 | Width of the soft knee: wider starts more gently. Set in the Level and curve graph (below). |
| Attack | ms | 1 .. 100 | 10 | Short catches drum hits (less punch); longer lets them through (more punch). Set in its graph (below). |
| Release | ms | 20 .. 1000 | 200 | Short sounds lively but can pump; long is smooth. Set in its graph (below). |
| Side-chain high-pass | Hz | off, 40 .. 200 | 150 | Bass below this does not make the compressor work, so a heavy kick does not pull the whole mix down with every beat ("pumping"). Lower it only if you want the compressor to follow the bass. Set in its graph (below). |
| Make-up | dB | auto, 0 .. 12 | auto | Gain after compression. Auto keeps the target level unchanged. Set in the Level and curve graph (below). |

![The Compressor tab: the stage's switch and, under it, the four graphs](images/compressor.jpg)

The Compressor tab has no sliders: only the stage's switch, and under it four graphs that show what the values do -
with the music of the deck the window was opened from in them. Every value is set in the graphs.

- **Threshold**, **Ratio** and **Make-up** are the three dashed lines across the Level and curve graph, each with
  its name and value beside its round mark ("Threshold +2.0 LU"). Drag a line anywhere along it (or its mark) up and
  down.
- **Knee** is the shaded band around the Threshold's line, its name and value at the left. Drag the round mark at
  its left, or an edge of the band, up and down.
- The graph's legend, in its top line, lists these four with their values; turn the mouse wheel over one of them
  for one step (0.5 LU, 0.1, 0.5 dB, 0.5 dB).
- **Attack**, **Release** and the **Side-chain high-pass** are set in their own graphs: drag the mark or its dashed
  upright line anywhere along it (the pointer turns into a left-right arrow over it), or turn the mouse wheel over the
  graph for one step (1 ms, 10 ms, 5 Hz).
- Each of the seven has a small arrow as its **reset** button - behind its value in the legend, and in the corner of
  the Attack, the Release and the Side-chain high-pass graph. It is lit when the value differs from its reset value;
  a click sets it back (its tooltip names that value).

The graphs:

- **Level and curve** - two pictures in one, on the same scale of levels (up).
  - Behind: the last 4 seconds of the music, the newest at the right - the level at the compressor (grey), what it
    lets out (the thin line) and, from the top, how much it turns down (orange, with the largest reduction as a
    number).
  - In front: the compressor's curve, the thick line - the level going in (to the right) against the level coming
    out (up). Under the threshold it follows the dotted diagonal; above it, it bends: flatter with a higher Ratio,
    rounder with a wider Knee. The white dot is where the level is now, joined by a thin dotted line to the newest
    music at the right edge, with an orange stroke for how much it is turned down at this moment.
  - The lines lie across both. Music that rises above the **Threshold**'s line is compressed, and the curve bends
    where it crosses that line; the **Knee** is the band around it. The **Ratio**'s line lies where the loudest
    music comes out: lower is a higher ratio. The **Make-up**'s line lies at the quiet end of the curve, which the
    make-up lifts, and the whole curve with it; all the way down is auto.
- **Attack** - a hit 10 dB over the threshold in its first 150 ms: dashed as it comes in, the line as it comes out.
  What is above the line before the mark still gets through - the punch.
- **Release** - the gain on the rest of the music after that hit: still down when the hit ends, back after the
  release time. If it is back before the next beat, the music goes up and down with every beat (pumping); with a
  long release it stays down and is smooth.
- **Side-chain high-pass** - the music's spectrum from 30 Hz to 1 kHz (grey) and the part of it the compressor
  listens to (coloured): what the high-pass leaves of the bass. Drag the mark to the left and the kick turns
  coloured - the compressor then follows it, and the Level and curve graph shows the reduction with every beat. All
  the way to the left is off.

The graphs take the room the window has under the switch and grow with it: the Level and curve graph across the
top with the other three, equally wide, under it - or all four side by side in a wide window. Without audio on the
deck the two graphs with music say so and still show the values.

**MB Compressor** - the multiband stage.

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | on | |
| Bands | | 1 .. 7 | 5 | Number of frequency bands (1 = wide-band). More bands act more selectively: the bass no longer pushes the voice around. |
| Amount | % | 0 .. 100 | 40 | Strength: from 1:1 at 0 % to 4:1 at 100 %. |
| Down above | dB | 0 .. 12 | 3 | A band this far above its own recent level is turned down. |
| Lift below | dB | 0 .. 20 | 6 | A band this far below its recent level is lifted. |
| Maximum lift | dB | 0 .. 12 | 6 | The largest lift of a band. |
| Attack | ms | 1 .. 200 | 20 | Time to turn a band down. |
| Release | ms | 20 .. 2000 | 300 | Time to turn a band back up. |
| Split 1 .. 6 | Hz | 20 .. 16000 | per band count | The frequencies between the bands. Only the splits of the band count in use exist; they always rise, at least 1.25x apart (moving one past its neighbour moves the neighbour). A new band count loads its default splits. |
| Band 1 .. 7 gain | dB | -12 .. +12 | 0 | A fixed gain per band: a multiband tone control. |

Default splits per band count: 2 bands 200 Hz; 3: 200 / 2500; 4: 120 / 600 / 4000; 5: 60 / 200 / 2500 / 6000; 6: 60
/ 200 / 800 / 2500 / 6000; 7: 60 / 150 / 400 / 1000 / 2500 / 6000 Hz.

![The MB Compressor tab: the stage's switch and, under it, the four graphs](images/mbcompressor.jpg)

Like the Compressor tab, the MB Compressor tab has no sliders: only the stage's switch, and under it four graphs
in which every value is set, with the music of the deck in them.

- **Bands** - the bands over the music's spectrum (grey).
  - The number of bands: **-** and **+** in the graph's top line (or the mouse wheel over the number).
  - The **splits** are the upright dashed lines, each with its frequency: drag a line left or right. The splits keep
    their order and their distance: one that is moved past its neighbour pushes it along. With **Snap to bands** on
    (8.2) an EQ point that sits on a split moves with it - also when the number of bands changes: the point goes to
    the new split nearest to it.
  - A band's fixed **gain** is the orange line in the band: drag it up or down (or its round mark).
  - The thick line is the band's gain at this moment - its fixed gain plus what the stage does: under the orange
    line the band is turned down, above it lifted.
  - The mouse wheel steps the gain of the band under the pointer, or the split the pointer is on.
- **Curve per band** - what the stage does to one band: the band's level against its own recent level (to the
  right) and what comes out (up). In the grey zone in the middle nothing happens.
  - **Down above** and **Lift below** are the two upright lines at the zone's edges - the first with its name at
    the top, the second with its name at the bottom: drag them left or right.
  - **Amount** is the level line at the height where the curve ends on the right, its name at the far left: drag
    the line (or its mark) down for a flatter curve (4:1 at 100 %), up to the diagonal for none (0 %).
  - **Maximum lift** is the level line at the height where the curve begins on the left, its name at the far right:
    a band is not lifted further than that. Drag the line (or its mark) up or down.
  - The white dots are the bands at this moment, each with its number.
  - Every line's name carries its value ("Down above 3.0 dB"); in a small graph where both do not fit beside the
    line, the name stands alone. The legend lists the four values too; the mouse wheel over one of them is one step.
- **Attack** and **Release** - as on the Compressor tab: how fast a band is turned down by a hit, and how fast it
  comes back. Drag the mark or its dashed line, or turn the mouse wheel over the graph (1 ms, 10 ms).

Reset: Attack, Release, the number of bands and the curve's four values each have a small arrow, lit when the value
differs from its reset value. A split or a band gain that was changed gets that arrow beside its value in the graph.

**Bass enhancer**

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | off | |
| Frequency | Hz | 60 .. 160 | 100 | Bass below this gets overtones. Higher is more audible but boomier. |
| Amount | % | 0 .. 100 | 30 | Strength of the overtones; too much sounds muddy. |

**Exciter**

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | on | |
| Frequency | Hz | 1500 .. 8000 | 3500 | Highs above this are excited. Lower also brightens voices and snares (can turn harsh); higher only adds air. |
| Amount | % | 0 .. 100 | 15 | Strength; too much sounds hissy, especially on old or low-bit-rate recordings. |

**De-esser**

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | on | |
| Frequency | Hz | 3000 .. 10000 | 5500 | Where it listens and acts. |
| Threshold | LU | -30 .. 0 | -10 | Relative to the target: sibilance louder than this is reduced (4:1). Lower acts more often. |
| Maximum reduction | dB | 0 .. 12 | 6 | The largest reduction. Too much makes voices lisp and sound dull. |

![The De-esser tab: the stage's switch and, under it, the three graphs](images/deesser.jpg)

The De-esser tab has no sliders: only the stage's switch, and under it three graphs with the music of the deck in
them.

- **High band and reduction** - the last 4 seconds: the level of the highs above the de-esser's frequency as its
  detector hears them (grey, in LU to the target) and, from the top, how much the highs are turned down (orange; the
  number is the largest reduction). Sharp 's' and 'sh' sounds are the peaks of the grey. The **Threshold** is the
  dashed line across it: highs above it are turned down. Drag the line or its mark up or down.
- **Reduction** - how much the highs are turned down against how far they are over the threshold: 1 dB for every
  1.33 dB over it (4:1), never more than the **Maximum** - the dashed line; drag it or its mark up or down. The white
  dot is this moment, the faint ones the last half second.
- **Frequency** - the music's spectrum from 1 kHz, the part of it the de-esser listens to (coloured: above its
  frequency) and the high shelf it turns the highs down with - dashed at the maximum, solid now. Drag the mark or
  the dotted upright line left or right.

The legend in the first graph's top line names the three values; the mouse wheel over one of them steps it (1 LU,
0.5 dB, 100 Hz), and so does the wheel over the Reduction or the Frequency graph. The arrow behind a value sets it
back.

**Stereo width**

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | off | |
| Width | % | 0 .. 200 | 100 | 100 % = as recorded, 0 % = mono, above 100 % wider (can sound hollow and loses power in mono). |
| Bass width | % | 0 .. 100 | 100 | Width of the bass below the split; 0 % = bass in mono. |
| Bass split | Hz | 40 .. 400 | 150 | Where the bass width starts. |

![The Stereo width tab: the stage's switch and, under it, the four graphs](images/width.jpg)

The Stereo width tab has no sliders: only the stage's switch, and under it four graphs.

- **Width over frequency** - the stage's width from the deepest bass to the highest highs, in % of the recording's
  own width (the dotted line: as recorded): the **Bass width** under the split, the **Width** over it and the
  crossover between them - the thick line. The three values are dashed lines: drag the Width's line (at the right)
  or the Bass width's line (at the left) up or down, the **Split**'s upright line left or right, or their marks. The
  mouse wheel over the left or the right part steps the bass width or the width (5 %). Behind it, faint, the deck's
  spectrum shows where its bass is.
- **Stereo picture** - a goniometer: every dot is a moment of the sound, upright when both channels are the same
  (mono), lying when they are opposite. Grey is the input, coloured the output: a wider setting spreads the coloured
  cloud sideways.
- **Side / mid, last 60 s** - how much of the sound differs between the channels, the input grey and the output
  coloured. 0 % is mono; most music is between 20 and 60 %.
- **Correlation, last 60 s** - +1 is mono, 0 unrelated channels; under 0 the channels work against each other, and
  such sound gets weaker played in mono (a phone, one speaker). Too much width pulls it down.

The legend names the three values with their reset arrows.

**Soft clipper**

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | on | |
| Drive | dB | 0 .. 9 | 2 | How hard peaks are driven into the rounded curve: more loudness and density, less punch; pushed hard it sounds rough. |

**Limiter**

| Value | Unit | Range | Default | What it does |
|---|---|---|---|---|
| On | | | on | |
| Ceiling | dBTP | -6 .. 0 | -1.0 | The highest true-peak level of the output. Lower leaves more room for converters and lossy encoders. |
| Release | ms | 10 .. 500 | 80 | Short recovers fast (louder, can distort the bass); long is cleaner but can duck the sound after a peak. |

![The Limiter tab: the stage's switch and, under it, the three graphs](images/limiter.jpg)

The Limiter tab has no sliders: only the stage's switch, and under it three graphs.

- **Peaks in and out** - the last 4 seconds: the true peaks coming out (the line) and, orange, what the limiter cut
  off - the peaks going in are what came out plus what it took (the number is the most it turned down). The
  **Ceiling** is the dashed line: drag it or its mark up or down, or turn the mouse wheel over its name in the legend
  (0.1 dB).
- **Release** - the gain after a peak the limiter turned down 6 dB: drag the mark or its dashed line, or turn the
  mouse wheel over the graph (5 ms). The arrow in its corner sets it back.
- **Peaks in -> out** - under the ceiling the limiter does nothing; a peak above it comes out at the ceiling. The
  mark where the line bends is the ceiling too. The white dot is the newest peak.

How early the limiter sees a peak coming - its look-ahead - is set in the Setup window (chapter 5).

Switching the limiter off removes the true-peak guarantee; the output is still clamped at full scale. With the
soft clipper on, it then holds the ceiling as a sample peak itself and clips about 1.5 dB under it (that keeps the
highs clean); between the samples the level can still rise over the ceiling. For a true-peak ceiling keep the
limiter on.

### 6.4 Tips

- Start with **Medium** and compare one step up or down; judge at the same listening volume.
- For mixed old and new music, an **EQ** with auto tone (Oldies or Auto) usually does more for the balance than
  changing the loudness preset.
- If the volume seems to drift within songs, widen the leveller's **Window** or lower its **Speed**; if new songs take
  too long to settle, raise the Speed or the "After silence" setting (at "hold", its default, a song after a silence
  starts where the last one left the gain and walks from there).
- If the sound "breathes" or pumps with the beat, look at the compressor's **Side-chain high-pass** first: at 150 Hz
  (the shipped value) the kick does not move the compressor. A loudness preset of your own that was saved before
  2026-11-12 still has 80 Hz - set it to 150. After that, lengthen the compressor and MB Compressor **Release**, or lower
  the MB Compressor **Amount**.
- Watch the stage rows: a limiter that reduces more than a few dB all the time means the stages before it push too
  hard (lower input gain, clipper drive or target).

## 7. EQs and the EQ window

### 7.1 The shipped EQs

An EQ holds only the tone. The leveller keeps the loudness on target, so an EQ changes the balance, not the
volume.

| EQ | Values | Use |
|---|---|---|
| **Neutral** | everything off | The tone as it is. |
| **Warm** | bass +3, low-mid -1, treble -1.5 dB | Fuller and softer; bright or thin mixes, long listening. |
| **Bass+** | bass +5 dB | More bass, the rest unchanged. |
| **Less mid** | low-mid -3, presence -1.5 dB | Cleaner, less boxy; takes boom and harshness out of live and older recordings. |
| **Bright** | presence +2, treble +3 dB | Clearer and more open for dull recordings (sharp on bright ones). |
| **Vocal** | bass -1, low-mid -2, presence +2.5 dB | Voices forward: speech, vocals, karaoke. |
| **Oldies** | auto tone 70 %, sub bass 20 %, bass +1, treble +1 dB | Thin, flat old recordings of the 60s and 70s. |
| **Auto** | auto tone 100 % | Each song pulled towards a well-balanced production, up to 6 dB (treble and air 3 dB). |
| **Quiet** | contour 60 % | Listening at a low volume: deep bass and highs added so the music stays full. |

### 7.2 The EQ window

![The EQ window on the Tone tab](images/colour.jpg)

In the Sound window (4.6), click **Edit...** next to the EQ. It works like the loudness window (6.2): Save as, Rename,
Delete (own EQs; deleting moves its decks and sounds to Neutral), Reset EQ, and a tab per part. The EQ window has no on / off
switches: a part with all its amounts at 0 is off. The Tone and Auto tone tabs have graphs instead of sliders (7.3).

### 7.3 All EQ values

| Tab | Value | Unit | Range | Default | What it does |
|---|---|---|---|---|---|
| Tone | Bands | | MB, 4 .. 10 | MB | How many points the EQ has: MB = as many as the loudness preset's MB Compressor has bands (at least 4), or a fixed count (below). |
| | Bass | dB | -12 .. +12 | 0 | Low shelf: more or less bass below its corner (0 = off). |
| | Bass corner | Hz | 40 .. 250 | 100 | Where the bass shelf starts. |
| | Low | dB | -12 .. +12 | 0 | Bell: kick and body. In use from 6 points. |
| | Low frequency | Hz | 60 .. 500 | 180 | Centre of the low bell. |
| | Low-mid | dB | -12 .. +12 | 0 | Bell: less takes out boom and mud. |
| | Low-mid frequency | Hz | 150 .. 1000 | 350 | Centre of the low-mid bell. |
| | Body | dB | -12 .. +12 | 0 | Bell: warmth and fullness of voices and instruments. In use from 9 points. |
| | Body frequency | Hz | 300 .. 1500 | 550 | Centre of the body bell. |
| | Mid | dB | -12 .. +12 | 0 | Bell: the body of voices and instruments. In use from 5 points. |
| | Mid frequency | Hz | 400 .. 2500 | 1000 | Centre of the mid bell. |
| | Upper-mid | dB | -12 .. +12 | 0 | Bell: nasal or honky tones, the bite of guitars. In use with 10 points. |
| | Upper-mid frequency | Hz | 900 .. 4000 | 1800 | Centre of the upper-mid bell. |
| | Presence | dB | -12 .. +12 | 0 | Bell: voices and leads forward or back. |
| | Presence frequency | Hz | 1000 .. 6000 | 3000 | Centre of the presence bell. |
| | High | dB | -12 .. +12 | 0 | Bell: hi-hats, sibilance, edge. In use from 7 points. |
| | High frequency | Hz | 2500 .. 12000 | 5000 | Centre of the high bell. |
| | Treble | dB | -12 .. +12 | 0 | High shelf: more or less highs above its corner. |
| | Treble corner | Hz | 3000 .. 16000 | 8000 | Where the treble shelf starts. |
| | Air | dB | -12 .. +12 | 0 | Bell: shine and air above the treble. In use from 8 points. |
| | Air frequency | Hz | 8000 .. 18000 | 12000 | Centre of the air bell. |
| Auto tone | Amount | % | 0 .. 100 | 0 | How far each song's balance is pulled towards the reference (0 = off). |
| | Maximum | dB | 0 .. 9 | 6 | The largest correction of a point (treble and air: half of it - the top of an old recording is often its hiss). |
| | Time | s | 2 .. 60 | 10 | How long a band is measured before it is corrected; faster for the first seconds of a song. |
| Sub bass | Amount | % | 0 .. 100 | 0 | Adds a tone an octave below the bass. Use little: it is felt on large speakers and takes headroom. |
| | Frequency | Hz | 40 .. 120 | 80 | Bass below this is followed an octave lower. |
| Contour | Amount | % | 0 .. 100 | 0 | Equal-loudness contour for quiet listening: up to +9 dB deep bass and +4 dB highs. Leave it off at normal volume. |

The auto tone measures each song at ten frequencies from 60 Hz to 16 kHz and corrects every EQ point in use at its
own frequency: with four points the bass, low-mid, presence and treble, with Bands at 10 all ten (the mid at its
1 kHz is the reference itself and stays as set). Neighbouring points overlap, so they share the correction where
they meet: the song gets about what one point alone would give there, not twice as much. It holds still during
breakdowns and fades, so a quiet part does not change the sound.

**How many EQ points: Bands.** The EQ always has four points - bass, low-mid, presence and treble - and **Bands**
(behind the Tone tab's title) says how many more. **MB**, the default, follows the deck's MB Compressor (in its
loudness preset, 6.3): one more point for each band over four, so with **5 bands** the **mid** (1 kHz) comes in, with
**6** the **low** (180 Hz) too, with **7** the **high** (5 kHz) too. Or choose a count of the EQ's own, **4 to 10**,
whatever the loudness preset has: 5 brings in the mid, 6 the low, 7 the high, **8** the **air** (12 kHz, above the
treble), **9** the **body** (550 Hz) and **10** the **upper-mid** (1.8 kHz). From low to high the ten are bass, low,
low-mid, body, mid, upper-mid, presence, high, treble and air; each is set like the four. Click - or + beside the
count, or turn the mouse wheel over it, for one point less or more - from **MB (6)** + gives 7 and - gives 5, and
the count the MB Compressor gives is **MB** again; its arrow sets it back. A point the count leaves out is hidden and silent,
but keeps its values: it comes back as it was when the count does. The four stay where they are at every count, so
the shipped EQs - and every EQ saved before this choice existed, which reads as MB - sound the same. With MB the EQ
window shows the points of the deck it was opened from, and follows when that deck's band count changes. More points
cost no delay and very little processor time.

**The Tone tab** has no sliders: one graph, the EQ curve over the deck's spectrum (grey: going in; the line: coming
out). Each section in use - the bass shelf, the low-mid bell, the presence bell and the treble shelf, and the bells
Bands brings in - is a thin line in its own colour with a point; together they make the thick yellow line (with the contour, grey, when it is on;
the sub bass's range is shaded under the 0 dB line). Drag a point: left or right moves its frequency, up or down its
gain. Through each point run two dashed lines in its colour: drag the upright one anywhere along it to move the
frequency alone, the level one to move the gain alone. Each point's name carries its gain and frequency ("Bass
+3.0 dB 100 Hz"), and so does the legend; the mouse wheel over a point, its level line or its legend item steps its
gain (0.5 dB), over its upright line its frequency, and the arrow behind a legend item sets the point back - gain and
frequency. Dashed: the curve with the auto
tone's corrections of this moment. The spectrum window drags the same points.

![The Auto tone tab: four graphs](images/autotone.jpg)

**The Auto tone tab** has no sliders: four graphs, the EQ points in use in the Tone tab's colours. The points and
corrections are those of the EQ the deck plays, also while the window shows another EQ from its list.

- **Corrections, last 60 s** - a line per point in use, named under the lines: how much the auto tone lifts (up) or
  lowers (down) it. The **Maximum** is the two dashed lines (that of treble and air, half as far, dotted green): drag
  either line or the mark.
- **Amount** - the correction against how far the song is from the reference at a point (to the right: the song
  has less there): a slope, steeper with more **Amount**, cut off at the maximum (dotted: on without it). Drag the
  mark up or down; the dots are the points in use now, at the correction the song gets there.
- **Time** - how fast the correction follows when the song's balance changes: after the **Time** it has come 63 % of
  the way. Drag the mark or its dashed line left or right.
- **Correction now** - the auto tone's correction of this moment as an EQ curve, what it adds to the Tone tab's.

The legend names the three values; the mouse wheel over one steps it (5 %, 0.5 dB, 1 s), and so does the wheel over
the Amount or the Time graph; the arrows set them back.

## 8. The analysis, spectrum and Health windows

### 8.1 The analysis window

![The analysis window](images/analysis.png)

Click **Analysis** on a deck strip (or in the plug-in's window, 9.2: one row for its channel). The window has a row per
deck with six panels (with one row - one channel, the plug-in - the compressor's curve and the stereo graph stand
one above the other, so the histories and the scope get the width):

1. **Signal chain** - a row per step in chain order, from *Input* to *Output*. Each step has a lamp (lit when the step
   changes the level by 0.1 dB or more; turquoise = up, orange = down) and a bar against a dB scale from -12 to +12
   (a square-root scale, so small changes are visible). The noise reduction (*Noise*: its most reduced band),
   compressor, de-esser, clipper and limiter show their own gain reduction; the other steps show the level after the step against the level before it. *Input* and *Output*
   show the momentary loudness as a bar (-40 .. 0 LUFS) and the peak as a white mark; the output's target is the
   yellow mark. A step that is switched off says "off". **Click a row** to open that step's settings (the loudness
   window on its tab, or the EQ window).
2. **Compressor** - the compressor's static curve for the loudness preset: output against input, in LU relative to the target
   (the dashed line is 1:1). The white dot is where the detector is now; amber dots show the last 3 seconds.
3. **Loudness** - the momentary loudness of the input (original, orange) and output (processed, turquoise) over the
   last 60 seconds, relative to the target.
4. **Gain** - the leveller, compressor and MB Compressor gains over the last 60 seconds, and the noise reduction (pink:
   how far its most reduced band is down - it dips in pauses and quiet passages; a cut deeper than 18 dB lies on the
   bottom edge).
5. **Scope** - an oscilloscope of the waveform, left channel above and right below, to see whether the sound clips
   (the output by default; see "The scope" below).
6. **Stereo** - a goniometer of the output (mono is the vertical line, left and right the diagonals), with bars for
   the output's correlation (+1 = mono, 0 = unrelated, negative = out of phase) and the stereo width of input and
   output (0 % = mono). They do not depend on the level: two decks with the same music show nearly the same values
   whatever their loudness presets. Only the Stereo width stage changes the width on purpose, and at Width 100 % (the
   default, "as recorded") it leaves it as it is - Width out then lies a percent or so under Width in, from the
   dynamics.

The history is cleared at every start of the audio.

**While a deck is bypassed** its output is its input, unprocessed (at its Volume faders), but the processing runs on unheard, so that switching
Bypass off again is seamless. The deck's whole row is grey then. When Bypass goes off again, the row has its colours
back, and the loudness and gain histories keep the moments the deck was bypassed grey.

**The scope**

![The scope: a clean output (left) and an input that clips (right)](images/scope.png)

The scope draws the waveform itself, sample by sample, so you can see what the meters only summarise: whether the
sound reaches full scale and is cut off there.

- **What it shows** - the title says which signal and how much time across. **Right-click** the scope to choose
  (DJAP remembers the choice per deck, and the plug-in its own):
  - *Scope of the input* (orange) - what comes into DJAP. Clipping here is already in the source - the music file,
    the DJ software's gain or the virtual cable's level - and DJAP cannot undo it: turn the source down.
  - *Scope of the output* (turquoise, the default) - what DJAP sends out, after the limiter.
  - The time across: 1, 5, 10, 20, **50** (default), 200 ms or the **last 2 s**. Up to 200 ms the scope draws the
    samples as a line and starts at a rising zero crossing, so a steady tone stands still. The last 2 s draws each
    moment's highest and lowest sample: the whole recent past at a glance, best for catching a short clip. At
    88.2 kHz and more the longest span the scope keeps is shorter than 200 ms; the title then shows the span drawn.
- **The lines** - the red dotted lines are full scale (0 dBFS), the highest a sample can be. On the output the
  yellow dotted lines are the limiter's ceiling: the output should stay inside them. The
  middle line of each channel is silence (0).
- **Red** - a part of the waveform drawn red stood at full scale: that is clipping, heard as a hard, crackling edge.
  In the last 2 s view each moment with a clipped sample is a red bar.
- **The line under it** - the peak of each channel in dBFS and the number of samples at full scale in the last 2 s,
  whatever the time across ("no clipping" when there were none); red when something clipped.

How to read it: a clean output stays inside the yellow lines and never turns red (left in the picture). An input
that is red (right: a source played 9 dB too hot) is clipped before DJAP; the output can still look clean, because
the limiter keeps it under the ceiling, but the damage is in the sound already. With the limiter on and its ceiling
under 0 dBTP (the default is -1 dBTP), the output never turns red - the output gain after the limiter only turns
down. A red output means the limiter is switched off in the loudness preset, its ceiling is set to 0 dBTP, or Bypass
is lit and the input clips. The scope shows the samples themselves (sample
peak); the meters show the true peak, which can be a little higher between the samples.

### 8.2 The spectrum window

![The spectrum window](images/spectrum.jpg)

Click the **spectrum** in a deck's meter panel (in the plug-in too, 9.2). The big graph shows, for one deck (grey
while the deck is bypassed; its points still drag):

- The **spectrum** of the input (orange) and the output (turquoise), with its dB scale on the left. It reaches down
  to -96 dB; what is quieter is not drawn, so where a song has (almost) no highs the line drops out at the bottom.
- The **MB Compressor bands** and their gains now: a purple line per band at its gain on the right-hand scale (above the
  0 dB line = lifted, under it = turned down), with the gain in dB.
- The deck's **EQ as a curve** (yellow, the right-hand scale in dB), drawn as in the EQ window's Tone tab: thick -
  the curve of the points, the EQ as set (the points lie on it); dashed - with the auto tone's correction for
  this song, what the EQ does now (only while it corrects); thin - each tone section on its own. A shaded block marks
  the sub bass's range. (The main window's meter panel shows one curve: what the EQ does now, the dashed one here.)
- A **point per tone section in use**: bass (blue), low-mid (purple), presence (orange), treble (green), and as many
  as the EQ's Bands brings in: mid (pink), low (tan), high (red), air (sky blue), body (brown) and upper-mid (lime) -
  see 7.3. **Drag** a point:
  left and right change its frequency, up and down its gain, in the same steps as the EQ window's sliders.
  **Double-click** a point to set its gain back to 0 dB. This changes the EQ itself - every deck using it
  - is heard at once and saved when you let go of the mouse. The EQ window and the bass sliders follow.
- A **purple handle per MB Compressor band**: the band's fixed gain (*Band N gain* in the loudness preset's MB Compressor tab, -12 to
  +12 dB, right-hand scale), lying exactly over the band. **Drag** it up or down; **double-click** sets it back to
  0 dB. This changes the deck's loudness preset (every deck using it). So the MB Compressor bands work as an EQ of their own, next
  to the EQ's tone sections.
- **Reset loudness** and **Reset EQ** set every value of the deck's loudness preset or EQ back, as the buttons in the
  loudness and EQ windows do: a shipped one to its shipped values, your own to the defaults (asks first).
- **Snap to bands** (lit = on, remembered): couples the EQ's points to the MB Compressor's band splits. An EQ point
  dragged near a split sits exactly on it (the split lights up), so a tone section starts where an MB Compressor band
  does - and from then on the two move together, in every window: drag the point (here, in the EQ window's Tone tab,
  or with the Bass frequency slider) and its split goes along; drag the split in the loudness window's MB Compressor
  tab, or let a moved neighbour push it, and the point goes along; change the number of bands and each coupled point
  moves to the new split nearest to it. Where a split leaves a point's range (bass 40 - 250 Hz, low 60 - 500 Hz,
  low-mid 150 - 1000 Hz, mid 400 - 2500 Hz, presence 1 - 6 kHz, high 2.5 - 12 kHz, treble 3 - 16 kHz) the two come
  apart. A point that fewer bands leave out rests where it is: no split moves it. The split belongs to the loudness preset and the point to
  the EQ, so every sound that uses either changes along. Off: points and splits move on their own.
- **Averaging** (remembered): how long the *original* and *processed* lines are averaged - None, 0.1, 0.2, 0.3 (the
  default), 0.5, 1 or 2 s. Short follows the music at once but jumps; long is calm but lags behind: with 0.3 s a
  sudden drop of 20 dB still shows only 3 dB lower a quarter of a second later. The meter panel's spectrum follows the
  same choice; the EQ and MB Compressor lines are never averaged. The program and the plug-in each keep their own.
- With two decks, **Deck A / B** switches between them. **Loudness** and **EQ** choose the deck's loudness preset
  and EQ - its sound's two parts, as the Sound window's lists do (4.6): every deck playing that sound follows (both
  decks when they are linked).
- The **four bass sliders** (4.2) - bass level, enhancer, width and frequency - in a second row,
  for the deck shown, and the curve shows the change at once.
- The bass level and frequency **in the graph**: the blue bass point is the bass level (drag up or down) and the
  bass frequency (drag left or right; as the slider, it moves the enhancer's and the width's frequency too). The
  sliders at the top follow.
- The left scale (spectrum, dB) and the right one (EQ, MB Compressor, -12 to +12 dB) share the same grid lines.
- At the top right of the graph the window shows what is under the mouse: the frequency with the input, output and
  EQ levels there, or the point's frequency and gain.

### 8.3 The Health window

![The Health window (example values)](images/health.jpg)

**Right-click** the main window or the notification-area icon and choose **Health...**. It shows whether the computer
keeps up with the audio.

- At the top, what runs: the driver or devices, rate, buffer, the latency of input, output and processing, and per deck
  the extra latency and drift of an input on another clock; a message when the audio could not start or the settings
  could not be saved.
- Under it the counters (chapter 10). **Reset counters** sets them to 0; the graphs keep what they show.
- **System report...** writes what this window knows, and more about the computer, into one text file - to send when
  something went wrong (13.2).
- The list beside it chooses the time the graphs show: **the last minute, 10 minutes or hour**. DJAP keeps the last hour
  from its start, also while this window is closed, so you can look back after a dropout. A gap in a line: the audio
  did not run. When a point on the screen stands for several seconds, the peak and the problems show the highest of
  them, so a single dropout never disappears.

The graphs:

| Graph | What it shows | What you want to see |
|---|---|---|
| **Processing** | Per second the heaviest period (*peak*) and the mean (*average*), in % of a period's time. The amber line is 50 %, the red line 100 %: a period that reaches it is not ready in time. | Peaks well under 50 %. |
| **Timing** | In ms per second: *audio latency* - how much later than a period's length the latest periods began (the driver's or Windows' call came late); *Windows latency* - how much later than asked Windows wakes a waiting thread (see below); the red line is the period's length. | Both well under half a period. |
| **Problems per second** | *Over half time*, *silence*, *underruns*, *overruns*, *resyncs*, *overloads* and *late periods*; beside each name the number in the time shown. | A flat line at 0. |
| **Clock drift** | How far the clock of an input on another clock runs from the output's, in ppm, per deck. | About the same value for hours. |
| **Drift buffer** | The drift buffer of such an input in ms: the thin line is the fill the loop holds (the latency it adds), the thick line the measured fill. | The thick line close to the thin one. |

The last two graphs stay empty when no input runs through a drift buffer (for example ASIO input pairs).

**Measure Windows' latency** (on by default) runs a small thread of DJAP's own that sets a timer 1000 times a second and
measures how much later than asked Windows wakes it - what a DPC / ISR latency monitor measures. It costs well under
0.1 % of one processor core and runs below the audio's priority, so it can never push the audio aside; it then wakes later
itself, so its values include the time other busy programs took. High values point at a driver that holds the processor
(network, Bluetooth, graphics, power saving); it cannot tell which one - a dedicated latency monitor program can. *Audio
late* is measured at the audio itself, without any extra work.

## 9. The plug-in for DJ software

![The plug-in's window on deck 1 - here the one for VirtualDJ (9.1), whose title bar says so; the window under it is the same in every DJ program](images/plugin.jpg)

The plug-in brings DJAP's processing into DJ software (or any other program that loads plug-ins): one deck per
plug-in, stereo in and stereo out, with exactly the same chain, loudness presets and EQs as the program. The DJ software
keeps the audio interface; DJAP only processes what passes through it.

VirtualDJ has a plug-in of its own beside this one, with the same sound, windows and settings (9.1).

### 9.1 Installing and finding it

Choose "VST® plug-in for DJ software" on the setup's "Select Components" page (it is chosen by default). It needs an
installation for all users (the normal one): the plug-in goes into the computer's plug-in folder,
`C:\Program Files\Common Files\VST3\DJAP\DJAP.vst3` (one file in a folder of its own), where DJ software looks for
plug-ins. If the DJ software does not list "DJAP" yet, let it scan its plug-ins again (its settings usually have a
button for that) and restart it.

Put one plug-in on each deck (as an effect of that deck or channel), or one on the master. When the DJ software sends
each deck to an output of its own (into the mixer of a controller or an external mixer), a plug-in on its master does
not reach what you hear: put it on the decks. The plug-in tells the DJ software its delay (the look-ahead, 1.5 ms by
default), so the DJ software can keep the decks in time.

The program and the plug-in can be installed and used together or apart.

**For VirtualDJ** there is also a plug-in of its own, listed there as DJAP-VDJ. Its windows (9.2) and its settings
(9.3) are the same, in the same settings file. What differs: VirtualDJ sees four parameters instead of every value -
Bypass, Sound, Look-ahead and Mono, for a button or a controller - and keeps no project data of it. Installing it,
which of the two to take and how to switch it on at the start are in the guide [DJAP in VirtualDJ](virtualdj.md).

### 9.2 The window

The window is one deck strip of the program:

- **DJAP** and the version. When a newer version exists, the line says so; right-click for About DJAP.
- **Analysis** - the analysis window (8.1) for this channel: one row with the signal chain, the compressor's curve,
  loudness and gains of the last 60 s, the scope and the goniometer. A click on a step of the chain opens its tab, as
  in the program.
- **Bypass Off / Bypass On** - green "Bypass Off": the channel is processed; red "Bypass On": the input goes out
  unprocessed, delayed by the same look-ahead, at the window's Volume faders.
- **Sound** - the plug-in's sounds (see 9.3 and 4.6) with its **Edit...** button: the same Sound window as in the
  program, with the loudness preset and EQ lists and their Edit buttons (the loudness and EQ windows, chapters 6 and
  7, with every value, Save as, Rename, Delete and Reset). Beside it the sound's two parts.
- **The meter panel** - LED bars, the L and R Volume faders with their Link and Mono boxes, the gain of each stage and the spectrum with the MB Compressor bands and the EQ curve, as in the main
  window (4.3); the faders are this plug-in's own volume and are remembered for it, as its other choices. **Mono**
  mixes this channel's left and right, the same sound on both outputs (as in the program, 4.3) - a parameter stored
  with the project, off by default. Clicking a stage's row or a column of bars opens the loudness window on that stage's tab, as in the
  program; clicking the spectrum opens the spectrum window (8.2) for this channel, with the four bass sliders and
  the EQ's points. What you drag there changes the plug-in's own values (the project keeps them; the loudness
  presets and EQs in the lists stay as they are); Reset loudness / Reset EQ set the values of the chosen
  loudness preset or EQ again.
- **Right-click** anywhere on the window: **Setup...** and **About DJAP...**, as in the program.
  - The plug-in's **Setup** window holds what applies to a plug-in: **Look-ahead** - the limiter's look-ahead, 0, 1.5,
    2, 3 or 5 ms (see 5.1), a list of these five in the DJ software too; the DJ software is told the new delay (an old
    project's 0.5 or 1.0 ms runs as 1.5 ms); **Oversampling** - 2x, 4x (default) or 8x, stored with the DJ software's
    project; **Deck 1 and deck 2 keep the same settings** - the plug-ins
    open in the DJ software (deck 1 is the first one opened) keep the same loudness preset, EQ, every value,
    look-ahead, oversampling and Mono: switched on, deck 2 takes deck 1's, and after that a change in either plug-in
    sets both (as "Deck A and deck B use the same loudness preset and EQ" in the program, 5.2); Bypass stays each
    deck's own; **Show tooltips** and the **update check** - the plug-in's own; the program has its own two;
    **Factory reset...** - as the program's (5.5), in the plug-in's own settings: every shipped loudness preset, EQ
    and sound back as shipped, your own ones deleted (DJAP asks first, naming them), for every DJAP plug-in open in
    the DJ software - one that plays an own sound (or a loudness preset and EQ chosen apart) goes to Lelystad, one on a
    shipped sound keeps it. Look-ahead, oversampling, the faders, Mono and Bypass stay, and the program's settings are
    not touched. The plug-in's file as it was is kept beside it, `DJAP-Plugin-before-factory-reset.ini`. Close the
    plug-ins in any other DJ program first: one still open there would save the own sound it plays back into the
    file. There are no audio devices: the DJ software chooses the plug-in's input and output.
  - **About DJAP** - the version, the settings file in use, the copyright and licences, the update check (9.4), a
    Disclaimer button and a link to DJAP's GitHub page.

The bass sliders, oversampling, look-ahead and the About button were on the window itself until 0.1.237; they are in
the spectrum window, the Setup window and the right-click menu now.

### 9.3 Loudness presets, EQs and values

- **The plug-in's settings are its own**, apart from the program's: its sounds, loudness presets and EQs, each
  plug-in's choices, its windows' places, its tooltips and update check are in `%APPDATA%\DJAP\DJAP-Plugin.ini`; the
  program keeps its own in `DJAP.ini`. A change in the one never changes the other. The first time a version from
  0.1.390 on loads the plug-in, that file starts as a copy of the program's settings, so the sounds and presets you
  made before are in both; after that each keeps its own. Without the program the plug-in starts with the shipped
  ones, and works just the same.
- Choosing a sound chooses its loudness preset and EQ (only the one that changes is loaded). Each plug-in remembers
  its sound, as its other choices. "(other)" in the sound list: a loudness preset and EQ no sound holds, or values
  that match no loudness preset.
- Loudness presets, EQs and sounds made or changed in the plug-in's windows are saved in the plug-in's file, which
  every plug-in shares (deck 1 and deck 2, and a second DJ program). The plug-ins never overwrite each other's: each
  saves only its own changes into the file as it is at that moment. A loudness preset made in one plug-in appears in
  the other when its loudness window is opened (or when it is loaded).
- Choosing a loudness preset or EQ loads its values. Choosing the one that is already chosen loads its values again -
  back to the loudness preset after changes. "(other values)" means the values match no loudness preset in the list (for example a
  project made on another computer).
- **Every value is a parameter** the DJ software can show and automate: the 98 values of the loudness preset and EQ
  (named "Stage: value", for example "Compressor: Threshold", grouped by stage), the loudness preset and EQ lists, Bypass
  and the look-ahead. They move in the same steps as the program's sliders.
- A **project** (or a preset of the DJ software) stores the values themselves, not only the loudness preset's name: it
  sounds the same on a computer where that loudness preset does not exist.
- When the project is loaded again and its loudness preset or EQ **was changed since** (in another plug-in), the
  plug-in follows the change: it takes the preset's values now (Noise switched on in the
  preset, a wider stereo width, ...). As long as the preset did not change, a value changed in the project itself -
  a bass slider, a point dragged in the spectrum window, automation - stays as the project has it. DJ software that
  keeps the plug-in's parameter values for its set (instead of the plug-in's own project data) gets this too; a set
  saved with a version before 0.1.253 takes its loudness preset's and EQ's values once when it is opened.
- **Each plug-in remembers its own choices.** The loudness preset, EQ, look-ahead, oversampling, Mono and the L and R
  faders with their Link chosen in the plug-in's window (or its Setup window) are kept in the plug-in's settings file for that plug-in - the first one open in the
  DJ software, the second, and so on (deck 1 and deck 2) - and come back when the DJ software starts again, also in DJ
  software that keeps nothing of a plug-in between sessions. A project of the DJ software that stores the plug-in's
  own data still wins. A loudness preset or EQ deleted since: Medium and Neutral.
- **Window places.** The plug-in's main window is a window of the DJ software. Wherever the DJ software opens it, the
  plug-in moves it to the middle of the DJ software's main window (it never changes its size), every time it opens -
  also with several monitors, and also when the DJ software shows its video on another screen. With a plug-in on two
  decks, their windows have a place each, side by side in that middle: deck 1 just left of it, deck 2 just right of
  it, whichever you open first - so a window you open stays where it is when you open the other (on a screen narrower
  than the two together they overlap a little). With one plug-in loaded, its window is in the middle. Moved to a
  monitor of another scale, the window takes that scale's size. The plug-in's other windows (loudness, EQ, spectrum,
  analysis, Setup, About) open where they were last when that place is on the DJ software's screen; otherwise in the
  middle of it. The plug-in's windows name their deck in the title
  bar: "Settings Loudness: DJAP Deck 1", "Settings EQ: DJAP Deck 1", "Spectrum: DJAP Deck 1", "Analysis: DJAP
  Deck 2" - deck 1 is the first plug-in opened.
- **Deck colours.** On Windows 11 every window of a deck has a title bar in that deck's colour, with white text: deck 1
  blue and deck 2 red, the colours of the first two decks in common DJ software. That is the DJ software's window
  around the plug-in and the plug-in's Sound, loudness, EQ, spectrum and analysis windows. The plug-in changes nothing
  else of the DJ software's window, and gives it its own colours back when the plug-in's window closes. A third or
  fourth plug-in leaves the DJ software's window as it is; its windows, Setup and About keep the normal title bar.
  Windows 10 keeps the normal title bars.

### 9.4 Updates

The plug-in - also the one for VirtualDJ - is updated by the same setup as the program (chapter 11). If the DJ software
has the plug-in loaded during an update, the setup never closes the DJ software: the new plug-in takes the old one's place the next time
Windows starts.

The plug-in looks for a new version itself too, so an installation without the program is not left behind: once each
time the DJ software loads it (the first time its window opens), when its own update check is on (its Setup
window; on by default). **Check now** in its About window asks
at once. When a newer version exists, the version line at the top of the plug-in's window says so (right-click the
window for About DJAP); the About window's **Download** button opens
the release's page on GitHub, where the setup can be downloaded. The plug-in never installs anything itself: close
the DJ software, then run the setup.

## 10. Latency and real-time health

**Latency** is the time from the input socket to the output socket. It has three parts:

- the device's input buffer and output buffer (set by the buffer size; ASIO reports them exactly),
- the processing: only the limiter look-ahead (1.5 ms by default; 66 samples at 44.1 kHz) - the attack of every hit
  comes out after that, plus a fraction of a millisecond. The filters that split the spectrum let the lowest frequencies follow a few
  milliseconds later (Medium: about 6 ms at 100 Hz, 11 ms at 50 Hz; the technical manual, 1.5, lists each loudness
  preset), as in any multiband processor; both decks on the same loudness preset stay aligned.
- with an input on another clock (an ASIO output fed from a WASAPI / DirectSound / MME input, or WASAPI /
  DirectSound / MME with Drift correction): the drift buffer - the input's block plus the output's period plus
  3 ms, so about 8 ms at 128 frames and 23 ms at 10 ms periods. After a dropout of the input it grows by 2 ms (up to
  20 ms more) and shrinks again by 0.5 ms per quiet minute; the burst of sound a device sends after a hiccup can raise
  it for 20-40 seconds, and it then comes down slowly (0.3 ms a second, a speed change too small to hear) - after a
  long hiccup (100 ms) the buffer is back at its usual size after about 3 minutes. A device that
  hiccups again and again for 70 ms or more gives a dropout each time. With WASAPI Windows may run longer periods than the buffer size asked for (its low-latency mode
  takes only some sizes, at the device's own rate): the Setup window then says so, and the latency shown follows.

The Setup window shows the total.

The **Health** window (8.3) shows whether the computer keeps up, as these counters and as graphs of the last hour:

| Counter | Meaning |
|---|---|
| Periods | Audio periods processed since the start (or the last reset). |
| Heaviest / last | The processing time of the heaviest and the last period, in % of the period's length. |
| Over half their time | Periods that needed more than half of their time - a warning sign. |
| Late (dropout) | Periods not ready in time: you hear a dropout. |
| Answered with silence | The engine was not ready (for example while starting). |
| Driver resyncs, overloads | Reported by the ASIO driver. |

If late periods appear, raise the buffer size, close other heavy programs, or use fewer MB Compressor bands. The processing
of both decks together uses only a few percent of one CPU core.

### 10.1 The reference system

DJAP was developed, tuned and measured live on this computer. Its numbers show what to expect; a slower or
differently set-up computer can need a larger buffer.

| Part | Reference system |
|---|---|
| Processor | Intel Core i7-12700F (12th generation): 12 cores - 8 performance cores with 2 threads each and 4 efficiency cores - 20 logical processors |
| Memory | 64 GB DDR4 (2 × 32 GB Kingston FURY, running at 2400 MT/s) |
| Main board | MSI MAG Z690 TOMAHAWK WIFI DDR4 |
| Audio interface | Focusrite Scarlett 16i16 (4th generation), USB, driver *Focusrite Audio Drivers* 4.150.0.432 with *Focusrite Control 2* 1.1210 |
| Virtual cable | VAC (Virtual Audio Cable) 4.71, full version, 2 cables |
| Operating system | Windows 11 Pro 26H2, build 26300.9550; latest updates installed: KB5121794 (October 2026), KB5124009, KB5124010 and KB5126052 (September 2026) |

**The set-up that was measured:** two decks on ASIO at 44.1 kHz with a buffer of 64 frames (1.45 ms per period),
both decks' inputs from VAC's Line 1 over WASAPI (24 bits, VAC's timer at 1 ms) and *Input period* 4 ms, the outputs
on the interface's outputs 3-4 and 5-6.

| Measured | Value |
|---|---|
| Latency per deck, input to output | 19.9 ms (input 4.0 + drift buffer 10.3 + output 4.13 + processing 1.50); 31.9 ms with Windows' 10 ms input period |
| Processing of both decks (offline test, 48 kHz, Very Loud) | about 4.5 % of one core |
| CPU in the status bar while running | about 0.3 % of the whole computer; *audio* about 5 % of the core it runs on |
| Heaviest period (Health) | 17-35 %; 0 late periods, 0 underruns over 25 minutes |
| Every logical processor fully loaded for 2 minutes (20 processes at normal priority) | 0 late periods, 0 underruns, heaviest 17.3 %, no click heard |
| LatencyMon (a free tool for real-time audio) | "suitable for real-time audio": interrupt to process at most 621 µs (average 6 µs), driver routines (ISR) at most 152 µs, deferred calls (DPC) at most 360 µs (the network driver) |
| Drift between VAC and the interface | -24 .. -35 ppm, corrected by DJAP |

## 11. Updates

With "Check GitHub for a new version once a day" on (default), DJAP asks the project's public GitHub page about 15
seconds after it starts and then once a day. It only asks; it sends nothing about you or your computer beyond what any
web page request contains. GitHub answers its quick way of asking only 60 times an hour per network (every program
behind your router counts); when that is used up DJAP reads the release page itself instead, which GitHub does not
limit.

When a newer version exists, DJAP tells you once with a message at its notification-area icon, and shows it in the
main window's title bar ("DJAP (DJ Audio Processor) 0.1.381 - update 0.1.382 available"), in the status bar and in the
About window. **Nothing is downloaded or installed until you click Install update** in the About window
(clicking the message opens it); while the update downloads, the title bar shows how far it is.

Install update:

1. asks first while the audio runs: the audio stops during the update (usually less than half a minute) and starts
   again by itself with the new version;
2. downloads the new setup and checks it against the SHA-256 checksum GitHub publishes for it - a setup that does not
   match, or has no checksum, is never run;
3. closes DJAP (with a fade-out) and runs the setup silently for the same folder; Windows may ask for permission;
4. starts DJAP again with your settings - and the audio, when it ran before. "Start with Windows" stays as you set it.

If something goes wrong the Setup window says what. The setup's log of the last update is in
`%TEMP%\DJAP-update\setup.log`.

The plug-in checks too, but only shows the news and opens the download page (9.4).

## 12. The command-line program DJAPCmd

`DJAPCmd.exe` (in the installation folder) processes files offline with exactly the same code as the live program. It
never plays audio and never changes the settings. Open a command prompt in the installation folder, or give its full
path.

```
DJAPCmd --render <in> <out.wav> [--a <preset|off>] [--b <preset|off>] [--ca <EQ>] [--cb <EQ>] [--look <ms>] [--oversampling <2|4|8>] [--mono] [--keep-delay] [--pcm24] [--trace <file.csv>]
DJAPCmd --presets
DJAPCmd --measure <file.wav> [more files]
DJAPCmd --tone <file> [more files]
DJAPCmd --devices
DJAPCmd --ini <file> ...     (use another settings file, read only)
DJAPCmd --version | --help
```

- **--render** processes a file. Input: WAV, or MP3 / M4A / WMA / FLAC through Windows Media Foundation (mono plays
  on both channels). A 2-channel file is deck A; a 4-channel file is deck A (channels 1-2) and deck B (3-4). Each deck
  uses its loudness preset and EQ from the settings unless `--a` / `--b` (loudness preset, or `off` for unprocessed) and `--ca` /
  `--cb` (EQ) say otherwise. The output is 32-bit float WAV (or 24-bit PCM with `--pcm24`), with the look-ahead
  delay removed (kept with `--keep-delay`: the file is then longer by the delay, so the look-ahead cuts nothing off the
  end - the filters' last few milliseconds of ringing after an abrupt end are still left out, about -35 dB); over 4 GB (about three hours of 4-channel 24-bit audio) it is written as
  RF64, the 64-bit form of WAV. The file is written under a temporary name first, so a failed render leaves no half
  file. A render holds the whole input and output in memory (about 3 times the size of a 24-bit file): fine for songs
  and sets, but a file of several GB needs that much free memory. `--oversampling` sets the clipper's and exciter's oversampling for this render (default: the settings'); `--mono`
  renders it mono (default: each deck's Mono in the settings). After
  rendering it prints a report of input and output loudness.
  `--trace <file.csv>` also writes deck A every 100 ms: loudness in and out (momentary and short-term), the
  leveller's gain and whether it holds, and what the compressor, MB Compressor bands, de-esser, clipper and limiter do -
  to see why a song comes out uneven. The trace file must be a file of its own (not the input or the output).
- **--presets** lists all loudness presets and EQs with their main values and which deck uses them.
- **--measure** prints the integrated loudness, loudness range, maximum momentary and short-term loudness, sample
  peak and true peak of WAV files (per deck for 4-channel files).
- **--tone** prints each file's long-term tone balance (at nine frequencies from 60 Hz to 16 kHz, against 1 kHz)
  and the gain the auto tone would give each of the EQ's ten points at 100 % (at their default frequencies, sharing
  the correction where they overlap).
- **--devices** lists the ASIO drivers and the WASAPI / DirectSound / MME devices without opening any of them; for
  each WASAPI input also the periods Windows' low-latency mode allows it (for Setup's *Input period*).

Example - process a song with the Loud loudness preset and the Oldies EQ into a 24-bit file:

```
DJAPCmd --render song.mp3 song-loud.wav --a Loud --ca Oldies --pcm24
```

Exit code: 0 done, 1 wrong command line, 2 a file could not be read or written.

## 13. The settings file

All settings, the decks' choices and your own presets and EQs are kept in one text file, `DJAP.ini`:

- next to the program when that folder is writable (a portable copy),
- otherwise (an installation in Program Files) in `%APPDATA%\DJAP\DJAP.ini`.

The About window shows which file is in use. DJAP saves it after every change. It can be read and edited by hand -
**only while DJAP is closed**. Sections:

| Section | Holds |
|---|---|
| `[Audio]` | Processing (`Decks`), API, driver, devices, channel pairs, rate, buffer, look-ahead, `StartAudio` (start the audio at program start), the fallback outputs and their times (`FallbackOutput`, `RetryMinutes`, `FallbackOutput2`, `RetryMinutes2`), follow the Windows volume, oversampling |
| `[Decks]` | Each deck's sound (empty: none holds its two parts), loudness preset, EQ and processing switch, linked presets, the L and R Volume faders (`GainLA`, `GainRA`, ...: dB, or `off`), their Link and the Mono box (`MonoA`, `MonoB`) |
| `[Window]` | Where each window was last - position, size, maximised (a window opens there; without a line it opens in the middle of the screen) - and the window options |
| `[Updates]` | `CheckUpdates` (1 = the daily check is on) |
| `[Preset <name>]` | The values of a loudness preset that differ from its shipped values (own loudness presets: all values, and `<key>.Saved` for a value that was changed since the preset was saved - its reset value) |
| `[Colour <name>]` | The same for an EQ |
| `[Sound <name>]` | A sound's loudness preset and EQ (`Loudness=`, `EQ=`): an own sound always (with `.Saved` where it was changed since it was saved), a shipped one only where it differs from its shipped two |

To start over, close DJAP and delete (or rename) the file; DJAP starts with the shipped loudness presets and opens the Setup
window. Back the file up to keep your own loudness presets. To start over with the loudness presets, EQs and sounds
only, and keep the audio settings: the Setup window's **Factory reset...** (5.5) - it keeps the file as it was in
`DJAP-before-factory-reset.ini`, beside it.

Settings of versions up to 0.1.57 (which had another program name) are copied once at the first start of DJAP; the
old file stays.

**The plug-in has a file of its own**, `%APPDATA%\DJAP\DJAP-Plugin.ini` (from 0.1.390 on), in the same form: its
sounds, loudness presets and EQs, `[Plugin]` with each plug-in's choices and the link of deck 1 and deck 2, its
windows' places (`PluginSpectrum`, `PluginSetup`, ...), its tooltips and update check. It starts once as a copy of
the program's `%APPDATA%\DJAP\DJAP.ini`; after that the program and the plug-in never change each other's file. The
plug-in for VirtualDJ uses the same file.
Edit it only while the DJ software is closed.

### 13.1 The log

The About window names the file in use, under the settings file. Both paths there are links: a click opens the
folder in Explorer with the file selected. Beside that settings file DJAP keeps a small
log, so something that went wrong can be looked at afterwards - also hours later, at home, after an evening out:

- `DJAP-log.txt` - the program,
- `DJAP-Plugin-log.txt` - the plug-in in your DJ software,
- `DJAP-VDJ-log.txt` - the plug-in for VirtualDJ.

They are plain text and can be opened while DJAP runs. A line holds the date, the time to the millisecond and what
happened: DJAP or the plug-in starting (with its version and which program loaded it), a window opening or closing,
what the status bar told you, and an update check. It holds nothing about your music and no personal data. When a
file passes one megabyte it is renamed to `...-log.txt.old` and started again, so it cannot grow without end.

The log also watches the window: when the window's thread stops answering for five seconds - the state in which
Windows draws a window pale and says "not responding" - a line says so, how long it lasted and what the last step
before it was. That line is what to send on when DJAP ever freezes.

### 13.2 The system report

The log says what DJAP did; the report says what it did it *on*. **System report...** writes everything about this
computer and this run into one text file, next to the settings file, named after the moment it was made
(`DJAP-report-20261227-140311.txt`, or `DJAP-Plugin-report-...` for either plug-in). DJAP then says where it is, with
the path as a link and a **Show in Explorer** button, so it can be attached to a message straight away. It is the one
file to send when something went wrong.

- In the **program**: the Health window (right-click the main window or the icon in the notification area ->
  *Health*), beside *Reset counters*.
- In the **plug-in**: its Setup window (right-click the plug-in's window -> *Setup...*). The plug-in has no Health
  window, because your DJ software owns the audio there.

In it: DJAP's version, your Windows edition and build, the processor and the memory, the route that runs, the
health counters, the seconds of the last hour in which something happened (a late period, a dropout, a driver
resync, an underrun), every ASIO driver and every WASAPI, DirectSound and MME device on the computer with the
periods Windows allows, the end of the log, and the settings file as it is. No driver is opened to make it, so it
is safe during a set. It holds no personal data beyond the folder names in those paths and your device names, and
nothing about your music - read it through before sending it on if you would rather not share those.

The plug-in's report leaves the device lists out: it never reads devices. For those, make a report from the DJAP
program on the same computer.

## 14. Troubleshooting

| Problem | What to do |
|---|---|
| **Something went wrong and you want it looked at** | *System report...* - in the Health window of the program, or in the plug-in's Setup window (13.2). One text file with the computer, the route, the counters and the end of the log. Send that file. |
| **The sound stops when a Bluetooth headset goes away** | Choose a **Fallback 1 output** in the Setup window (5.1), and if you like a **Fallback 2 output** for when that one is not there either: after *Try again for* the sound goes there, and back when the headset returns. Windows' default output cannot be the fallback when that is the virtual cable DJAP listens to. |
| **No sound** | Is the audio started (Setup window)? Are the right input and output pairs or devices chosen? Is a deck on *(none)*? Do the In bars move? If In moves and Out does not, check the output route and the amplifier. |
| **"Open driver" fails** | Another program (DJ software) may hold the ASIO driver. Close it or use another interface. Check that the interface is connected and its driver installed. |
| **A device shows "(not found)"** | The saved device is not connected, or it was chosen under another API (each API names devices differently). Choose it again. |
| **"The settings file could not be read"** at the start | Another program held `DJAP.ini` (a virus scanner, a sync tool) for more than two seconds. DJAP runs with its default settings and saves nothing, so your file stays as it is; close that program and start DJAP again. |
| **Dropouts, crackles** | Look at Health: late periods? Raise the buffer size; close heavy programs; set Windows' power plan to high performance; use fewer MB Compressor bands. With an input on another clock, underruns in the Setup window mean the input fell behind: its buffer grows by itself, and shrinks again after a few calm minutes. |
| **The volume keys do nothing** | Switch on "The outputs follow the Windows volume" in the Setup window: the keys then move the Volume faders. |
| **The sound pumps or breathes** | In a loudness preset of your own, set the compressor's Side-chain high-pass to 150 Hz (the shipped presets have it; at 80 Hz the kick pulls the whole mix down with every beat). Then lower the MB Compressor amount or the compressor ratio, lengthen their release, or choose a gentler loudness preset. |
| **The volume drifts up and down within a song** | Widen the leveller's Window (Leveller tab): inside it the gain rests. |
| **A loud song starts too loud after a quiet intro** | That is the leveller's 3 s memory; "Attack" (Leveller tab) brings it down within about a second. Shorten it if needed - or lengthen Release or Quiet wait, so the soft intro is turned up less. |
| **A soft intro takes too long to come up** | Shorten "Quiet wait" (it starts sooner) and "Release" (it rises faster). A very soft intro (more than Range under the target) cannot be brought up fully: raise Range. |
| **Quiet passages come up too much** | A quiet part that stays is levelled after a few seconds. To keep more of the difference, lower the leveller range or its speed. |
| **A soft verse after a loud chorus stays too soft** | The leveller waits until the music has stopped falling (about 2-4 s) and then, when it is more than 4 dB too soft, comes up at the "Release" speed until it is within 1 dB. A shorter Release brings it up sooner, a larger Range further. |
| **Everything sounds too dull / too sharp** | Try another EQ (Bright, Warm), or lower the exciter / de-esser. |
| **Limiter works hard all the time** | Lower the input gain, the clipper drive or the target, or use a quieter loudness preset. |
| **DJAP does not start with Windows** | Check the option in the Setup window and Windows' startup apps list. |
| **The update failed** | The Setup window says why; `%TEMP%\DJAP-update\setup.log` has the setup's log. The setup can always be downloaded from the GitHub page and run by hand. |
| **The DJ software does not list the plug-in** | Was "VST® plug-in for DJ software" chosen in the setup, in an installation for all users? Is `C:\Program Files\Common Files\VST3\DJAP\DJAP.vst3` there? Let the DJ software scan its plug-ins again and restart it. The DJ software must be 64-bit. |
| **VirtualDJ does not list DJAP-VDJ** | Was *Plug-in for VirtualDJ* chosen in the setup? It is offered only when the setup finds VirtualDJ. The file is `DJAP-VDJ.dll` in `Plugins64\SoundEffect` under VirtualDJ's home folder; see [DJAP in VirtualDJ](virtualdj.md), section 7. |
| **The plug-in's sound list lacks my own sounds or presets** | The plug-in has its own settings (`%APPDATA%\DJAP\DJAP-Plugin.ini`, from 0.1.390 on): sounds and presets made in the program after that are not in it - make them in the plug-in's Sound window too. Another plug-in's new ones appear when the Sound window is opened (click Edit... once) or the plug-in is loaded again. |
| **DJAP closed unexpectedly** | The log (13.1) holds the last steps before it. For more, start `DJAP.exe --diag <file.txt>` from a command prompt; when it happens again, the file holds a report that helps to find the cause. |
| **DJAP froze - "not responding", no window** | Look in the log (13.1): `DJAP-Plugin-log.txt` for the plug-in in your DJ software, `DJAP-VDJ-log.txt` for the one for VirtualDJ, `DJAP-log.txt` for the program. A line starting with `!!` says how long the window did not answer and what the last step before it was. From 0.1.510 on, an update check that cannot reach the internet - a venue network without a connection - no longer holds the window when it closes. |

## 15. Glossary

| Term | Meaning |
|---|---|
| **LUFS** | Loudness Units relative to Full Scale: loudness measured as the ear hears it (ITU-R BS.1770). -14 LUFS is louder than -18 LUFS by 4 LU. |
| **LU** | Loudness Unit: a difference in loudness; 1 LU = 1 dB. |
| **Momentary / short-term / integrated loudness** | Loudness over 0.4 s, over 3 s, and over a whole programme. |
| **dBFS** | Level relative to digital full scale (0 dBFS = the largest sample value). |
| **True peak, dBTP** | The peak of the waveform between the samples, as a converter or encoder rebuilds it; it can be higher than the highest sample. |
| **Ceiling** | The highest level the limiter lets through. |
| **Look-ahead** | The limiter delays the audio slightly so it sees a peak coming and can turn down smoothly before it arrives. |
| **Threshold, ratio, knee, attack, release** | Where a compressor starts, how strongly it works, how gradually it starts, how fast it reacts and how fast it lets go. |
| **Multiband** | Processing the audio in separate frequency bands. |
| **Downward expander, gate** | The opposite of a compressor: what is quieter than its threshold is made quieter still - the noise reduction's way of taking hiss and hum out of pauses. A gate is a hard one: under the threshold, (nearly) nothing passes. |
| **Bypass** | The deck's input goes out unprocessed, at its Volume faders. |
| **ASIO** | A low-latency audio driver standard for audio interfaces. |
| **WASAPI** | Windows' own audio system; *exclusive* mode takes a device for one program. |
| **Pre-fader** | A signal taken before the mixer's channel fader, so fader moves do not change it. |
| **Goniometer** | A stereo display: mono is a vertical line, wide stereo a cloud. |
| **Correlation** | How similar left and right are: +1 mono, 0 unrelated, -1 out of phase. |
| **Sample rate** | Measurements per second (44,100 Hz, 48,000 Hz); the highest frequency that can pass is half of it (3.5). |
| **Bit depth** | How finely each measurement is stored; about 6 dB of distance to the noise floor per bit (3.5). |

---

**Disclaimer.** DJAP is provided "as is", without warranty of any kind, and you use it at your own risk (GNU GPL,
sections 15 and 16). It can make sound louder than its source: start with the volume low, and never set levels that
can damage hearing, speakers or other equipment - the authors are not liable for any damage to hearing, equipment,
recordings, data or settings, or for loss of income, for example from a dropout during a performance. Its meters
follow the published loudness standards but are not a certified measuring instrument: check a delivery that must
meet a broadcaster's or platform's specification with a certified meter. The code was written with an AI assistant
and tested, but it may still contain errors. Third-party software such as a virtual audio cable is installed and
used under its own licence and at your own responsibility. DJAP is not affiliated with, endorsed or sponsored by
any company or product named in this manual; such names only identify what DJAP works with.

DJAP is free software: Copyright (C) 2026 hghaken, licensed under the GNU General Public License version 3 or (at
your option) any later version, with ABSOLUTELY NO WARRANTY. Written with the AI assistant Claude (Anthropic) and
improved with outside reviews by Grok (xAI).

<img src="images/vst-compatible-logo.png" width="90" alt="VST compatible"> <img src="images/asio-compatible-logo.png" width="90" alt="ASIO compatible">

VST is a registered trademark of Steinberg Media Technologies GmbH. ASIO is a registered trademark of Steinberg
Media Technologies GmbH. Windows is a trademark of the Microsoft group of companies. VirtualDJ is a trademark of
Atomix Productions. Virtual Audio Cable is a registered trademark of its developer, Eugene Muzychenko; its logo and
the screenshots of its Control Panel are shown only to identify it. Other names are trademarks of their respective owners.
