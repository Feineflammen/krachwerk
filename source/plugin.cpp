#include "tuner.h"
#include <atomic>
#include <cstdlib>
#include <new>
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstmidilearn.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace kw;
namespace {
constexpr TUID cid = INLINE_UID(0xE42A02F1, 0x20EC490F, 0x8ACE386D, 0x84E94870);
bool eq(const char *x, const char *y) { return x && y && !std::memcmp(x, y, 16); }
template <size_t N> void utf(Steinberg::char16 (&d)[N], const char *s) {
    size_t i = 0;
    while (i + 1 < N && s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
constexpr int total = Count + 8;
constexpr int initialScenes[8] = {2, 15, 1, 16, 13, 17, 18, 8};
struct ExtraState {
    Patch scenes[8];
    // 0 is unassigned. Store target+1 for omni CC.
    uint32 cc[128]{};
    Impulse impulse{};
    ExtraState() {
        for (int i = 0; i < 8; i++)
            scenes[i] = preset(initialScenes[i]);
    }
};
struct Save {
    uint32 magic = 0x3357524b, count = Count;
    Patch p = init();
    ExtraState more{};
    bool headerOk() const {
        return (magic == 0x3157524b && count == 36) || (magic == 0x3257524b && count == 55) ||
               (magic == 0x3357524b && count == Count);
    }
    template <class Read> bool load(Read read) {
        if (!read(this, 8) || !headerOk() || !read(p.data(), count * sizeof(double)))
            return false;
        if (count == Count && !read(&more, sizeof more))
            return false;
        auto valid = [](const Patch &patch) {
            for (double v : patch)
                if (!std::isfinite(v) || v < 0 || v > 1)
                    return false;
            return true;
        };
        if (!valid(p) || !more.impulse.valid())
            return false;
        for (auto &q : more.scenes)
            if (!valid(q))
                return false;
        for (auto v : more.cc)
            if (v > total)
                return false;
        return true;
    }
};
static_assert(sizeof(Save) == 8 + sizeof(Patch) + sizeof(ExtraState));
struct SceneCell {
    std::atomic<double> data[Count]{};
    std::atomic<unsigned> version{0};
    void store(const Patch &p) {
        ++version;
        for (int i = 0; i < Count; i++)
            data[i] = norm(i, p[i]);
        ++version;
    }
    bool read(Patch &p) const {
        unsigned before = version.load();
        if (before & 1)
            return false;
        for (int i = 0; i < Count; i++)
            p[i] = data[i].load();
        return version == before;
    }
};
#define LIFETIME                                                                                             \
    std::atomic<uint32> refs{1};                                                                             \
    uint32 PLUGIN_API addRef() override { return ++refs; }                                                   \
    uint32 PLUGIN_API release() override {                                                                   \
        auto n = --refs;                                                                                     \
        if (!n)                                                                                              \
            delete this;                                                                                     \
        return n;                                                                                            \
    }
struct Plugin final : IComponent,
                      IAudioProcessor,
                      IEditController,
                      IProcessContextRequirements,
                      IMidiMapping,
                      IMidiLearn {
    LIFETIME
    tresult PLUGIN_API queryInterface(const TUID id, void **out) override {
        if (!out)
            return kInvalidArgument;
        if (eq(id, FUnknown_iid) || eq(id, IPluginBase_iid) || eq(id, IComponent_iid))
            *out = static_cast<IComponent *>(this);
        else if (eq(id, IAudioProcessor_iid))
            *out = static_cast<IAudioProcessor *>(this);
        else if (eq(id, IEditController_iid))
            *out = static_cast<IEditController *>(this);
        else if (eq(id, IMidiMapping_iid))
            *out = static_cast<IMidiMapping *>(this);
        else if (eq(id, IMidiLearn_iid))
            *out = static_cast<IMidiLearn *>(this);
        else if (eq(id, IProcessContextRequirements_iid))
            *out = static_cast<IProcessContextRequirements *>(this);
        else {
            *out = nullptr;
            return kNoInterface;
        }
        addRef();
        return kResultOk;
    }
    SceneCell scenes[8];
    std::atomic<int> selected{-1};
    std::atomic<int> cc[128]{};
    std::atomic<double> trigger[8]{};
    int learn = -1;
    unsigned learnRevision = 0;
    Impulse ir;
    IRBanks banks;
    void dirty() {
        IComponentHandler2 *h = nullptr;
        if (handler && handler->queryInterface(IComponentHandler2_iid, (void **)&h) == kResultOk && h) {
            h->setDirty(true);
            h->release();
        }
    }
    void map(int target, int number) {
        if (target < 0 || target >= total || number >= 128)
            return;
        for (auto &c : cc)
            if (c == target + 1)
                c = 0;
        if (number >= 0)
            cc[number] = target + 1;
        learn = -1;
        learnRevision++;
        dirty();
        if (handler)
            handler->restartComponent(kMidiCCAssignmentChanged);
    }
    tresult PLUGIN_API getMidiControllerAssignment(int32 bus, int16 channel, CtrlNumber number,
                                                   ParamID &id) override {
        if (bus || channel < 0 || channel >= 16 || number < 0 || number >= 128)
            return kResultFalse;
        int target = cc[number].load() - 1;
        if (target < 0)
            return kResultFalse;
        id = target;
        return kResultOk;
    }
    tresult PLUGIN_API onLiveMIDIControllerInput(int32 bus, int16 channel, CtrlNumber number) override {
        if (bus || channel < 0 || channel >= 16 || number < 0 || number >= 128 || learn < 0)
            return kResultFalse;
        map(learn, number);
        return kResultTrue;
    }
    void recall(int number, bool ui) {
        Patch p;
        if (number < 0 || number > 7 || !scenes[number].read(p))
            return;
        if (ui)
            apply(p);
        else
            for (int i = 0; i < Count; i++)
                if (i != Mode)
                    values[i] = p[i];
        selected = number;
    }
    void fire(int j, double value) {
        double v = value >= .5 ? 1 : 0;
        double was = trigger[j].exchange(v);
        if (v > was)
            recall(j, false);
    }
    void pack(Save &s) {
        s.p = snapshot();
        s.more.impulse = ir;
        for (int j = 0; j < 8; j++)
            scenes[j].read(s.more.scenes[j]);
        for (int i = 0; i < 128; i++)
            s.more.cc[i] = cc[i];
    }
    void unpack(const Save &s, bool fromUi) {
        if (fromUi)
            apply(s.p);
        else
            for (int i = 0; i < Count; i++)
                values[i] = norm(i, s.p[i]);
        for (int j = 0; j < 8; j++) {
            scenes[j].store(s.more.scenes[j]);
            trigger[j] = 0;
        }
        for (int i = 0; i < 128; i++)
            cc[i] = s.more.cc[i];
        selected = -1;
        learn = -1;
        learnRevision++;
        ir = s.more.impulse;
        banks.publish(ir, sr);
        if (handler)
            handler->restartComponent(kMidiCCAssignmentChanged);
        if (fromUi)
            dirty();
    }
    Engine dsp;
    std::atomic<double> values[Count];
    std::atomic<float> peaks[10]{};
    Tuner tuner;
    IComponentHandler *handler = nullptr;
    int channels = 2;
    bool ready = false, initialized = false;
    double sr = 44100;
    static_assert(std::atomic<double>::is_always_lock_free);
    Plugin() {
        for (int j = 0; j < 8; j++)
            scenes[j].store(preset(initialScenes[j]));
        for (int i = 0; i < Count; i++)
            values[i] = specs[i].init;
    }
    ~Plugin() {
        if (handler)
            handler->release();
    }
    Patch snapshot() const {
        Patch p;
        for (int i = 0; i < Count; i++)
            p[i] = values[i].load(std::memory_order_relaxed);
        return p;
    }
    void edit(int i, double v) {
        v = norm(i, v);
        values[i] = v;
        if (handler)
            handler->performEdit(i, v);
    }
    void begin(int i) {
        if (handler)
            handler->beginEdit(i);
    }
    void end(int i) {
        if (handler)
            handler->endEdit(i);
    }
    void change(int i, double v) {
        begin(i);
        edit(i, v);
        end(i);
    }
    void apply(const Patch &p) {
        for (int i = 0; i < Count; i++)
            if (i != Mode && values[i] != p[i])
                change(i, p[i]);
    }
    tresult PLUGIN_API initialize(FUnknown *) override {
        if (initialized)
            return kResultFalse;
        initialized = true;
        return kResultOk;
    }
    tresult PLUGIN_API terminate() override {
        initialized = false;
        ready = false;
        return setComponentHandler(nullptr);
    }
    tresult PLUGIN_API getControllerClassId(TUID) override { return kResultFalse; }
    tresult PLUGIN_API setIoMode(IoMode) override { return kResultOk; }
    int32 PLUGIN_API getBusCount(MediaType t, BusDirection d) override {
        return t == kAudio || (t == kEvent && d == kInput) ? 1 : 0;
    }
    tresult PLUGIN_API getBusInfo(MediaType t, BusDirection dir, int32 ix, BusInfo &b) override {
        if (t == kEvent && dir == kInput && ix == 0) {
            b = {};
            b.mediaType = t;
            b.direction = dir;
            b.channelCount = 16;
            b.busType = kMain;
            b.flags = BusInfo::kDefaultActive;
            utf(b.name, "MIDI CC");
            return kResultOk;
        }
        if (t != kAudio || ix != 0)
            return kInvalidArgument;
        b = {};
        b.mediaType = t;
        b.direction = dir;
        b.channelCount = channels;
        utf(b.name, dir == kInput ? "Eingang" : "Ausgang");
        b.busType = kMain;
        b.flags = BusInfo::kDefaultActive;
        return kResultOk;
    }
    tresult PLUGIN_API getRoutingInfo(RoutingInfo &, RoutingInfo &) override { return kNotImplemented; }
    tresult PLUGIN_API activateBus(MediaType t, BusDirection dir, int32 ix, TBool) override {
        return getBusCount(t, dir) && !ix ? kResultOk : kResultFalse;
    }
    tresult PLUGIN_API setActive(TBool on) override {
        ready = false;
        if (on) {
            try {
                dsp.setup(sr, snapshot());
                tuner.setup(sr);
                banks.publish(ir, sr);
                ready = true;
            } catch (...) {
                return kOutOfMemory;
            }
        }
        return kResultOk;
    }
    tresult PLUGIN_API setState(IBStream *stream) override {
        Save s;
        if (!stream || !s.load([&](void *p, int32 n) {
                int32 got = 0;
                return stream->read(p, n, &got) == kResultOk && got == n;
            }))
            return kResultFalse;
        unpack(s, false);
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream *stream) override {
        Save s;
        pack(s);
        int32 n = 0;
        return stream && stream->write(&s, sizeof s, &n) == kResultOk && n == sizeof s ? kResultOk
                                                                                       : kResultFalse;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement *in, int32 ni, SpeakerArrangement *out,
                                          int32 no) override {
        if (ni != 1 || no != 1 || !in || !out || *in != *out ||
            (*in != SpeakerArr::kMono && *in != SpeakerArr::kStereo))
            return kResultFalse;
        channels = *in == SpeakerArr::kMono ? 1 : 2;
        return kResultOk;
    }
    tresult PLUGIN_API getBusArrangement(BusDirection, int32 ix, SpeakerArrangement &a) override {
        if (ix)
            return kInvalidArgument;
        a = channels == 1 ? SpeakerArr::kMono : SpeakerArr::kStereo;
        return kResultOk;
    }
    tresult PLUGIN_API canProcessSampleSize(int32 s) override {
        return (s == kSample32 || s == kSample64) ? kResultOk : kResultFalse;
    }
    uint32 PLUGIN_API getLatencySamples() override { return 0; }
    uint32 PLUGIN_API getTailSamples() override { return uint32(sr * 120); }
    uint32 PLUGIN_API getProcessContextRequirements() override { return kNeedTempo; }
    tresult PLUGIN_API setupProcessing(ProcessSetup &s) override {
        if (!(s.sampleRate >= 1000 && s.sampleRate <= 1536000) ||
            canProcessSampleSize(s.symbolicSampleSize) != kResultOk)
            return kResultFalse;
        sr = s.sampleRate;
        return kResultOk;
    }
    tresult PLUGIN_API setProcessing(TBool) override { return kResultOk; }
    struct Cursor {
        IParamValueQueue *q;
        int id, index, n, at;
        double value;
        void next() {
            if (index == n || q->getPoint(index++, at, value) != kResultOk)
                at = 0x7fffffff;
        }
    };
    template <class T> void run(ProcessData &d, T **in, T **out, int ni, int no) {
        Cursor events[total];
        dsp.impulse = banks.begin();
        int used = 0;
        auto changes = d.inputParameterChanges;
        dsp.goal = snapshot();
        if (changes)
            for (int j = 0; j < changes->getParameterCount() && used < total; j++) {
                auto q = changes->getParameterData(j);
                if (!q || q->getParameterId() >= total || q->getPointCount() <= 0)
                    continue;
                Cursor &e = events[used++];
                e = {q, int(q->getParameterId()), 0, q->getPointCount(), 0, 0};
                e.next();
            }
        auto ctx = d.processContext;
        if (ctx && (ctx->state & ProcessContext::kTempoValid) && ctx->tempo >= 10 && ctx->tempo <= 999)
            dsp.tempo = ctx->tempo;
        std::fill_n(dsp.meter, 10, 0.);
        bool listen = tuner.listening.load(std::memory_order_relaxed),
             quiet = listen && tuner.mute.load(std::memory_order_relaxed);
        bool render = ready && no > 0 && out && out[0] && d.numSamples > 0;
        uint64 silence = no > 1 ? 3 : 1;
        for (int i = 0; i < (render ? d.numSamples : 1); i++) {
            for (int a = 0; a < used; a++) {
                Cursor &e = events[a];
                while (e.at != 0x7fffffff && (!render || e.at <= i)) {
                    if (e.id >= Count) {
                        fire(e.id - Count, e.value);
                        dsp.goal = snapshot();
                        e.next();
                        continue;
                    }
                    double v = norm(e.id, e.value);
                    dsp.goal[e.id] = v;
                    values[e.id].store(v, std::memory_order_relaxed);
                    e.next();
                }
            }
            if (!render)
                break;
            double l = in && ni >= 1 && in[0] && !(d.inputs[0].silenceFlags & 1) ? in[0][i] : 0;
            double r = ni == 1 ? l : in && ni > 1 && in[1] && !(d.inputs[0].silenceFlags & 2) ? in[1][i] : 0;
            if (listen)
                tuner.feed(.5 * (l + r));
            // Decouple the dry detector from all feedback networks while tuning silently.
            if (quiet) {
                l = 0;
                r = 0;
            }
            dsp.tick(l, r);
            if (quiet || tuner.out != 1)
                tuner.fade(l, r, quiet);
            if (no == 1)
                l = (l + r) * .5;
            out[0][i] = T(l);
            if (l != 0)
                silence &= ~uint64(1);
            if (no > 1 && out[1]) {
                out[1][i] = T(r);
                if (r != 0)
                    silence &= ~uint64(2);
            }
        }
        banks.end();
        dsp.impulse = nullptr;
        if (render) {
            d.outputs[0].silenceFlags = silence;
            for (int j = 0; j < 10; j++) {
                float pk = float(dsp.meter[j] * (j >= 8 ? tuner.out : 1));
                if (pk > peaks[j].load(std::memory_order_relaxed))
                    peaks[j].store(pk, std::memory_order_relaxed);
            }
        }
    }
    tresult PLUGIN_API process(ProcessData &d) override {
        AudioBusBuffers *a = d.numInputs ? d.inputs : nullptr, *b = d.numOutputs ? d.outputs : nullptr;
        int i = a ? a->numChannels : 0, o = b ? b->numChannels : 0;
        if (d.symbolicSampleSize == kSample64)
            run<double>(d, a ? a->channelBuffers64 : nullptr, b ? b->channelBuffers64 : nullptr, i, o);
        else
            run<float>(d, a ? a->channelBuffers32 : nullptr, b ? b->channelBuffers32 : nullptr, i, o);
        return kResultOk;
    }
    tresult PLUGIN_API setComponentState(IBStream *stream) override { return setState(stream); }
    int32 PLUGIN_API getParameterCount() override { return total; }
    tresult PLUGIN_API getParameterInfo(int32 i, ParameterInfo &a) override {
        if (i >= Count && i < total) {
            a = {};
            a.id = i;
            char label[32];
            std::snprintf(label, 32, "Szene %d", i - Count + 1);
            utf(a.title, label);
            utf(a.shortTitle, label);
            a.stepCount = 1;
            a.flags = ParameterInfo::kCanAutomate;
            return kResultOk;
        }
        if (i < 0 || i >= Count)
            return kInvalidArgument;
        auto s = specs[i];
        a = {};
        a.id = i;
        utf(a.title, s.name);
        utf(a.shortTitle, s.name);
        utf(a.units, s.unit);
        a.stepCount = s.steps;
        a.defaultNormalizedValue = s.init;
        a.unitId = 0;
        a.flags = i == Mode ? 0 : ParameterInfo::kCanAutomate;
        if (i == Bypass)
            a.flags |= ParameterInfo::kIsBypass;
        if (s.steps > 1)
            a.flags |= ParameterInfo::kIsList;
        return kResultOk;
    }
    tresult PLUGIN_API getParamStringByValue(ParamID i, ParamValue v, String128 s) override {
        if (i >= total || !s)
            return kInvalidArgument;
        char buf[64];
        if (i >= Count)
            std::strcpy(buf, v >= .5 ? "1" : "0");
        else
            format(i, v, buf);
        int k = 0;
        while (buf[k]) {
            s[k] = buf[k];
            ++k;
        }
        s[k] = 0;
        return kResultOk;
    }
    tresult PLUGIN_API getParamValueByString(ParamID i, Steinberg::Vst::TChar *str, ParamValue &v) override {
        if (i >= Count && i < total && str) {
            v = (*str == u'1');
            return kResultOk;
        }
        if (i >= Count || !str)
            return kInvalidArgument;
        char b[128] = {};
        for (int k = 0; str[k] && k < 127; k++)
            b[k] = str[k] == ',' ? '.' : char(str[k]);
        if (specs[i].steps || i == Gate) {
            int n = std::max(1, specs[i].steps);
            for (int j = 0; j <= n; j++) {
                char t[64];
                format(i, double(j) / n, t);
                if (!strcmp(b, t)) {
                    v = double(j) / n;
                    return kResultOk;
                }
            }
        }
        char *end = nullptr;
        double x = std::strtod(b, &end);
        if (end == b || !std::isfinite(x))
            return kResultFalse;
        v = normalized(i, x);
        return kResultOk;
    }
    ParamValue PLUGIN_API normalizedParamToPlain(ParamID i, ParamValue v) override {
        return i < Count ? plain(i, norm(i, v)) : (i < total && v >= .5);
    }
    ParamValue PLUGIN_API plainParamToNormalized(ParamID i, ParamValue v) override {
        return i < Count ? normalized(i, v) : (i < total && v >= .5);
    }
    ParamValue PLUGIN_API getParamNormalized(ParamID i) override {
        return i < Count ? values[i].load() : (i < total ? trigger[i - Count].load() : 0);
    }
    tresult PLUGIN_API setParamNormalized(ParamID i, ParamValue v) override {
        if (i >= Count && i < total) {
            fire(i - Count, v);
            return kResultOk;
        }
        if (i >= Count)
            return kInvalidArgument;
        values[i] = norm(i, v);
        return kResultOk;
    }
    tresult PLUGIN_API setComponentHandler(IComponentHandler *h) override {
        if (h)
            h->addRef();
        if (handler)
            handler->release();
        handler = h;
        return kResultOk;
    }
    IPlugView *PLUGIN_API createView(FIDString name) override;
};
struct Factory final : IPluginFactory2 {
    LIFETIME
    tresult PLUGIN_API queryInterface(const TUID id, void **out) override {
        if (!out)
            return kInvalidArgument;
        *out = nullptr;
        if (eq(id, FUnknown_iid) || eq(id, IPluginFactory_iid) || eq(id, IPluginFactory2_iid)) {
            *out = static_cast<IPluginFactory2 *>(this);
            addRef();
            return kResultOk;
        }
        return kNoInterface;
    }
    tresult PLUGIN_API getFactoryInfo(PFactoryInfo *p) override {
        if (!p)
            return kInvalidArgument;
        *p = PFactoryInfo("Krachwerk", "", "", 0);
        return kResultOk;
    }
    int32 PLUGIN_API countClasses() override { return 1; }
    tresult PLUGIN_API getClassInfo(int32 i, PClassInfo *p) override {
        if (i || !p)
            return kInvalidArgument;
        *p = PClassInfo(cid, PClassInfo::kManyInstances, kVstAudioEffectClass, "Krachwerk");
        return kResultOk;
    }
    tresult PLUGIN_API getClassInfo2(int32 i, PClassInfo2 *p) override {
        if (i || !p)
            return kInvalidArgument;
        *p = PClassInfo2(cid, PClassInfo::kManyInstances, kVstAudioEffectClass, "Krachwerk", 0, "Fx|Guitar",
                         "Krachwerk", "0.3.0", kVstVersionString);
        return kResultOk;
    }
    tresult PLUGIN_API createInstance(FIDString c, FIDString id, void **out) override {
        if (!out)
            return kInvalidArgument;
        *out = nullptr;
        if (!eq(c, cid))
            return kNoInterface;
        auto p = new (std::nothrow) Plugin;
        if (!p)
            return kOutOfMemory;
        auto r = p->queryInterface(id, out);
        p->release();
        return r;
    }
};
} // namespace
extern "C" SMTG_EXPORT_SYMBOL IPluginFactory *PLUGIN_API GetPluginFactory() {
    return new (std::nothrow) Factory;
}
#ifdef _WIN32
#include "editor.h"
extern "C" __declspec(dllexport) bool InitDll() { return true; }
extern "C" __declspec(dllexport) bool ExitDll() { return true; }
#else
IPlugView *Plugin::createView(FIDString) { return nullptr; }
extern "C" SMTG_EXPORT_SYMBOL bool ModuleEntry(void *) { return true; }
extern "C" SMTG_EXPORT_SYMBOL bool ModuleExit() { return true; }
#endif
