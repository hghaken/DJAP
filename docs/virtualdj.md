# DJAP in VirtualDJ

A short guide to running DJAP with VirtualDJ: where to put it, how to have it switch itself on, and what to expect
from the two together. The [user manual](manual.md) describes every window and control; this guide only covers what
is particular to VirtualDJ. DJAP is not made by, affiliated with or endorsed by Atomix Productions; the name is used
only to say what DJAP works with, and what VirtualDJ does may change with its own versions.

Everything here was tried with VirtualDJ 2026 on Windows 11, with a controller in computer mode over its own
ASIO® driver.

## 1. Two ways to use it

**The plug-in on each deck** (this guide). DJAP sits inside VirtualDJ as a VST®3 effect, one instance per deck.
VirtualDJ keeps the audio interface; DJAP only processes what passes through it. Nothing is rewired, no second
interface is needed, and the delay is the limiter's look-ahead alone (1.5 ms by default).

**The program between VirtualDJ and the mixer.** DJAP runs on its own and takes the decks as two stereo signals over
an ASIO interface (manual, chapter 4). This needs VirtualDJ's deck outputs on separate interface channels, and an
ASIO driver usually serves one program at a time - so the interface VirtualDJ uses is normally not available to
DJAP as well. Choose this when you have a second interface or a routing of your own; otherwise use the plug-in.

![The plug-in's window](images/plugin.jpg)

## 2. Installing the plug-in

1. In the DJAP setup, on **Select Components**, keep *VST® plug-in for DJ software* ticked. It needs an
   installation for all users and goes into `C:\Program Files\Common Files\VST3\DJAP\DJAP.vst3`.
2. VirtualDJ must be the 64-bit version (it is, unless you installed an old one on purpose).
3. Start VirtualDJ and let it scan for plug-ins again, or restart it. DJAP then appears among the audio effects as
   **DJAP**.

## 3. On the decks, not on the master

Put **one DJAP on each deck** - in deck 1's effect slot and deck 2's - and not one on the master.

This is not a preference. When VirtualDJ sends each deck to an output of its own ("separate decks" routing, which is
what a controller with its own mixer uses), the deck signals go round the master effects: a DJAP in the master slot
then processes something you never hear, and switching its Bypass makes no difference at all. On the decks it does
what it should. If you use a routing in which everything really passes the master, one DJAP there works, but then
the mix of two tracks passes the leveller and the limiter together - two decks each with their own DJAP is the
better sound either way.

Open a plug-in's window from its effect slot. Each deck's windows open in the middle of the VirtualDJ window, side
by side when both are open (deck 1 left, deck 2 right), and on Windows 11 each window has a title bar in that deck's
colour: deck 1 blue, deck 2 red, the same as VirtualDJ's decks.

## 4. Switching both on at the start

VirtualDJ loads an effect but does not switch it on by itself. You can have it do that with one line in the keyboard
mapper:

1. **Settings > Controllers > Keyboard**, add a key, and set its name to `ONINIT` (the action VirtualDJ runs once
   when it starts).
2. Give it this action:

   ```
   deck 1 effect 'DJAP' active on & deck 2 effect 'DJAP' active on
   ```

3. Save, and restart VirtualDJ: both plug-ins come up active.

If you extend that line with more of your own, keep it short: VirtualDJ's mapper refuses an action of about 500
characters or more ("The text is too long") - the mapping file stores it twice. Split what you want over `ONINIT`
and `ONSONGLOAD` instead, and paste long text in the plain Action field rather than the advanced editor, which has
been seen to refuse what the plain field accepts.

## 5. What VirtualDJ keeps, and what DJAP keeps

VirtualDJ does not store a plug-in's state between sessions, and right after loading it sets every parameter that is
not at its default back to the default. DJAP is built for that: **each plug-in remembers its own choices itself** -
its sound, loudness preset and EQ, look-ahead, oversampling, Mono and its volume faders - in its own settings file
(`%APPDATA%\DJAP\DJAP-Plugin.ini`), per deck. The first one opened is deck 1, the second deck 2.

So you set it once and it comes back, whatever VirtualDJ does. A few things follow from this:

- The plug-in's settings are **separate from the DJAP program's**. The first time the plug-in runs, its file starts
  as a copy of the program's, so the sounds and presets you made are in both; after that they go their own way.
- In the plug-in's right-click **Setup...** you can link the two decks: *Deck 1 and deck 2 keep the same settings* -
  deck 1 leads, and a change in either sets both. Bypass stays each deck's own.
- A **saved VirtualDJ set** stores the values themselves, so it sounds the same on a computer that does not have
  your presets. When you changed the preset since, the set follows that change the next time it is loaded.

## 6. Levels

Give DJAP the deck signal as it is: leave VirtualDJ's own gain, auto-gain and limiter doing what they always did,
and let DJAP level between the deck and the mix. Its loudness preset sets the target; the deck's volume faders in
the plug-in's window are the last step before the DJ software's own fader.

A streaming source (music from a service inside VirtualDJ) is often a good deal louder than your own files. The
leveller brings it down like anything else, but it has further to travel: give it a moment at the start of such a
track, or pre-listen it as you would any other.

## 7. When something is wrong

- **The plug-in's window does not appear, or VirtualDJ says "not responding".** DJAP keeps a log beside its
  settings, `%APPDATA%\DJAP\DJAP-Plugin-log.txt`. A line that starts with `!!` says how long a window did not answer
  and what the last step before it was. Right-click the plug-in's window, *About DJAP...*, and the log's path is a
  link that opens it in Explorer.
- **Anything else.** Right-click the plug-in's window, *Setup... > System report...*: one text file with this
  computer, what VirtualDJ gives the plug-in, the end of the log and the plug-in's settings. No audio device is
  opened to make it, so it is safe during a set. Attach that file to an
  [issue](https://github.com/hghaken/DJAP/issues). The plug-in has no Health window - VirtualDJ owns the audio - so
  for the audio counters make a report from the DJAP program instead (manual 13.2).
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
