// SPDX-License-Identifier: GPL-3.0-or-later
// plugin_test: loads the built DJAP.vst3 as a host does (the SDK's hosting classes) and checks that it sounds
// exactly like the program's deck: bit-exact against a DeckProcessor with the same values, at odd block sizes,
// after a parameter change, after a project's state is stored and loaded into a new instance, in Bypass; and that
// it tells the host its latency. No audio device: everything runs in memory.
// Usage: plugin_test [--frames] [path to DJAP.vst3]   (default: the bundle of the same build)
//   --frames: also the places of the host's windows around two plug-in windows (shows a few small windows for about
//   5 s; not in tools\run_tests.ps1)
#include "check.h"
#include "deck.h"
#include "params.h"
#include "pluginids.h"

#include "base/source/fstreamer.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/processdata.h"

#include <windows.h>
#include <dwmapi.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace {

constexpr double kRate = 48000.0;
constexpr int kMaxBlock = 1024;

// A test signal: a tone and noise that swell, so leveller, compressor and limiter all work.
std::vector<float> signal(int frames, int channel) {
    std::vector<float> x(static_cast<size_t>(frames));
    uint32_t seed = 12345u + static_cast<uint32_t>(channel) * 777u;
    for (int i = 0; i < frames; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const double noise = (static_cast<int32_t>(seed) / 2147483648.0);
        const double t = i / kRate;
        const double swell = 0.2 + 0.8 * (0.5 + 0.5 * std::sin(2 * 3.14159265358979 * t / 3.0));
        x[static_cast<size_t>(i)] =
            static_cast<float>(swell * (0.4 * std::sin(2 * 3.14159265358979 * 110.0 * t) + 0.15 * noise));
    }
    return x;
}

// The values of a stored state (the plug-in's own format: plugin.cpp getState).
struct State {
    std::string preset, colour;
    double look = 1.5;
    bool bypass = false;
    ap::PresetValues values{};
};

bool parseState(MemoryStream& m, State& st) {
    m.seek(0, IBStream::kIBSeekSet, nullptr);
    IBStreamer s(&m, kLittleEndian);
    int32 version = 0, count = 0;
    if (!s.readInt32(version)) return false;
    auto text = [&s]() {
        std::unique_ptr<char8[]> t(s.readStr8());
        return std::string(t ? t.get() : "");
    };
    st.preset = text();
    st.colour = text();
    int8 bypass = 0;
    if (!s.readDouble(st.look) || !s.readInt8(bypass) || !s.readInt32(count)) return false;
    st.bypass = bypass != 0;
    st.values = ap::defaultValues();
    for (int32 i = 0; i < count; ++i) {
        const std::string key = text();
        double x = 0;
        if (!s.readDouble(x)) return false;
        for (int p = 0; p < ap::kParamCount; ++p)
            if (key == ap::paramInfo(p).key) st.values[static_cast<size_t>(p)] = x;
    }
    return true;
}

struct Instance {
    IPtr<IComponent> component;
    FUnknownPtr<IAudioProcessor> processor;
    FUnknownPtr<IEditController> controller;
    HostProcessData data;

    bool open(const VST3::Hosting::Module::Ptr& module, FUnknown* host) {
        for (const auto& info : module->getFactory().classInfos())
            if (info.category() == kVstAudioEffectClass) {
                component = module->getFactory().createInstance<IComponent>(info.ID());
                break;
            }
        if (!component || component->initialize(host) != kResultOk) return false;
        processor = FUnknownPtr<IAudioProcessor>(component);
        controller = FUnknownPtr<IEditController>(component);
        if (!processor || !controller) return false;
        SpeakerArrangement st = SpeakerArr::kStereo;
        if (processor->setBusArrangements(&st, 1, &st, 1) != kResultTrue) return false;
        ProcessSetup setup{kRealtime, kSample32, kMaxBlock, kRate};
        if (processor->setupProcessing(setup) != kResultOk) return false;
        component->activateBus(kAudio, kInput, 0, true);
        component->activateBus(kAudio, kOutput, 0, true);
        if (!data.prepare(*component, kMaxBlock, kSample32)) return false;
        return true;
    }
    void start() {
        component->setActive(true);
        processor->setProcessing(true);
    }
    // Processes `frames` frames of in into out (the plug-in's own buffers), with optional parameter changes.
    void run(const float* inL, const float* inR, float* outL, float* outR, int frames, IParameterChanges* changes) {
        data.numSamples = frames;
        std::memcpy(data.inputs[0].channelBuffers32[0], inL, sizeof(float) * static_cast<size_t>(frames));
        std::memcpy(data.inputs[0].channelBuffers32[1], inR, sizeof(float) * static_cast<size_t>(frames));
        data.inputParameterChanges = changes;
        processor->process(data);
        std::memcpy(outL, data.outputs[0].channelBuffers32[0], sizeof(float) * static_cast<size_t>(frames));
        std::memcpy(outR, data.outputs[0].channelBuffers32[1], sizeof(float) * static_cast<size_t>(frames));
        data.inputParameterChanges = nullptr;
    }
    void close() {
        if (!component) return;
        processor->setProcessing(false);
        component->setActive(false);
        data.unprepare();
        component->terminate();
    }
    State state() {
        MemoryStream m;
        component->getState(&m);
        State st;
        CHECK(parseState(m, st));
        return st;
    }
};

// The reference: the program's deck with the values of a state.
void configure(ap::DeckProcessor& deck, const State& st) {
    ap::DeckControl ctl;
    ctl.lookMs = st.look;
    ctl.processing = !st.bypass;
    deck.publish(ap::makeDeckConfig(st.values, ctl, kRate));
}

int differences(const std::vector<float>& a, const std::vector<float>& b, size_t from = 0) {
    int n = 0;
    for (size_t i = from; i < a.size() && i < b.size(); ++i)
        if (a[i] != b[i]) ++n;
    return n;
}

} // namespace

// The plug-in's settings file for the whole run: a scratch file in %TEMP%, never the user's DJAP-Plugin.ini in
// AppData (which the plug-in would otherwise make as a copy of the program's DJAP.ini); a part that needs a file
// of its own sets DJAP_PLUGIN_INI and puts this one back afterwards.
static std::filesystem::path g_scratchIni;
static void scratchIni() { SetEnvironmentVariableW(L"DJAP_PLUGIN_INI", g_scratchIni.wstring().c_str()); }

