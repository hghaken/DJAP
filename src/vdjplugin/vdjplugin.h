// SPDX-License-Identifier: GPL-3.0-or-later
// The native plug-in for VirtualDJ (docs/virtualdj.md): one deck - stereo in,
// stereo out, in place. An additional target beside the VST(R)3 plug-in, never a replacement (client, 2026-12-28:
// "houd de VST ook aan").
//
// It is a thin shell around that plug-in's own core (src/plugin: ap::plugin::Plugin and its window), compiled into
// this DLL a second time and used as a plain object - no VST host is involved. So both sound the same, show the same
// window with the same Sound, loudness, EQ, analysis, spectrum, Setup and About windows, and keep their choices in the
// same settings file (%APPDATA%\DJAP\DJAP-Plugin.ini; DJAP_PLUGIN_INI in a test), the decks linked where its Setup
// window says so. What this shell adds is VirtualDJ's side:
//   - OnProcessSamples hands one interleaved stereo buffer of `nb` frames, processed in place: split into two channels
//     and written back (no allocation: the buffers are made in OnStart).
//   - The window: VirtualDJ takes an HWND we make (OnGetUserInterface, VDJINTERFACE_DIALOG), gives it a title and shows
//     it as it is, a window on its own (seen 2026-12-28; no frame of VirtualDJ's around it): so it has a title bar and a
//     close box of its own. The core's window lives in it as a child, while it is shown.
//   - Four parameters for its mappers and buttons. VirtualDJ keeps their values, one set per plug-in and not per deck
//     (DJAP-VDJ.ini beside the DLL, seen 2026-12-28), and puts them back while they are declared; DJAP's own settings
//     file knows more (which EQ, the faders, ...), so the core's values are written over them (pull).
//   - There is no way to report latency, so the limiter's look-ahead is not compensated by the host: with the plug-in
//     on both decks they stay in time with each other, and look-ahead 0 is there for anyone who minds.
// The core belongs to one thread, the one that loaded the plug-in: a parameter that changes on another (a controller's
// mapping) is posted to it, and the labels are read from a copy.
// Its name is DJAP-VDJ, not DJAP: both plug-ins stand in one effects list, and VDJScript finds an effect by name.
#pragma once

#include "plugin.h"

#pragma warning(push, 0) // their SDK is not built with /W4 /WX, and defines WIN32_LEAN_AND_MEAN itself
#undef WIN32_LEAN_AND_MEAN
#include "vdjDsp8.h"
#pragma warning(pop)

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace ap::vdj {

// The parameters' ids are part of what VirtualDJ keeps and of what a mapper names: never change them, never use 3
// again (the loudness trim of the first test version, which had no window: with one it would be a hidden control).
enum ParamId {
    kIdBypass = 1, // the chain off: the input delayed by the look-ahead, bit-exact; each deck's own, off at a start
    kIdSound = 2,  // the sound (a loudness preset with an EQ), a place in the settings file's list
    kIdLook = 4,   // the limiter's look-ahead: 0, 1.5, 2, 3 or 5 ms
    kIdMono = 5,   // left and right mixed from the input on
};

class Plugin : public IVdjPluginDsp8, private Steinberg::IPlugFrame {
public:
    Plugin();
    ~Plugin() override;

    HRESULT VDJ_API OnLoad() override;
    HRESULT VDJ_API OnGetPluginInfo(TVdjPluginInfo8* info) override;
    ULONG VDJ_API Release() override;
    HRESULT VDJ_API OnGetUserInterface(TVdjPluginInterface8* ui) override;
    HRESULT VDJ_API OnStart() override;
    HRESULT VDJ_API OnStop() override;
    HRESULT VDJ_API OnProcessSamples(float* buffer, int nb) override;
    HRESULT VDJ_API OnParameter(int id) override;
    HRESULT VDJ_API OnGetParameterString(int id, char* outParam, int outParamSize) override;

private:
    // IPlugFrame: the core's window asks for another size (a screen of another scale)
    Steinberg::tresult PLUGIN_API resizeView(Steinberg::IPlugView* view, Steinberg::ViewRect* size) override;
    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID, void**) override { return Steinberg::kNoInterface; }
    Steinberg::uint32 PLUGIN_API addRef() override { return 1; } // owned by VirtualDJ (Release), never counted here
    Steinberg::uint32 PLUGIN_API release() override { return 1; }

    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp); // bell_ and holder_
    void apply(int id, double value); // a value of VirtualDJ's into the core (its thread)
    void pull();                      // the core's choices into the variables and labels (its thread)
    void note(const std::string& text) const; // a line in the log, with the instance's number
    bool open();                      // the core's window into holder_
    void shut();                      // and out of it, with the windows it opened
    void own();                       // holder_ in front of VirtualDJ's main window, always
    void fit(int width, int height);  // holder_ around a content of this size
    void noteWindow();                // where VirtualDJ put the window
    double variable(int id) const;

    // The parameters themselves: VirtualDJ writes into them and saves them (DeclareParameter takes their addresses).
    int bypass_ = 0, mono_ = 0;
    float sound_ = 0.0f, look_ = 0.25f;

    Steinberg::IPtr<ap::plugin::Plugin> core_;
    Steinberg::IPtr<Steinberg::IPlugView> view_;
    DWORD thread_ = 0;       // the core's
    HWND bell_ = nullptr;    // a message-only window on it: values from other threads, and the timer for pull()
    HWND holder_ = nullptr;  // the window VirtualDJ gets; the core's is its child
    int ticks_ = 0;          // since the core's window was made
    bool withOwner_ = false; // hidden or shown because VirtualDJ was minimised or restored
    int slot_ = 0;

    std::mutex labels_;      // for the texts below; never taken by the audio
    std::string soundText_, lookText_;

    std::vector<float> left_, right_; // one block, split from the interleaved buffer
    double fs_ = 0.0;                 // the rate the core was prepared for (0: not yet)
    std::atomic<bool> running_{false};
};

} // namespace ap::vdj
