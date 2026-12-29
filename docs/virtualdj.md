# DJAP in VirtualDJ

A short guide to running DJAP with VirtualDJ: where to put it, how to have it switch itself on, and what to expect
from the two together. The [user manual](manual.md) describes every window and control; this guide only covers what
is particular to VirtualDJ. DJAP is not made by, affiliated with or endorsed by Atomix Productions; the name is used
only to say what DJAP works with, and what VirtualDJ does may change with its own versions.

Everything here was tried with VirtualDJ 2026 on Windows 11, with a controller in computer mode over its own
ASIO® driver.

## 1. Two ways to use it

**A plug-in on each deck** (this guide). DJAP sits inside VirtualDJ as an audio effect, one per deck.
VirtualDJ keeps the audio interface; DJAP only processes what passes through it. Nothing is rewired, no second
interface is needed, and the delay is the limiter's look-ahead alone (1.5 ms by default).

**The program between VirtualDJ and the mixer.** DJAP runs on its own and takes the decks as two stereo signals over
an ASIO interface (manual, chapter 4). This needs VirtualDJ's deck outputs on separate interface channels, and an
ASIO driver usually serves one program at a time - so the interface VirtualDJ uses is normally not available to
DJAP as well. Choose this when you have a second interface or a routing of your own; otherwise use the plug-in.

There are two plug-ins, with the same sound, the same windows and the same settings file:

| | In VirtualDJ's list | What it is |
|---|---|---|
| **The plug-in for VirtualDJ** | **DJAP-VDJ** | Made for VirtualDJ alone, with its own plug-in interface. Its windows stay in front of VirtualDJ, and Bypass, Sound, Look-ahead and Mono can be put on a button or a controller. **Take this one.** |
| **The VST®3 plug-in** | **DJAP** | For any DJ program that loads such plug-ins, VirtualDJ too. Take it when you also use another DJ program, or already have it running to your liking. |

**Use one of the two on a deck, never both**: the music would be processed twice.

![DJAP on both decks in VirtualDJ: DJAP-VDJ in each deck's effect slot, a window per deck in the deck's colour](images/virtualdj-decks.jpg)

## 2. Installing the plug-in

1. Close VirtualDJ and run the DJAP setup. On **Select Components** choose *DJAP and the plug-in for VirtualDJ* from the
   list at the top (or *Only the plug-in for VirtualDJ*, without the program), or tick *Plug-in for VirtualDJ*
   yourself. The setup shows it only when it finds VirtualDJ on the computer, and it is not ticked by default.
2. The plug-in is one file, `DJAP-VDJ.dll`, in VirtualDJ's own folder: `Plugins64\SoundEffect` under VirtualDJ's home
   folder (normally `%LOCALAPPDATA%\VirtualDJ`). VirtualDJ must be the 64-bit version (it is, unless you installed an
   old one on purpose).
3. Start VirtualDJ. The plug-in is among the audio effects as **DJAP-VDJ**.

The setup remembers the choice, so a later version updates the plug-in too. If VirtualDJ is open during an update, the
setup leaves it alone, and the new file takes the old one's place the next time Windows starts.

For the VST®3 plug-in, tick *VST® plug-in for DJ software* instead (ticked by default). It needs an installation for all
users and goes into `C:\Program Files\Common Files\VST3\DJAP\DJAP.vst3`; VirtualDJ lists it as **DJAP**.

**Changing from the VST®3 plug-in to the one for VirtualDJ:** they share one settings file, so your sounds, presets and
each deck's choices are there at once. Put *DJAP-VDJ* where *DJAP* was, and change the name in your own mappings
(section 4). The setup does not remove the VST®3 plug-in when you untick it: leave it unused, or delete the folder
`C:\Program Files\Common Files\VST3\DJAP` when no other program needs it.

## 3. On the decks, not on the master

Put **one DJAP on each deck** - in deck 1's effect slot and deck 2's - and not one on the master.

This is not a preference. When VirtualDJ sends each deck to an output of its own ("separate decks" routing, which is
what a controller with its own mixer uses), the deck signals go round the master effects: a DJAP in the master slot
then processes something you never hear, and switching its Bypass makes no difference at all. On the decks it does
what it should. If you use a routing in which everything really passes the master, one DJAP there works, but then
the mix of two tracks passes the leveller and the limiter together - two decks each with their own DJAP is the
better sound either way.

Open a plug-in's window from its effect slot. The windows of the plug-in for VirtualDJ stay in front of VirtualDJ's own
and are minimised with it; the close box puts one away, the effect goes on. Each deck's windows open in the middle of the VirtualDJ window, side
by side when both are open (deck 1 left, deck 2 right), and on Windows 11 each window has a title bar in that deck's
colour: deck 1 blue, deck 2 red, the same as VirtualDJ's decks.

## 4. Switching both on at the start

VirtualDJ loads an effect but does not switch it on by itself. You can have it do that with one line in the keyboard
mapper:

1. **Settings > Controllers > Keyboard**, add a key, and set its name to `ONINIT` (the action VirtualDJ runs once
   when it starts).
