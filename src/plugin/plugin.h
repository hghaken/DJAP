// SPDX-License-Identifier: GPL-3.0-or-later
// The plug-in for DJ software (docs/design.md section 10): one deck - stereo in, stereo out - with the same chain,
// presets and colours as the program. Processor and controller in one object (SingleComponentEffect), so the
// window reads the deck's meters directly. Every chain value is a parameter the host can show and automate; the
// preset and colour lists are the plug-in's own settings file's, %APPDATA%\DJAP\DJAP-Plugin.ini (since 0.1.390; it
// started as a copy of the program's DJAP.ini), which the plug-in's preset window saves to (merged with the other
// instances: Settings::saveMerged); a project stores the values themselves, so it plays the same on a computer
// without that preset.
#pragma once

#include "deck.h"
#include "editwnd.h"
#include "params.h"
#include "realtime.h"
#include "settings.h"
#include "soundwnd.h"

#include "public.sdk/source/vst/vstsinglecomponenteffect.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace ap::plugin {

class PluginView;

class Plugin : public Steinberg::Vst::SingleComponentEffect {
public:
    using tresult = Steinberg::tresult;
    using ParamID = Steinberg::Vst::ParamID;
    using ParamValue = Steinberg::Vst::ParamValue;

    Plugin();
    ~Plugin() override;
    static Steinberg::FUnknown* createInstance(void*) {
        return static_cast<Steinberg::Vst::IAudioProcessor*>(new Plugin);
    }