int main(int argc, char** argv) {
    {
        std::error_code ec;
        const std::filesystem::path dir =
            std::filesystem::temp_directory_path() / ("djap-plugin-test-" + std::to_string(GetCurrentProcessId()));
        std::filesystem::create_directories(dir, ec);
        g_scratchIni = dir / "DJAP-Plugin.ini";
        scratchIni();
    }
    // the bundle the build made next to this program (tools\run_tests.ps1 runs it without arguments)
    std::string path;
    bool hostFrames = false;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--frames") == 0) hostFrames = true;
        else path = argv[i];
    if (path.empty()) {
        char exe[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        const std::string self = exe;
        path = self.substr(0, self.find_last_of('\\')) + "\\VST3\\Release\\DJAP.vst3";
    }
    std::string error;
    auto module = VST3::Hosting::Module::create(path, error);
    if (!module) {
        std::printf("FAIL: the plug-in did not load: %s\n", error.c_str());
        return 1;
    }
    HostApplication host;

    // 0. the parameter ids: unique, apart from the four extra ones (a host keys automation and projects on them)
    {
        int clashes = 0;
        for (int p = 0; p < ap::kParamCount; ++p) {
            const ParamID id = ap::plugin::paramId(p);
            clashes += id < 1000;
            for (int q = p + 1; q < ap::kParamCount; ++q) clashes += id == ap::plugin::paramId(q);
            clashes += ap::plugin::paramIndex(id) != p;
        }
        std::printf("-- %d parameter ids, %d clashes\n", ap::kParamCount, clashes);
        CHECK(clashes == 0);
    }
    const int frames = static_cast<int>(kRate * 8);
    const std::vector<float> inL = signal(frames, 0), inR = signal(frames, 1);
    const int blocks[] = {512, 333, 1024, 64, 1};

    // 1. bit-exact with the program's deck, block sizes of every kind, then a parameter change mid-way
    {
        Instance a;
        CHECK(a.open(module, &host));
        const State st = a.state();
        std::printf("-- start: preset %s, colour %s, look-ahead %.1f ms\n", st.preset.c_str(), st.colour.c_str(), st.look);
        CHECK(a.processor->getLatencySamples() == static_cast<uint32>(std::lround(st.look * kRate / 1000.0)));
        a.start();
        ap::DeckProcessor ref;
        ref.prepare(kRate);
        configure(ref, st);
        ref.startFadeIn();
        std::vector<float> pl(frames), pr(frames), rl(inL), rr(inR);
        const ParamID target = ap::plugin::paramId(ap::pTarget);
        int pos = 0, b = 0;
        bool changed = false;
        while (pos < frames) {
            const int n = std::min(blocks[b++ % 5], frames - pos);
            ParameterChanges changes(1);
            IParameterChanges* withChange = nullptr;
            State now = st;
            if (!changed && pos >= frames / 2) { // the target from -14 to -10 LUFS, as a host's automation
                changed = true;
                int32 qi = 0, pi = 0;
                IParamValueQueue* q = changes.addParameterData(target, qi);
                const double norm = static_cast<double>(ap::paramPositionOf(ap::pTarget, -10.0)) /
                                    ap::paramPositions(ap::pTarget);
                q->addPoint(0, norm, pi);
                withChange = &changes;
                now.values[ap::pTarget] = -10.0;
                configure(ref, now);
            }
            a.run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)], &pl[static_cast<size_t>(pos)],
                  &pr[static_cast<size_t>(pos)], n, withChange);
            ref.process(&rl[static_cast<size_t>(pos)], &rr[static_cast<size_t>(pos)], n);
            pos += n;
        }
        const int diff = differences(pl, rl) + differences(pr, rr);
        std::printf("-- the program's deck and the plug-in, 8 s at blocks 512 / 333 / 1024 / 64 / 1, target changed "
                    "half-way: %d samples differ\n", diff);
        CHECK(diff == 0);
        a.close();
    }

    // 2. a project: values changed (a preset from the list, a colour value), stored, loaded into a new instance
    {
        Instance a;
        CHECK(a.open(module, &host));
        a.start();
        ParameterChanges changes(2);
        int32 qi = 0, pi = 0;
        // the preset list's last-but-one entry, Very Loud among the shipped ones, and the bass level +3 dB
        ParameterInfo info{};
        a.controller->getParameterInfo(0, info); // the preset list (id 1) comes first
        CHECK(info.id == ap::plugin::kPresetId);
        const int items = info.stepCount; // presets in the list (the last step is "(other values)")
        changes.addParameterData(ap::plugin::kPresetId, qi)->addPoint(0, (items - 1.0) / items, pi);
        changes.addParameterData(ap::plugin::paramId(ap::pToneBass), qi)
            ->addPoint(0, static_cast<double>(ap::paramPositionOf(ap::pToneBass, 3.0)) / ap::paramPositions(ap::pToneBass), pi);
        std::vector<float> l(512), r(512);
        a.run(inL.data(), inR.data(), l.data(), r.data(), 512, &changes);
        // the host also tells the controller (as for any automation)
        a.controller->setParamNormalized(ap::plugin::kPresetId, (items - 1.0) / items);
        a.controller->setParamNormalized(ap::plugin::paramId(ap::pToneBass),
                                         static_cast<double>(ap::paramPositionOf(ap::pToneBass, 3.0)) /
                                             ap::paramPositions(ap::pToneBass));
        MemoryStream stored;
        a.component->getState(&stored);
        State st;
        CHECK(parseState(stored, st));
        std::printf("-- stored: preset %s, bass level %+.1f dB, target %.1f LUFS\n", st.preset.c_str(),
                    st.values[ap::pToneBass], st.values[ap::pTarget]);
        CHECK(st.values[ap::pToneBass] == 3.0);
        a.close();

        Instance b;
        CHECK(b.open(module, &host));
        stored.seek(0, IBStream::kIBSeekSet, nullptr);
        CHECK(b.component->setState(&stored) == kResultOk);
        const State back = b.state();
        CHECK(back.preset == st.preset);
        int same = 0;
        for (int p = 0; p < ap::kParamCount; ++p) same += back.values[static_cast<size_t>(p)] == st.values[static_cast<size_t>(p)];
        std::printf("-- loaded into a new instance: %d of %d values the same\n", same, ap::kParamCount);
        CHECK(same == ap::kParamCount);
        b.start();
        ap::DeckProcessor ref;
        ref.prepare(kRate);
        configure(ref, st);
        ref.startFadeIn();
        std::vector<float> pl(frames), pr(frames), rl(inL), rr(inR);
        for (int pos = 0; pos < frames; pos += 512) {
            const int n = std::min(512, frames - pos);
            b.run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)], &pl[static_cast<size_t>(pos)],
                  &pr[static_cast<size_t>(pos)], n, nullptr);
            ref.process(&rl[static_cast<size_t>(pos)], &rr[static_cast<size_t>(pos)], n);
        }
        const int diff = differences(pl, rl) + differences(pr, rr);
        std::printf("-- the loaded project against the program's deck with the stored values: %d samples differ\n", diff);
        CHECK(diff == 0);
        b.close();
    }

    // 3. Bypass: the input, delayed by the look-ahead, bit for bit (after the 5 ms start fade)
    {
        Instance a;
        CHECK(a.open(module, &host));
        a.start();
        ParameterChanges changes(1);
        int32 qi = 0, pi = 0;
        changes.addParameterData(ap::plugin::kBypassId, qi)->addPoint(0, 1.0, pi);
        std::vector<float> pl(frames), pr(frames);
        for (int pos = 0; pos < frames; pos += 512) {
            const int n = std::min(512, frames - pos);
            a.run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)], &pl[static_cast<size_t>(pos)],
                  &pr[static_cast<size_t>(pos)], n, pos == 0 ? &changes : nullptr);
        }
        const int look = static_cast<int>(a.processor->getLatencySamples());
        int diff = 0;
        for (int i = static_cast<int>(kRate * 0.05); i < frames; ++i)
            diff += pl[static_cast<size_t>(i)] != inL[static_cast<size_t>(i - look)] ||
                    pr[static_cast<size_t>(i)] != inR[static_cast<size_t>(i - look)];
        std::printf("-- Bypass: the input delayed by %d samples; %d samples differ\n", look, diff);
        CHECK(diff == 0);
        a.close();
    }

    // 3b. a host that never passes parameter changes to process() (one DJ program does not, for a plug-in whose
    // controller and processor are one object): the processing follows the controller itself - a target change
    // half-way, bit-exact with the deck, then Bypass
    {
        Instance a;
        CHECK(a.open(module, &host));
        const State st = a.state();
        a.start();
        ap::DeckProcessor ref;
        ref.prepare(kRate);
        configure(ref, st);
        ref.startFadeIn();
        std::vector<float> pl(frames), pr(frames), rl(inL), rr(inR);
        const int half = frames / 2 / 441 * 441;
        for (int pos = 0; pos < frames; pos += 441) {
            const int n = std::min(441, frames - pos);
            if (pos == half) { // as the window or the host's own slider would: the controller only
                a.controller->setParamNormalized(ap::plugin::paramId(ap::pTarget),
                                                 static_cast<double>(ap::paramPositionOf(ap::pTarget, -10.0)) /
                                                     ap::paramPositions(ap::pTarget));
                State now = st;
                now.values[ap::pTarget] = -10.0;
                configure(ref, now);
            }
            a.run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)], &pl[static_cast<size_t>(pos)],
                  &pr[static_cast<size_t>(pos)], n, nullptr);
            ref.process(&rl[static_cast<size_t>(pos)], &rr[static_cast<size_t>(pos)], n);
        }
        const int diff = differences(pl, rl) + differences(pr, rr);
        std::printf("-- a host that passes no changes to the processing: the target changed through the controller "
                    "only: %d samples differ\n", diff);
        CHECK(diff == 0);

        a.controller->setParamNormalized(ap::plugin::kBypassId, 1.0);
        const int second = static_cast<int>(kRate);
        std::vector<float> bl(static_cast<size_t>(second)), br(static_cast<size_t>(second));
        for (int pos = 0; pos < second; pos += 441)
            a.run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)], &bl[static_cast<size_t>(pos)],
                  &br[static_cast<size_t>(pos)], std::min(441, second - pos), nullptr);
        const int look = static_cast<int>(a.processor->getLatencySamples());
        int same = 0;
        for (int i = static_cast<int>(kRate / 2); i < static_cast<int>(kRate); ++i)
            same += bl[static_cast<size_t>(i)] == inL[static_cast<size_t>(i - look)] &&
                    br[static_cast<size_t>(i)] == inR[static_cast<size_t>(i - look)];
        std::printf("-- ... and Bypass through the controller only: %d of %d samples are the delayed input\n", same,
                    static_cast<int>(kRate / 2));
        CHECK(same == static_cast<int>(kRate / 2));
        a.close();
    }

    // 3c. a host that passes the window's edits on to process() hands back slider positions: the position of an exact
    // value (the preset's 2500 Hz split is position 217 of a logarithmic scale = 2520 Hz) must not replace it
    {
        Instance a;
        CHECK(a.open(module, &host));
        const State st = a.state();
        a.start();
        ap::DeckProcessor ref;
        ref.prepare(kRate);
        configure(ref, st);
        ref.startFadeIn();
        const int p = ap::pDensSplit3;
        const double exact = st.values[static_cast<size_t>(p)];
        const int position = ap::paramPositionOf(p, exact);
        CHECK(ap::paramValueAt(p, position) != exact); // else this test shows nothing
        ParameterChanges changes(1);
        int32 qi = 0, pi = 0;
        changes.addParameterData(ap::plugin::paramId(p), qi)
            ->addPoint(0, static_cast<double>(position) / ap::paramPositions(p), pi);
        std::vector<float> pl(frames), pr(frames), rl(inL), rr(inR);
        for (int pos = 0; pos < frames; pos += 441) {
            const int n = std::min(441, frames - pos);
            a.run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)], &pl[static_cast<size_t>(pos)],
                  &pr[static_cast<size_t>(pos)], n, pos == 441 ? &changes : nullptr);
            ref.process(&rl[static_cast<size_t>(pos)], &rr[static_cast<size_t>(pos)], n);
        }
        const int diff = differences(pl, rl) + differences(pr, rr);
        std::printf("-- a host that hands back the position of an exact value (%.0f Hz, position %d = %.0f Hz): %d "
                    "samples differ\n", exact, position, ap::paramValueAt(p, position), diff);
        CHECK(diff == 0);
        a.close();
    }

    // 4. the look-ahead parameter changes the latency the host is told
    {
        Instance a;
        CHECK(a.open(module, &host));
        // a list of the window's choices 0, 1.5, 2, 3, 5 ms: 3 ms is the fourth (0.75)
        ParameterInfo pi{};
        for (int32 i = 0; i < a.controller->getParameterCount(); ++i)
            if (a.controller->getParameterInfo(i, pi) == kResultOk && pi.id == ap::plugin::kLookId) break;
        CHECK(pi.id == ap::plugin::kLookId && pi.stepCount == 4 && (pi.flags & ParameterInfo::kIsList));
        a.controller->setParamNormalized(ap::plugin::kLookId, 0.75);
        std::printf("-- look-ahead 3.0 ms: latency %u samples\n", a.processor->getLatencySamples());
        CHECK(a.processor->getLatencySamples() == 144);
        String128 shown{};
        a.controller->getParamStringByValue(ap::plugin::kLookId, 0.75, shown);
        CHECK(shown[0] == '3' && shown[1] == '.' && shown[2] == '0' && shown[3] == 0);
        // a value between the list's points (a host's automation) runs - and is reported - as the nearest point
        a.controller->setParamNormalized(ap::plugin::kLookId, 0.3);
        CHECK(a.processor->getLatencySamples() == static_cast<uint32>(ap::lookFrames(1.5, kRate)));
        // the EQ's count: "MB" at its lowest (the MB Compressor's rule), then 4 .. 10; typed back the same way
        const ParamID bandsId = ap::plugin::paramId(ap::pToneBands);
        a.controller->getParamStringByValue(bandsId, 0.0, shown);
        CHECK(shown[0] == 'M' && shown[1] == 'B' && shown[2] == 0);
        a.controller->getParamStringByValue(bandsId, 1.0, shown);
        CHECK(shown[0] == '1' && shown[1] == '0' && shown[2] == 0);
        ParamValue typed = -1.0;
        String128 mb{'M', 'B', 0};
        CHECK(a.controller->getParamValueByString(bandsId, mb, typed) == kResultOk && typed == 0.0);
        String128 seven{'7', 0};
        CHECK(a.controller->getParamValueByString(bandsId, seven, typed) == kResultOk &&
              std::fabs(typed - static_cast<double>(ap::paramPositionOf(ap::pToneBands, 7)) /
                                    ap::paramPositions(ap::pToneBands)) < 1e-12);
        std::printf("-- the EQ's count: \"MB\" at 0, \"10\" at 1, \"7\" typed -> %.4f\n", typed);
        a.close();
    }

    // 4. an old project (0.1.458 and before: no ToneBands, Air, Body, Upper-mid) whose EQ is not in the settings file:
    // the keys it does not have take their defaults - MB, 0 dB, so it sounds as it did - not this instance's values
    // (phase 1 review, 2026-12-04)
    {
        Instance a;
        CHECK(a.open(module, &host));
        auto set = [&a](int p, double x) {
            a.controller->setParamNormalized(ap::plugin::paramId(p), static_cast<double>(ap::paramPositionOf(p, x)) /
                                                                         ap::paramPositions(p));
        };
        set(ap::pToneBands, 10); // this instance: ten points, the air up
        set(ap::pToneAir, 6.0);
        set(ap::pToneBody, -4.0);
        CHECK(a.state().values[ap::pToneBands] == 10.0 && a.state().values[ap::pToneAir] == 6.0);
        const int newKeys[] = {ap::pToneBands, ap::pToneAir, ap::pToneAirFreq, ap::pToneBody, ap::pToneBodyFreq,
                               ap::pToneUpperMid, ap::pToneUpperMidFreq};
        auto isNew = [&newKeys](int p) {
            for (int k : newKeys)
                if (k == p) return true;
            return false;
        };
        MemoryStream m;
        {
            IBStreamer s(&m, kLittleEndian);
            s.writeInt32(4);
            s.writeStr8("");
            s.writeStr8("NoSuchEQ"); // an EQ deleted since, or one of another PC
            s.writeDouble(1.5);
            s.writeInt8(0);
            for (int pass = 0; pass < 2; ++pass) { // the values, then the base (version 4): the old keys only
                if (pass == 1) {
                    s.writeInt32(4); // oversampling
                    s.writeInt8(0);  // mono
                }
                s.writeInt32(ap::kParamCount - 7);
                for (int p = 0; p < ap::kParamCount; ++p) {
                    if (isNew(p)) continue;
                    s.writeStr8(ap::paramInfo(p).key);
                    s.writeDouble(ap::paramInfo(p).def);
                }
            }
        }
        m.seek(0, IBStream::kIBSeekSet, nullptr);
        CHECK(a.component->setState(&m) == kResultOk);
        const State back = a.state();
        std::printf("-- an old project with an unknown EQ: bands %.0f (3 = MB), air %+.1f dB, body %+.1f dB\n",
                    back.values[ap::pToneBands], back.values[ap::pToneAir], back.values[ap::pToneBody]);
        for (int k : newKeys) CHECK(back.values[static_cast<size_t>(k)] == ap::paramInfo(k).def);
        a.close();
    }

    // 4a. an old project's look-ahead under 1.5 ms (0.5 and 1.0 were choices once) runs, shows and is reported as
    // 1.5 ms from the start - not first 66 frames and 72 after the next edit (outside review)
    {
        Instance a;
        CHECK(a.open(module, &host));
        MemoryStream m;
        {
            IBStreamer s(&m, kLittleEndian);
            s.writeInt32(2);
            s.writeStr8("");
            s.writeStr8("");
            s.writeDouble(1.0);
            s.writeInt8(0);
            s.writeInt32(0); // no values: the defaults
            s.writeInt32(4);
        }
        m.seek(0, IBStream::kIBSeekSet, nullptr);
        CHECK(a.component->setState(&m) == kResultOk);
        const uint32 before = a.processor->getLatencySamples();
        CHECK(before == static_cast<uint32>(ap::lookFrames(1.5, kRate)));
        CHECK(a.controller->getParamNormalized(ap::plugin::kLookId) == 0.25); // 1.5 ms in the list
        a.controller->setParamNormalized(ap::plugin::kBypassId, 1.0); // another edit
        CHECK(a.processor->getLatencySamples() == before);
        std::printf("-- an old project's 1.0 ms: %u samples (1.5 ms) from the start\n", before);
        a.close();
    }

    // 4b. the oversampling (2x, 4x, 8x; 4x by default) is a parameter and goes with the project
    {
        Instance a, b;
        CHECK(a.open(module, &host));
        CHECK(a.controller->getParamNormalized(ap::plugin::kOversamplingId) == 0.5); // 4x
        a.controller->setParamNormalized(ap::plugin::kOversamplingId, 1.0);       // 8x
        MemoryStream m;
        CHECK(a.component->getState(&m) == kResultOk);
        m.seek(0, IBStream::kIBSeekSet, nullptr);
        CHECK(b.open(module, &host));
        CHECK(b.component->setState(&m) == kResultOk);
        const double loaded = b.controller->getParamNormalized(ap::plugin::kOversamplingId);
        std::printf("-- oversampling 8x stored and loaded: %s\n", loaded == 1.0 ? "8x" : "NOT 8x");
        CHECK(loaded == 1.0);
        a.close();
        b.close();
    }

    // 4c. mono (off by default) is a parameter and goes with the project (state version 3)
    {
        Instance a, b;
        CHECK(a.open(module, &host));
        CHECK(a.controller->getParamNormalized(ap::plugin::kMonoId) == 0.0);
        a.controller->setParamNormalized(ap::plugin::kMonoId, 1.0);
        MemoryStream m;
        CHECK(a.component->getState(&m) == kResultOk);
        m.seek(0, IBStream::kIBSeekSet, nullptr);
        CHECK(b.open(module, &host));
        CHECK(b.component->setState(&m) == kResultOk);
        const double loaded = b.controller->getParamNormalized(ap::plugin::kMonoId);
        std::printf("-- mono stored and loaded: %s\n", loaded == 1.0 ? "mono" : "NOT mono");
        CHECK(loaded == 1.0);
        a.close();
        b.close();
    }

    // 4d. a project loaded after its preset changed in the settings file (client, 2026-10-29: "noise and stereo not
    // taken over after the start"): the values the project left as the preset had them take the preset's values now,
    // a value changed in the project stays. On a scratch settings file (DJAP_PLUGIN_INI), never the user's.
    {
        const std::filesystem::path ini = std::filesystem::temp_directory_path() / "djap_plugin_test.ini";
        std::error_code ec;
        std::filesystem::remove(ini, ec);
        SetEnvironmentVariableW(L"DJAP_PLUGIN_INI", ini.wstring().c_str());
        Instance a, b;
        CHECK(a.open(module, &host)); // no file yet: the shipped lists, Medium with Neutral
        const double ceiling = static_cast<double>(ap::paramPositionOf(ap::pLimCeiling, -2.0)) /
                               ap::paramPositions(ap::pLimCeiling);
        a.controller->setParamNormalized(ap::plugin::paramId(ap::pLimCeiling), ceiling); // this project's own change
        MemoryStream m;
        CHECK(a.component->getState(&m) == kResultOk);
        {
            std::ofstream f(ini);
            f << "[Preset Medium]\nWidthOn=1\nWidth=200\nBassWidth=0\nNoiseOn=1\n"; // the preset changed meanwhile
        }
        CHECK(b.open(module, &host));
        m.seek(0, IBStream::kIBSeekSet, nullptr);
        CHECK(b.component->setState(&m) == kResultOk);
        const State back = b.state();
        std::printf("-- the preset changed after the project was saved: width %s %.0f %%, bass width %.0f %%, noise %s, "
                    "the project's own ceiling %.1f dBTP\n",
                    back.values[ap::pWidthOn] >= 0.5 ? "on" : "OFF", back.values[ap::pWidth], back.values[ap::pBassWidth],
                    back.values[ap::pNoiseOn] >= 0.5 ? "on" : "OFF", back.values[ap::pLimCeiling]);
        CHECK(back.preset == "Medium");
        CHECK(back.values[ap::pWidthOn] == 1.0 && back.values[ap::pWidth] == 200.0 && back.values[ap::pBassWidth] == 0.0);
        CHECK(back.values[ap::pNoiseOn] == 1.0);
        CHECK(back.values[ap::pLimCeiling] == -2.0);
        // a project of a version before the base (state version 3, as 0.1.245 wrote it): the named preset's values now
        {
            MemoryStream old;
            IBStreamer w(&old, kLittleEndian);
            w.writeInt32(3);
            w.writeStr8("Medium");
            w.writeStr8("Neutral");
            w.writeDouble(1.5);
            w.writeInt8(0);
            w.writeInt32(2);
            w.writeStr8(ap::paramInfo(ap::pWidthOn).key);
            w.writeDouble(0.0);
            w.writeStr8(ap::paramInfo(ap::pLimCeiling).key);
            w.writeDouble(-2.0);
            w.writeInt32(4); // oversampling
            w.writeInt8(0);  // mono
            Instance c;
            CHECK(c.open(module, &host));
            old.seek(0, IBStream::kIBSeekSet, nullptr);
            CHECK(c.component->setState(&old) == kResultOk);
            const State o = c.state();
            std::printf("-- a version-3 project: width %s, ceiling %.1f dBTP (Medium's now)\n",
                        o.values[ap::pWidthOn] >= 0.5 ? "on" : "OFF", o.values[ap::pLimCeiling]);
            CHECK(o.values[ap::pWidthOn] == 1.0 && o.values[ap::pLimCeiling] == -1.0);
            c.close();
        }
        // 4e. a host that keeps a set's parameter values and restores them one by one after initialize - only the
        // ones that differ - and never calls setState (the client's DJ program, seen in a log 2026-10-29)
        {
            using Stored = std::vector<std::pair<ParamID, ParamValue>>;
            auto keep = [](Instance& i) { // what such a host keeps for its set
                Stored s;
                for (int32 k = 0; k < i.controller->getParameterCount(); ++k) {
                    ParameterInfo info{};
                    i.controller->getParameterInfo(k, info);
                    s.push_back({info.id, i.controller->getParamNormalized(info.id)});
                }
                return s;
            };
            auto restore = [](Instance& i, const Stored& s) {
                for (const auto& [id, v] : s)
                    if (i.controller->getParamNormalized(id) != v) i.controller->setParamNormalized(id, v);
            };
            auto writeIni = [&ini](bool noise) {
                std::ofstream f(ini);
                f << "[Preset Medium]\nWidthOn=1\nWidth=200\nBassWidth=0\nNoiseOn=" << (noise ? 1 : 0) << "\n";
            };
            const double ceiling2 = static_cast<double>(ap::paramPositionOf(ap::pLimCeiling, -2.0)) /
                                    ap::paramPositions(ap::pLimCeiling);
            // a set saved with Medium (Noise off) and a ceiling of its own; then Noise switched on in the preset
            writeIni(false);
            Instance s1;
            CHECK(s1.open(module, &host));
            s1.start(); // a running plug-in: its stamp is set
            s1.controller->setParamNormalized(ap::plugin::paramId(ap::pLimCeiling), ceiling2);
            const Stored set1 = keep(s1);
            s1.close();
            // a set kept before 0.1.253: no stamp in it - and the preset changed since (Noise on): the preset's values
            {
                Stored old;
                for (const auto& e : set1)
                    if (e.first != ap::plugin::kStampId) old.push_back(e);
                writeIni(true);
                Instance o;
                CHECK(o.open(module, &host));
                restore(o, old);
                o.start();
                const State r = o.state();
                std::printf("-- a host restoring a set of before the stamp: noise %s (the preset's now)\n",
                            r.values[ap::pNoiseOn] >= 0.5 ? "on" : "OFF");
                CHECK(r.values[ap::pNoiseOn] == 1.0 && r.values[ap::pWidthOn] == 1.0);
                o.close();
            }
            writeIni(true);
            Instance s2;
            CHECK(s2.open(module, &host));
            restore(s2, set1);
            s2.start();
            const State r2 = s2.state();
            std::printf("-- a host restoring parameters, the preset changed since: noise %s, width %s (the preset's now), "
                        "ceiling %.1f\n",
                        r2.values[ap::pNoiseOn] >= 0.5 ? "on" : "OFF", r2.values[ap::pWidthOn] >= 0.5 ? "on" : "OFF",
                        r2.values[ap::pLimCeiling]);
            CHECK(r2.values[ap::pNoiseOn] == 1.0 && r2.values[ap::pWidthOn] == 1.0);
            // the same set saved again (now with the new preset) and a ceiling of its own: the preset unchanged, the
            // set's own value stays
            s2.controller->setParamNormalized(ap::plugin::paramId(ap::pLimCeiling), ceiling2);
            const Stored set2 = keep(s2);
            s2.close();
            Instance s3;
            CHECK(s3.open(module, &host));
            restore(s3, set2);
            s3.start();
            const State r3 = s3.state();
            std::printf("-- the preset unchanged: noise %s, the set's own ceiling %.1f dBTP\n",
                        r3.values[ap::pNoiseOn] >= 0.5 ? "on" : "OFF", r3.values[ap::pLimCeiling]);
            CHECK(r3.values[ap::pNoiseOn] == 1.0 && r3.values[ap::pLimCeiling] == -2.0);
            s3.close();
        }
        scratchIni();
        std::filesystem::remove(ini, ec);
        a.close();
        b.close();
    }

    // 4f. a host that keeps no plug-in state and sets every parameter back to its default at its start (the client's
    // DJ program, a load log of 2026-10-30): each instance keeps its own choices in the settings file - the first one
    // open as 1, the second as 2 - and takes them at its next start. The choices are made in the plug-in's window.
    {
        const std::filesystem::path ini = std::filesystem::temp_directory_path() / "djap_plugin_test_slots.ini";
        std::error_code ec;
        std::filesystem::remove(ini, ec);
        SetEnvironmentVariableW(L"DJAP_PLUGIN_INI", ini.wstring().c_str());
        SetEnvironmentVariableW(L"DJAP_NO_UPDATE_CHECK", L"1");
        // an item of the window's list chosen as a click chooses it (CBN_SELENDOK to the window)
        auto pick = [](Instance& i, int listId, const wchar_t* name) {
            HWND parent = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
            IPtr<IPlugView> view = owned(i.controller->createView(ViewType::kEditor));
            bool ok = false;
            if (parent && view && view->attached(parent, kPlatformTypeHWND) == kResultOk) {
                HWND w = FindWindowExW(parent, nullptr, nullptr, nullptr);
                HWND list = w ? GetDlgItem(w, listId) : nullptr;
                const LRESULT k = list ? SendMessageW(list, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1),
                                                      reinterpret_cast<LPARAM>(name))
                                       : CB_ERR;
                if (k != CB_ERR) {
                    SendMessageW(list, CB_SETCURSEL, static_cast<WPARAM>(k), 0);
                    SendMessageW(w, WM_COMMAND, MAKEWPARAM(listId, CBN_SELENDOK), reinterpret_cast<LPARAM>(list));
                    ok = true;
                }
                view->removed();
            }
            if (parent) DestroyWindow(parent);
            return ok;
        };
        auto fileText = [&ini] {
            std::ifstream f(ini);
            std::stringstream t;
            t << f.rdbuf();
            return t.str();
        };
        {
            Instance a, b; // instances 1 and 2 (deck 1 and deck 2); the window's list is the sounds (2026-11-13)
            CHECK(a.open(module, &host) && b.open(module, &host));
            CHECK(pick(a, 1, L"'s-Hertogenbosch")); // Loud with Warm
            CHECK(pick(b, 1, L"Den Haag"));         // Gentle with Warm
            a.close();
            b.close();
        }
        const std::string text = fileText();
        CHECK(text.find("Loudness1=Loud\n") != std::string::npos && text.find("Colour2=Warm\n") != std::string::npos);
        CHECK(text.find("Sound1='s-Hertogenbosch\n") != std::string::npos && text.find("Sound2=Den Haag\n") != std::string::npos);
        {
            Instance a, b;
            CHECK(a.open(module, &host) && b.open(module, &host));
            const State sa = a.state(), sb = b.state();
            std::printf("-- the next start: instance 1 %s with %s, instance 2 %s with %s\n", sa.preset.c_str(),
                        sa.colour.c_str(), sb.preset.c_str(), sb.colour.c_str());
            CHECK(sa.preset == "Loud" && sa.colour == "Warm");
            CHECK(sb.preset == "Gentle" && sb.colour == "Warm");
            // the host's reset: every parameter to its default, then activated - the kept preset's values again
            int reset = 0;
            for (int32 k = 0; k < a.controller->getParameterCount(); ++k) {
                ParameterInfo info{};
                a.controller->getParameterInfo(k, info);
                if (a.controller->getParamNormalized(info.id) == info.defaultNormalizedValue) continue;
                a.controller->setParamNormalized(info.id, info.defaultNormalizedValue);
                ++reset;
            }
            a.start();
            const State r = a.state();
            std::printf("-- the host had %d parameters to set back to their defaults: %s with %s, %s\n", reset,
                        r.preset.c_str(), r.colour.c_str(), r.values == sa.values ? "Loud's values" : "OTHER values");
            CHECK(reset == 0 && r.preset == "Loud" && r.values == sa.values); // the kept values are the defaults
            a.close();
            b.close();
        }
        // the same host, which also hands its reset to the processing with the first block (client, 2026-10-30: "the
        // leveller starts at -12 and does not come back" - the window showed the kept preset, the sound ran the
        // defaults): the processing runs exactly the kept preset's values, bit for bit against the program's deck
        {
            Instance a;
            CHECK(a.open(module, &host));
            const State sa = a.state();
            ParameterChanges resetChanges(ap::kParamCount + 8);
            for (int32 k = 0; k < a.controller->getParameterCount(); ++k) {
                ParameterInfo info{};
                a.controller->getParameterInfo(k, info);
                if (a.controller->getParamNormalized(info.id) == info.defaultNormalizedValue) continue;
                a.controller->setParamNormalized(info.id, info.defaultNormalizedValue);
                int32 qi = 0, pi = 0;
                if (IParamValueQueue* q = resetChanges.addParameterData(info.id, qi))
                    q->addPoint(0, info.defaultNormalizedValue, pi);
            }
            a.start();
            const int n = static_cast<int>(kRate * 4);
            ap::DeckProcessor ref;
            ref.prepare(kRate);
            configure(ref, sa);
            ref.startFadeIn();
            std::vector<float> pl(static_cast<size_t>(n)), pr(static_cast<size_t>(n)), rl(inL.begin(), inL.begin() + n),
                rr(inR.begin(), inR.begin() + n);
            for (int pos = 0; pos < n; pos += 512) {
                const int len = std::min(512, n - pos);
                a.run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)], &pl[static_cast<size_t>(pos)],
                      &pr[static_cast<size_t>(pos)], len, pos == 0 ? &resetChanges : nullptr);
            }
            ref.process(rl.data(), rr.data(), n);
            const int diff = differences(pl, rl) + differences(pr, rr);
            std::printf("-- the host's reset also handed to the processing: %d samples differ from the kept preset\n",
                        diff);
            CHECK(diff == 0);
            a.close();
        }
        // look-ahead, oversampling and mono (the plug-in's Setup window) kept the same way - as those parameters'
        // defaults too, so the host's reset leaves them
        {
            std::ofstream f(ini);
            f << "[Plugin]\nLoudness1=Very Loud\nColour1=Bright\nLookAhead1=3\nOversampling1=8\nMono1=1\n";
        }
        {
            Instance a;
            CHECK(a.open(module, &host));
            const State sa = a.state();
            ParameterInfo mono{};
            for (int32 k = 0; k < a.controller->getParameterCount(); ++k) {
                ParameterInfo info{};
                a.controller->getParameterInfo(k, info);
                if (info.id == ap::plugin::kMonoId) mono = info;
            }
            std::printf("-- kept: %s with %s, look-ahead %.1f ms, oversampling %.0f, mono %.0f (default %.0f)\n",
                        sa.preset.c_str(), sa.colour.c_str(), sa.look,
                        a.controller->getParamNormalized(ap::plugin::kOversamplingId) * 2,
                        a.controller->getParamNormalized(ap::plugin::kMonoId), mono.defaultNormalizedValue);
            CHECK(sa.preset == "Very Loud" && sa.colour == "Bright" && sa.look == 3.0);
            CHECK(a.controller->getParamNormalized(ap::plugin::kOversamplingId) == 1.0);
            CHECK(a.controller->getParamNormalized(ap::plugin::kMonoId) == 1.0 && mono.defaultNormalizedValue == 1.0);
            CHECK(a.processor->getLatencySamples() == static_cast<uint32>(std::lround(3.0 * kRate / 1000.0)));
            a.close();
        }
        SetEnvironmentVariableW(L"DJAP_NO_UPDATE_CHECK", nullptr);
        scratchIni();
        std::filesystem::remove(ini, ec);
    }

    // 4g. linked plug-ins (client, 2026-10-30: "keep all audio settings of deck A and deck B the same, deck A leading"):
    // both start with the first one's kept choices, and a choice in either window sets both - every value with it; not
    // linked, each keeps its own
    {
        const std::filesystem::path ini = std::filesystem::temp_directory_path() / "djap_plugin_test_link.ini";
        std::error_code ec;
        SetEnvironmentVariableW(L"DJAP_PLUGIN_INI", ini.wstring().c_str());
        SetEnvironmentVariableW(L"DJAP_NO_UPDATE_CHECK", L"1");
        auto pick = [](Instance& i, int listId, const wchar_t* name) {
            HWND parent = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
            IPtr<IPlugView> view = owned(i.controller->createView(ViewType::kEditor));
            bool ok = false;
            if (parent && view && view->attached(parent, kPlatformTypeHWND) == kResultOk) {
                HWND w = FindWindowExW(parent, nullptr, nullptr, nullptr);
                HWND list = w ? GetDlgItem(w, listId) : nullptr;
                const LRESULT k = list ? SendMessageW(list, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1),
                                                      reinterpret_cast<LPARAM>(name))
                                       : CB_ERR;
                if (k != CB_ERR) {
                    SendMessageW(list, CB_SETCURSEL, static_cast<WPARAM>(k), 0);
                    SendMessageW(w, WM_COMMAND, MAKEWPARAM(listId, CBN_SELENDOK), reinterpret_cast<LPARAM>(list));
                    ok = true;
                }
                view->removed();
            }
            if (parent) DestroyWindow(parent);
            return ok;
        };
        for (const bool link : {true, false}) {
            {
                std::ofstream f(ini);
                f << "[Plugin]\nLink=" << (link ? 1 : 0) << "\nLoudness1=Loud\nColour1=Warm\nLoudness2=Gentle\nMono1=1\n";
            }
            Instance a, b;
            CHECK(a.open(module, &host) && b.open(module, &host));
            const State b0 = b.state();
            CHECK(pick(a, 1, L"Groningen")); // Very Loud with Bass+
            const State b1 = b.state();
            CHECK(pick(b, 1, L"Arnhem")); // FM Station with Bright
            const State a2 = a.state(), b2 = b.state();
            std::printf("-- %s: deck 2 started on %s with %s (mono %.0f); deck 1 chose Groningen: deck 2 %s; deck 2 chose "
                        "Arnhem: deck 1 %s\n",
                        link ? "linked" : "not linked", b0.preset.c_str(), b0.colour.c_str(),
                        b.controller->getParamNormalized(ap::plugin::kMonoId), b1.preset.c_str(), a2.colour.c_str());
            if (link) {
                CHECK(b0.preset == "Loud" && b0.colour == "Warm" && b.controller->getParamNormalized(ap::plugin::kMonoId) == 1.0);
                CHECK(b1.preset == "Very Loud" && b2.colour == "Bright" && a2.colour == "Bright");
                CHECK(a2.values == b2.values);
            } else {
                CHECK(b0.preset == "Gentle" && b0.colour == "Neutral");
                CHECK(b1.preset == "Gentle" && a2.colour == "Bass+" && b2.colour == "Bright" && b2.preset == "FM Station");
            }
            a.close();
            b.close();
        }
        SetEnvironmentVariableW(L"DJAP_NO_UPDATE_CHECK", nullptr);
        scratchIni();
        std::filesystem::remove(ini, ec);
    }

    // 5. an input the host marks silent may hold anything: it is processed as silence
    {
        Instance a;
        CHECK(a.open(module, &host));
        a.start();
        const int n = 4800;
        std::vector<float> junk(n, 1e30f), ol(n), orr(n);
        junk[7] = std::numeric_limits<float>::quiet_NaN();
        for (int pos = 0; pos < n; pos += kMaxBlock) { // the host's blocks are at most kMaxBlock
            a.data.inputs[0].silenceFlags = 3;
            a.run(&junk[static_cast<size_t>(pos)], &junk[static_cast<size_t>(pos)], &ol[static_cast<size_t>(pos)],
                  &orr[static_cast<size_t>(pos)], std::min(kMaxBlock, n - pos), nullptr);
        }
        a.data.inputs[0].silenceFlags = 0;
        int loud = 0;
        for (int i = 0; i < n; ++i) loud += !(ol[static_cast<size_t>(i)] == 0.0f && orr[static_cast<size_t>(i)] == 0.0f);
        std::printf("-- an input marked silent (holding junk): %d of %d output samples not silent\n", loud, n);
        CHECK(loud == 0);
        a.close();
    }

    // 6. several plug-ins at once (one per deck in the DJ program, next to the program itself, which runs once): four
    // instances of the one loaded module, each with a target of its own, processed on four threads at the same time -
    // each bit-exact with its own deck, none hears another (no shared state between instances)
    {
        constexpr int kInstances = 4;
        const double targets[kInstances] = {-18.0, -14.0, -11.0, -8.0};
        Instance inst[kInstances];
        State st[kInstances];
        for (int i = 0; i < kInstances; ++i) {
            CHECK(inst[i].open(module, &host));
            st[i] = inst[i].state();
            st[i].values[ap::pTarget] = targets[i];
            inst[i].start();
        }
        const int n = static_cast<int>(kRate * 4);
        std::vector<float> outL[kInstances], outR[kInstances], refL[kInstances], refR[kInstances];
        std::vector<std::thread> threads;
        for (int i = 0; i < kInstances; ++i) {
            outL[i].assign(static_cast<size_t>(n), 0.0f);
            outR[i].assign(static_cast<size_t>(n), 0.0f);
            refL[i].assign(inL.begin(), inL.begin() + n);
            refR[i].assign(inR.begin(), inR.begin() + n);
            threads.emplace_back([&, i] {
                ap::DeckProcessor ref;
                ref.prepare(kRate);
                configure(ref, st[i]);
                ref.startFadeIn();
                for (int pos = 0, b = 0; pos < n;) {
                    const int len = std::min(blocks[(b++ + i) % 5], n - pos); // block sizes differ per instance
                    ParameterChanges changes(1);
                    IParameterChanges* withChange = nullptr;
                    if (pos == 0) { // the instance's own target, as the host's automation at the start
                        int32 qi = 0, pi = 0;
                        IParamValueQueue* q = changes.addParameterData(ap::plugin::paramId(ap::pTarget), qi);
                        q->addPoint(0, static_cast<double>(ap::paramPositionOf(ap::pTarget, targets[i])) /
                                           ap::paramPositions(ap::pTarget), pi);
                        withChange = &changes;
                    }
                    inst[i].run(&inL[static_cast<size_t>(pos)], &inR[static_cast<size_t>(pos)],
                                &outL[i][static_cast<size_t>(pos)], &outR[i][static_cast<size_t>(pos)], len, withChange);
                    ref.process(&refL[i][static_cast<size_t>(pos)], &refR[i][static_cast<size_t>(pos)], len);
                    pos += len;
                }
            });
        }
        for (std::thread& t : threads) t.join();
        int diff = 0, alike = 0;
        for (int i = 0; i < kInstances; ++i) {
            diff += differences(outL[i], refL[i]) + differences(outR[i], refR[i]);
            if (i > 0) alike += differences(outL[i], outL[0]) == 0; // a target of its own is heard
        }
        std::printf("-- %d plug-ins at once on %d threads, targets -18 / -14 / -11 / -8 LUFS: %d samples differ from "
                    "their own decks, %d outputs equal to another's\n", kInstances, kInstances, diff, alike);
        CHECK(diff == 0);
        CHECK(alike == 0);
        for (Instance& x : inst) x.close();
    }
    // 9. (--frames) the host's own windows around the plug-in windows open side by side in the middle of the host's
    // main window, every time (client, 2026-12-12: "it opens outside the main screen where VDJ runs - let it always
    // open in the middle of the screen where VDJ runs", then "both decks side by side in the middle of the VDJ
    // application window"; 2026-10-30: "both come back at the same place - deck 2's"): two frames opened, moved,
    // closed, opened again
    if (hostFrames) {
        const std::filesystem::path ini = std::filesystem::temp_directory_path() / "djap_plugin_test_frames.ini";
        std::error_code ec;
        std::filesystem::remove(ini, ec);
        SetEnvironmentVariableW(L"DJAP_PLUGIN_INI", ini.wstring().c_str());
        SetEnvironmentVariableW(L"DJAP_NO_UPDATE_CHECK", L"1");
        auto pump = [](DWORD ms) {
            const ULONGLONG end = GetTickCount64() + ms;
            MSG m;
            while (GetTickCount64() < end) {
                while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&m);
                    DispatchMessageW(&m);
                }
                Sleep(10);
            }
        };
        struct Shown {
            HWND frame = nullptr;
            IPtr<IPlugView> view;
        };
        // the host's main window (the DJ program's), and its small windows around the plug-in's - owned by the main
        // window, or (`ofMain` false) by none: then the plug-in looks for the main window among the process's windows
        HWND mainWnd = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"host", WS_POPUP | WS_CAPTION, 40, 40, 900, 700,
                                       nullptr, nullptr, nullptr, nullptr);
        ShowWindow(mainWnd, SW_SHOWNOACTIVATE);
        // hostCaption: a caption colour the host gives its frame itself (DWM), before the view comes
        auto show = [mainWnd](Instance& i, int x, int y, bool ofMain = true, COLORREF hostCaption = CLR_INVALID) {
            Shown s;
            s.frame = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"frame", WS_POPUP | WS_CAPTION, x,
                                      y, 200, 150, ofMain ? mainWnd : nullptr, nullptr, nullptr, nullptr);
            if (s.frame && hostCaption != CLR_INVALID)
                DwmSetWindowAttribute(s.frame, 35 /* DWMWA_CAPTION_COLOR */, &hostCaption, sizeof hostCaption);
            s.view = owned(i.controller->createView(ViewType::kEditor));
            if (s.frame && s.view) s.view->attached(s.frame, kPlatformTypeHWND);
            ShowWindow(s.frame, SW_SHOWNOACTIVATE);
            return s;
        };
        auto hide = [](Shown& s) {
            if (s.view) s.view->removed();
            s.view = nullptr;
            if (s.frame) DestroyWindow(s.frame);
        };
        auto at = [](HWND w) {
            RECT r{};
            GetWindowRect(w, &r);
            return r;
        };
        // where a frame of that size belongs: seat `seat` of `seats` in a row centred on the main window (which stands
        // near the top left of its screen, not in its middle), inside the work area of its monitor
        auto middle = [mainWnd](HWND frame, LONG seat = 0, LONG seats = 1) {
            MONITORINFO mi{};
            mi.cbSize = sizeof mi;
            GetMonitorInfoW(MonitorFromWindow(mainWnd, MONITOR_DEFAULTTONEAREST), &mi);
            RECT m{}, area{}, f{};
            GetWindowRect(mainWnd, &m);
            IntersectRect(&area, &m, &mi.rcWork);
            GetWindowRect(frame, &f);
            const LONG cx = f.right - f.left, cy = f.bottom - f.top, width = seats * cx;
            const LONG left = std::max(mi.rcWork.left, std::min((area.left + area.right - width) / 2, mi.rcWork.right - width));
            const LONG y = std::max(mi.rcWork.top, std::min((area.top + area.bottom - cy) / 2, mi.rcWork.bottom - cy));
            const LONG x = left + seat * cx;
            return RECT{x, y, x + cx, y + cy};
        };
        auto same = [](const RECT& p, const RECT& q) {
            return p.left == q.left && p.top == q.top && p.right == q.right && p.bottom == q.bottom;
        };
        auto print = [](const char* what, const RECT& r) {
            std::printf("-- %s: %ld,%ld .. %ld,%ld\n", what, r.left, r.top, r.right, r.bottom);
        };
        // The colour of a window's title bar, 3/5 across it, as the window draws itself with its frame (PrintWindow,
        // PW_RENDERFULLCONTENT: what DWM composes - whatever lies over it on the screen; Windows does not tell a
        // caption colour back), in the window's own DPI awareness so that its places match its picture. The deck
        // colours (client, 2026-12-12: "deck 1 a blue and deck 2 a red background, the same as the VDJ decks", "all
        // windows of a deck"): theme::kDeckCaption.
        const COLORREF kBlue = RGB(21, 108, 137), kRed = RGB(172, 47, 55);
        auto caption = [&pump](HWND w, const char* what) {
            pump(300);
            const DPI_AWARENESS_CONTEXT old = SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(w));
            RECT wr{};
            GetWindowRect(w, &wr);
            TITLEBARINFO t{};
            t.cbSize = sizeof t;
            const bool bar = GetTitleBarInfo(w, &t) && t.rcTitleBar.right > t.rcTitleBar.left;
            HDC sdc = GetDC(nullptr), mdc = CreateCompatibleDC(sdc);
            HBITMAP b = CreateCompatibleBitmap(sdc, wr.right - wr.left, wr.bottom - wr.top);
            HGDIOBJ ob = SelectObject(mdc, b);
            // a read that fails is CLR_INVALID - never a colour (a check that it is not blue would pass it)
            const bool drawn = b && bar && PrintWindow(w, mdc, PW_RENDERFULLCONTENT);
            const COLORREF c =
                drawn ? GetPixel(mdc, t.rcTitleBar.left - wr.left + (t.rcTitleBar.right - t.rcTitleBar.left) * 3 / 5,
                                 (t.rcTitleBar.top + t.rcTitleBar.bottom) / 2 - wr.top)
                      : CLR_INVALID;
            SelectObject(mdc, ob);
            DeleteObject(b);
            DeleteDC(mdc);
            ReleaseDC(nullptr, sdc);
            SetThreadDpiAwarenessContext(old);
            if (c == CLR_INVALID) std::printf("-- %s: title bar not read\n", what);
            else
                std::printf("-- %s: title bar %u,%u,%u\n", what, static_cast<unsigned>(c & 0xFF),
                            static_cast<unsigned>(c >> 8 & 0xFF), static_cast<unsigned>(c >> 16 & 0xFF));
            return c;
        };
        auto sameColour = [](COLORREF p, COLORREF q) {
            if (p == CLR_INVALID || q == CLR_INVALID) return false;
            for (const int shift : {0, 8, 16})
                if (std::abs(static_cast<int>(p >> shift & 0xFF) - static_cast<int>(q >> shift & 0xFF)) > 12) return false;
            return true;
        };
        { // the main window's place, and the row's middle
            const RECT m = at(mainWnd);
            print("the host's main window", m);
        }
        COLORREF windowsOwn = CLR_INVALID; // a frame's caption as Windows draws it: no view was ever in it
        {
            HWND plain = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"frame", WS_POPUP | WS_CAPTION,
                                         60, 60, 200, 150, mainWnd, nullptr, nullptr, nullptr);
            ShowWindow(plain, SW_SHOWNOACTIVATE);
            windowsOwn = caption(plain, "a frame without a view");
            DestroyWindow(plain);
            CHECK(windowsOwn != CLR_INVALID);
        }
        for (int round = 0; round < 2; ++round) { // the second time after both were moved: the middle again
            Instance a, b;
            CHECK(a.open(module, &host) && b.open(module, &host)); // two decks loaded: a row of two
            Shown fa = show(a, 100, 100);
            pump(300);
            const RECT ra = at(fa.frame);
            print(round ? "instance 1 opened again" : "instance 1", ra);
            CHECK(same(ra, middle(fa.frame, 0, 2))); // left of the main window's middle
            Shown fb = show(b, 140, 140);
            pump(300);
            const RECT rb = at(fb.frame);
            print(round ? "instance 2 opened again" : "instance 2", rb);
            CHECK(same(rb, middle(fb.frame, 1, 2))); // right of it
            CHECK(rb.left == ra.right && rb.top == ra.top); // beside deck 1, on its right
            // the host's frames in the decks' colours: deck 1 blue, deck 2 red
            CHECK(sameColour(caption(fa.frame, "instance 1's frame"), kBlue));
            CHECK(sameColour(caption(fb.frame, "instance 2's frame"), kRed));
            SetWindowPos(fa.frame, nullptr, 200, 210, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowPos(fb.frame, nullptr, 420, 430, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            pump(900);
            if (round == 0) { // the view leaves its frame: the host's frame gets Windows' own colours back
                fa.view->removed();
                fa.view = nullptr;
                const COLORREF c = caption(fa.frame, "instance 1's frame without the view");
                CHECK(sameColour(c, windowsOwn));
            }
            hide(fa);
            hide(fb);
            a.close();
            b.close();
        }
        {
            // a third plug-in (deck 3 has no colour) leaves the host's frame as the host made it - here green -,
            // while it is in it and after it left (client, 2026-12-12: "deck 1 blue, deck 2 red"; final review: a
            // third one must not wipe a caption colour the host set itself)
            const COLORREF kGreen = RGB(40, 160, 60);
            Instance a, b, c;
            CHECK(a.open(module, &host) && b.open(module, &host) && c.open(module, &host));
            Shown fa = show(a, 100, 100), fb = show(b, 140, 140), fc = show(c, 180, 180, true, kGreen);
            pump(300);
            CHECK(sameColour(caption(fc.frame, "instance 3's frame (the host's green)"), kGreen));
            fc.view->removed();
            fc.view = nullptr;
            CHECK(sameColour(caption(fc.frame, "instance 3's frame without the view"), kGreen));
            hide(fa);
            hide(fb);
            hide(fc);
            a.close();
            b.close();
            c.close();
        }
        std::string text;
        {
            std::ifstream f(ini);
            std::stringstream t;
            t << f.rdbuf();
            text = t.str();
        }
        CHECK(text.find("PluginWindow1=") == std::string::npos); // no place kept for the host's windows
        {
            // a frame the host gives no owner: the main window is found among the process's windows (the front-most
            // on the taskbar that does not keep itself on top - placement_test checks the rule); one deck loaded:
            // alone in the main window's middle
            Instance a;
            CHECK(a.open(module, &host));
            Shown fa = show(a, 60, 60, false);
            pump(300);
            print("instance 1 in a frame without an owner", at(fa.frame));
            CHECK(same(at(fa.frame), middle(fa.frame)));
            hide(fa);
            a.close();
        }
        {
            Instance a, b;
            CHECK(a.open(module, &host) && b.open(module, &host));
            Shown fa = show(a, 100, 100), fb = show(b, 140, 140);
            pump(300);
            // each instance's spectrum, analysis, Sound, loudness and EQ window: the first four name its deck
            // (client, 2026-10-30), and every one has its deck's colour (client, 2026-12-12: "all windows of a deck")
            auto openAll = [&pump](HWND frame) {
                HWND view = FindWindowExW(frame, nullptr, nullptr, nullptr);
                HWND meter = view ? GetDlgItem(view, 20) : nullptr, graphs = view ? GetDlgItem(view, 6) : nullptr;
                if (meter) SendMessageW(view, WM_COMMAND, MAKEWPARAM(20, 19), reinterpret_cast<LPARAM>(meter));
                if (graphs) SendMessageW(view, WM_COMMAND, MAKEWPARAM(6, BN_CLICKED), reinterpret_cast<LPARAM>(graphs));
                // the loudness and the EQ window: since 0.1.371 the Edit... button opens the Sound window (class
                // APSoundWindow), whose two Edit... buttons (30, 31) open them
                struct Find {
                    std::vector<HWND> before;
                    HWND found = nullptr;
                } f;
                auto sounds = [](HWND w, LPARAM l) -> BOOL {
                    wchar_t c[64] = {};
                    GetClassNameW(w, c, 64);
                    Find& x = *reinterpret_cast<Find*>(l);
                    if (std::wcscmp(c, L"APSoundWindow") == 0 &&
                        std::find(x.before.begin(), x.before.end(), w) == x.before.end())
                        x.found = w;
                    return TRUE;
                };
                EnumThreadWindows(GetCurrentThreadId(), sounds, reinterpret_cast<LPARAM>(&f));
                if (f.found) f.before.push_back(f.found), f.found = nullptr; // another instance's
                if (HWND button = view ? GetDlgItem(view, 4) : nullptr)
                    SendMessageW(view, WM_COMMAND, MAKEWPARAM(4, BN_CLICKED), reinterpret_cast<LPARAM>(button));
                pump(300);
                EnumThreadWindows(GetCurrentThreadId(), sounds, reinterpret_cast<LPARAM>(&f));
                for (const int edit : {30, 31})
                    if (HWND button = f.found ? GetDlgItem(f.found, edit) : nullptr)
                        SendMessageW(f.found, WM_COMMAND, MAKEWPARAM(edit, BN_CLICKED), reinterpret_cast<LPARAM>(button));
                pump(300);
                return f.found;
            };
            HWND soundA = openAll(fa.frame), soundB = openAll(fb.frame);
            CHECK(soundA != nullptr && soundB != nullptr && soundA != soundB);
            std::vector<std::pair<HWND, std::wstring>> titles;
            EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM l) -> BOOL {
                wchar_t t[256] = {};
                GetWindowTextW(w, t, 256);
                reinterpret_cast<std::vector<std::pair<HWND, std::wstring>>*>(l)->emplace_back(w, t);
                return TRUE;
            }, reinterpret_cast<LPARAM>(&titles));
            static const wchar_t* const kNamed[] = {L"Spectrum: DJAP Deck ", L"Analysis: DJAP Deck ",
                                                    L"Settings Loudness: DJAP Deck ", L"Settings EQ: DJAP Deck "};
            int found[2] = {};
            for (const auto& [w, t] : titles) {
                if (t.find(L"DJAP Deck") != std::wstring::npos) std::printf("-- title: %ls\n", t.c_str());
                for (const wchar_t* named : kNamed)
                    for (int d = 0; d < 2; ++d)
                        if (t == named + std::to_wstring(d + 1)) {
                            ++found[d];
                            std::string what; // (ASCII titles)
                            for (const wchar_t ch : t) what += static_cast<char>(ch);
                            CHECK(sameColour(caption(w, what.c_str()), d == 0 ? kBlue : kRed));
                        }
            }
            CHECK(found[0] == 4 && found[1] == 4);
            if (soundA) CHECK(sameColour(caption(soundA, "Sound window of instance 1"), kBlue));
            if (soundB) CHECK(sameColour(caption(soundB, "Sound window of instance 2"), kRed));
            hide(fa);
            hide(fb);
            a.close();
            b.close();
        }
        DestroyWindow(mainWnd);
        SetEnvironmentVariableW(L"DJAP_NO_UPDATE_CHECK", nullptr);
        scratchIni();
        std::filesystem::remove(ini, ec);
    }

    {
        std::error_code ec;
        std::filesystem::remove_all(g_scratchIni.parent_path(), ec);
    }
    return test::finish("plugin_test");
}