2. Give it this action:

   ```
   deck 1 effect_active 'DJAP-VDJ' on & deck 2 effect_active 'DJAP-VDJ' on
   ```

   With the VST®3 plug-in the name is `'DJAP'` instead of `'DJAP-VDJ'`.

3. Save, and restart VirtualDJ: DJAP comes up switched on, on both decks.

If you extend that line with more of your own, keep it short: VirtualDJ's mapper refuses an action of about 500
characters or more ("The text is too long") - the mapping file stores it twice. Split what you want over `ONINIT`
and `ONSONGLOAD` instead, and paste long text in the plain Action field rather than the advanced editor, which has
been seen to refuse what the plain field accepts.

## 5. What VirtualDJ keeps, and what DJAP keeps

VirtualDJ does not store a VST®3 plug-in's state between sessions, and right after loading it sets every parameter that is
not at its default back to the default; of its own plug-ins it stores one set of values, not one per deck. DJAP is built
for both: **each plug-in remembers its own choices itself** -
its sound, loudness preset and EQ, look-ahead, oversampling, Mono and its volume faders - in its own settings file
(`%APPDATA%\DJAP\DJAP-Plugin.ini`), per deck. The first one opened is deck 1, the second deck 2.

So you set it once and it comes back, whatever VirtualDJ does. A few things follow from this:

- The plug-in's settings are **separate from the DJAP program's**; DJAP-VDJ and the VST®3 plug-in share theirs. The
  first time one of them runs, that file starts as a copy of the program's, so the sounds and presets you made are in both; after that they go their own way.
- In the plug-in's right-click **Setup...** you can link the two decks: *Deck 1 and deck 2 keep the same settings* -
  deck 1 leads, and a change in either sets both. Bypass stays each deck's own.
- With the VST®3 plug-in, a **saved VirtualDJ set** stores the values themselves, so it sounds the same on a computer
  that does not have your presets. When you changed the preset since, the set follows that change the next time it is loaded.

## 6. Levels

Give DJAP the deck signal as it is: leave VirtualDJ's own gain, auto-gain and limiter doing what they always did,
and let DJAP level between the deck and the mix. Its loudness preset sets the target; the deck's volume faders in
the plug-in's window are the last step before the DJ software's own fader.

A streaming source (music from a service inside VirtualDJ) is often a good deal louder than your own files. The
leveller brings it down like anything else, but it has further to travel: give it a moment at the start of such a
track, or pre-listen it as you would any other.

## 7. When something is wrong

- **The plug-in's window does not appear, or VirtualDJ says "not responding".** DJAP keeps a log beside its
  settings in `%APPDATA%\DJAP`: `DJAP-VDJ-log.txt` for the plug-in for VirtualDJ, `DJAP-Plugin-log.txt` for the VST®3
  one. A line that starts with `!!` says how long a window did not answer and what the last step before it was.
  Right-click the plug-in's window, *About DJAP...*, and the log's path is a
  link that opens it in Explorer.
- **Anything else.** Right-click the plug-in's window, *Setup... > System report...*: one text file with this
  computer, what VirtualDJ gives the plug-in, the end of the log and the plug-in's settings. No audio device is
  opened to make it, so it is safe during a set. Attach that file to an
  [issue](https://github.com/hghaken/DJAP/issues). The plug-in has no Health window - VirtualDJ owns the audio - so
  for the audio counters make a report from the DJAP program instead (manual 13.2).
- **DJAP-VDJ is not in the list.** Was it ticked in the setup, and is `DJAP-VDJ.dll` in `Plugins64\SoundEffect` under
  VirtualDJ's home folder? When the setup did not offer it, it did not find VirtualDJ: start VirtualDJ once, close it, and
  run the setup again.
- **The sound is pressed flat, or much too even.** Are both plug-ins on the same deck? Switch one off (section 1).
- **You hear no difference when you switch Bypass.** Check that the plug-in is on the decks and not on the master
  (section 3).

---

**Disclaimer.** DJAP is provided "as is", without warranty of any kind, and you use it at your own risk (GNU GPL,
sections 15 and 16). It can make sound louder than its source: start with the volume low, and never set levels that
can damage hearing, speakers or other equipment - the authors are not liable for any damage to hearing, equipment,
recordings, data or settings, or for loss of income, for example from a dropout during a performance. The code was
written with an AI assistant and tested, but it may still contain errors. DJAP is not affiliated with, endorsed or
sponsored by any company or product named in this guide; such names only identify what DJAP works with.

DJAP is free software: Copyright (C) 2026 hghaken, licensed under the GNU General Public License version 3 or (at
your option) any later version, with ABSOLUTELY NO WARRANTY. Written with the AI assistant Claude (Anthropic) and
improved with outside reviews by Grok (xAI).

<img src="images/vst-compatible-logo.png" width="90" alt="VST compatible"> <img src="images/asio-compatible-logo.png" width="90" alt="ASIO compatible">

VST is a registered trademark of Steinberg Media Technologies GmbH. ASIO is a registered trademark of Steinberg
Media Technologies GmbH. Windows is a trademark of the Microsoft group of companies. VirtualDJ is a trademark of
Atomix Productions. Other names are trademarks of their respective owners.