    // IComponent / IAudioProcessor
    tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
    tresult PLUGIN_API terminate() override;
    tresult PLUGIN_API setActive(Steinberg::TBool state) override;
    tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& setup) override;
    tresult PLUGIN_API setBusArrangements(Steinberg::Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
                                          Steinberg::Vst::SpeakerArrangement* outputs,
                                          Steinberg::int32 numOuts) override;
    tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 symbolicSampleSize) override;
    tresult PLUGIN_API setProcessing(Steinberg::TBool state) override;
    Steinberg::uint32 PLUGIN_API getLatencySamples() override;
    tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override;
    tresult PLUGIN_API setState(Steinberg::IBStream* state) override;
    tresult PLUGIN_API getState(Steinberg::IBStream* state) override;

    // IEditController
    tresult PLUGIN_API setParamNormalized(ParamID id, ParamValue value) override;
    Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) override;

    // For the window (GUI thread).
    DeckProcessor& deck() { return deck_; }
    double sampleRate() const { return fs_; }
    bool active() const { return active_.load(); }
    const std::vector<Preset>& presets() const { return settings_.presets; }
    bool tooltips() const { return settings_.showTooltips; } // the program's switch (read from the settings file)
    bool checkUpdates() const { return settings_.checkUpdates; } // the program's daily-check switch, likewise
    bool snapToBands() const { return settings_.snapToBands; }   // the spectrum window's start (not saved by the plug-in)
    void setSnapToBands(bool on) { settings_.snapToBands = on; }  // the loudness and EQ windows couple with it too
    // The plug-in's Setup window: the two switches it shares with the program, merged into the settings file.
    void setSwitches(bool tooltips, bool checkUpdates);
    // The plug-in's Setup window's Factory reset (docs/design.md 3.4): the question - what goes back, the own loudness
    // presets, EQs and sounds deleted by name, the open plug-ins that change sound, where the copy goes - and the reset:
    // the plug-in's settings file copied beside it, then every instance open in this process takes the shipped lists
    // (Settings::factoryReset) with its sound's values, and saves. An error text, or empty.
    std::wstring factoryResetQuestion();
    std::wstring factoryReset();
    // The analysis window's scope, kept in the shared settings file (every instance's; merged as the switches).
    ScopeChoice scope() const { return settings_.scope[2]; }
    void setScope(bool input, int ms);
    // The spectra's averaging in ms (the spectrum window's list), kept in the shared settings file (every instance's;
    // merged as the scope).
    int spectrumAverageMs() const { return settings_.spectrumAverageMs[1]; }
    void setSpectrumAverage(int ms);
    // The plug-in's Setup window: the plug-ins open in this DJ program keep the same settings (Settings::pluginLink);
    // switched on, every one takes the first one's.
    bool linked() const { return settings_.pluginLink; }
    void setLinked(bool on);
    const std::filesystem::path& iniFile() const { return ini_; } // (not "settingsFile": plugin.cpp's own function)
    const std::vector<Preset>& colours() const { return settings_.colours; }
    int presetIndex() const; // in its list; the list's size = "(other values)"
    int colourIndex() const;
    PresetValues currentValues() const; // the chain values as the controller holds them
    double plainOf(ParamID id) const;   // a parameter's value in its unit
    // An edit from the window: tells the host (which passes it to the processing) and updates the controller.
    void edit(ParamID id, ParamValue normalized);
    void editPlain(ParamID id, double plain);
    // The window chose a preset or colour (index into its list): the list parameter, or - when it is already the
    // chosen one - every value of it again (back to the preset after changes).
    void choose(bool colour, int index);
    // The program's preset (or colour) window for this plug-in, on `tab` (empty: as it was) and on `preset` (empty:
    // the plug-in's own); while the plug-in's window is open (closeEditors when it closes).
    void openEditor(bool colour, HWND owner, const std::string& tab = {}, const std::string& preset = {});
    void closeEditors();
    // The sounds (client, 2026-11-13): the window's list. The plug-in's sound is the one that holds its chosen preset
    // and colour (its own choice first); the list's size = "(other)": no sound holds them.
    const std::vector<Sound>& sounds() const { return settings_.sounds; }
    int soundIndex() const;
    std::string soundName() const; // "" for "(other)"
    // The window chose a sound: its preset and its colour, as two choices of the lists.
    void chooseSound(int index);
    // The window's L and R faders (client, 2026-11-17): this instance's volume per channel after the limiter (dB, 0
    // down to kVolumeMinDb, or off - params.h) and whether they move together - its own (not the sound's, not shared with linked
    // instances: as Bypass), kept in [Plugin] of its settings file (Settings::pluginSlots), not host parameters.
    double faderL() const { return faderL_; }
    double faderR() const { return faderR_; }
    bool faderLink() const { return faderLink_; }
    void setFaders(double left, double right, bool keep); // keep: the drag's end - remembered
    void setFaderLink(bool on);
    // The Sound window for this plug-in (the Edit button beside its Sound list).
    void openSoundWindow(HWND owner);
    // The loudness and EQ windows' graphs: whose audio they draw (the plug-in's window, while it is open) and that
    // window's timer.
    void setEditorLive(const AnalysisSource* source) {
        editorLive_ = source;
        if (editor_) editor_->setLive(source);
        if (colourEditor_) colourEditor_->setLive(source);
    }
    void tickEditors() {
        if (editor_) editor_->tick();
        if (colourEditor_) colourEditor_->tick();
    }
    void viewClosed(PluginView* view);
    static ParamValue normalizedOf(int p, double plain);
    int slot() const { return slot_; } // this instance's number in the process (1 = the first one open)
    static std::vector<int> slotsInUse(); // the numbers of the instances loaded now, from low to high

private:
    struct Snapshot { // a whole state for the audio thread (setState, a preset loaded by the window)
        PresetValues values;
        double lookMs;
        bool bypass;
        int oversampling;
        bool mono;
        double gainL, gainR; // the window's faders
    };

    void addParameters();
    void loadLists();
    void loadPresetIntoController(bool colour); // the values of the chosen preset (or colour), if it exists
    void listsChanged();                        // presets added, renamed or deleted: the list parameters follow
    void edited(bool listChanged, bool save);   // the preset window changed a preset or the choice
    void soundEdited(bool listChanged);         // the Sound window changed a sound (the plug-in's own: its parts)
    PresetValues chosenValues() const;          // the chosen preset with the chosen colour (exact_ for "other")
    bool saveSettings();                        // the preset lists into the settings file, merged
    // The window's choice of preset, colour, look-ahead, oversampling or mono: kept for this instance in the settings
    // file (Settings::pluginSlots), read at its next start; true when it changed (saved when `save`).
    bool rememberChoice(bool save);
    // Linked (Settings::pluginLink): this instance's whole state - the lists' choices, every chain value, look-ahead,
    // oversampling, Mono; not Bypass - to every other instance in the process (a change in either window sets both),
    // and the receiving side of it.
    void shareState();
    void takeState(Plugin& from);
    bool resetToShipped(); // this instance's part of factoryReset; false when the save failed
    int slot_ = 0; // this instance's number in the process (1 = the first one open); 0 before initialize
    void setLatencyFrom(double lookMs);
    void publishConfig(); // audio thread (or while inactive)
    // The controller's whole state to the processing (GUI thread). A host that never delivers parameter changes to
    // the processing (one DJ program does not, for a plug-in whose controller and processor are one object) would
    // otherwise never hear the window's edits.
    void publishToProcessor();
    double plainFromNormalized(int p, ParamValue v) const;

    // the presets and colours (controller side, the GUI thread only: the processing never reads them); deck[0] holds
    // the chosen preset's and colour's names ("" = values that match none)
    Settings settings_, base_;
    PresetValues applied_{}; // chosenValues() when last taken over: edited() takes only what changed since
    std::filesystem::path ini_;
    std::unique_ptr<EditWindow> editor_, colourEditor_;
    std::unique_ptr<SoundWindow> soundWindow_;
    const AnalysisSource* editorLive_ = nullptr;

    // audio side
    DeckProcessor deck_;
    double fs_ = 48000.0;
    std::atomic<bool> active_{false};
    PresetValues values_{};
    double lookMs_ = 1.5;
    int oversampling_ = kOversamplingDefault;
    bool mono_ = false;
    double gainL_ = 0.0, gainR_ = 0.0; // the faders (DeckControl::gainL)
    bool bypass_ = false, dirty_ = true;
    SeqLockSlot<Snapshot> incoming_;
    std::atomic<Steinberg::uint32> latency_{0};
    std::atomic<bool> hostRoutes_{false}; // the host has delivered parameter changes to process()

    // controller side
    double faderL_ = 0.0, faderR_ = 0.0; // the window's L and R faders, dB
    bool faderLink_ = true;
    bool loading_ = false; // setState / a preset load in progress: no preset reloads from setParamNormalized
    // A preset or colour chosen in the window: the values it changes are told to the host too (tellHost)
    bool fromWindow_ = false;
    // Tells the host a value the controller changed by itself (beginEdit / performEdit / endEdit), so a host that keeps
    // the parameters' values for its set (and restores them one by one at the next start, never calling setState: the
    // client's DJ program) keeps the new one - not the value before a preset was chosen or changed in the window.
    void tellHost(ParamID id);
    // The stamp (kStampId) of the preset's and colour's values as last taken over (applied_): a host that restores a
    // set's parameters one by one restores it too; a stamp that is not the one of the preset in the settings file now
    // means the preset was changed since the set was saved - its values are loaded again (checkStamp, at activation
    // and when the window opens). A value changed in the set itself stays as long as its preset did not change.
    static double stampOf(const PresetValues& v);
    void updateStamp(bool tell);
    void checkStamp();
    bool stampRestored_ = false; // the host set the stamp (a restore)
    bool chainRestored_ = false; // the host set a chain value before the first activation (a restore, or a set from
                                 // before 0.1.253 - which has no stamp)
    bool stampChecked_ = false;  // checkStamp ran (the first activation or window)
    // the chain values exactly (a preset's 800 Hz split, not the 810 Hz of the nearest host step); a host or the
    // window moving a parameter to another step replaces the value with that step's
    PresetValues exact_{};
    PluginView* view_ = nullptr;
    std::atomic<bool> restart_{false}; // setProcessing(true): the deck fades in at the next process()
};

} // namespace ap::plugin
