// Minimal integration host. Pass the actual plug-in binary as the first argument.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
using namespace Steinberg;
using namespace Steinberg::Vst;
struct Mem : IBStream {
    unsigned char data[65536]{};
    int n = 0, pos = 0;
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void **) override { return kNoInterface; }
    tresult PLUGIN_API read(void *b, int32 size, int32 *r) override {
        if (size > n - pos)
            return kResultFalse;
        std::memcpy(b, data + pos, size);
        pos += size;
        if (r)
            *r = size;
        return kResultOk;
    }
    tresult PLUGIN_API write(void *b, int32 size, int32 *r) override {
        assert(size > 0 && size <= 65536);
        n = size;
        std::memcpy(data, b, n);
        if (r)
            *r = size;
        return kResultOk;
    }
    tresult PLUGIN_API seek(int64, int32, int64 *) override { return kNotImplemented; }
    tresult PLUGIN_API tell(int64 *) override { return kNotImplemented; }
};
int main(int argc, char **argv) {
    assert(argc == 2);
#ifdef _WIN32
    auto lib = LoadLibraryA(argv[1]);
    assert(lib);
    auto sym = [&](const char *n) { return GetProcAddress(lib, n); };
    assert(((bool (*)())sym("InitDll"))());
#else
    auto lib = dlopen(argv[1], RTLD_NOW);
    assert(lib);
    auto sym = [&](const char *n) { return dlsym(lib, n); };
    assert(((bool (*)(void *))sym("ModuleEntry"))(lib));
#endif
    auto factory = ((IPluginFactory * (PLUGIN_API *)()) sym("GetPluginFactory"))();
    assert(factory);
    PClassInfo ci;
    assert(factory->getClassInfo(0, &ci) == kResultOk);
    IComponent *c = nullptr;
    assert(factory->createInstance(ci.cid, IComponent_iid, (void **)&c) == kResultOk);
    assert(c->initialize(nullptr) == kResultOk);
    IAudioProcessor *a = nullptr;
    assert(c->queryInterface(IAudioProcessor_iid, (void **)&a) == kResultOk);
    IEditController *ctrl = nullptr;
    assert(c->queryInterface(IEditController_iid, (void **)&ctrl) == kResultOk);
    Mem stream;
    assert(ctrl->getParameterCount() == 81);
    ctrl->setParamNormalized(2, .6123);
    assert(c->getState(&stream) == kResultOk);
    ctrl->setParamNormalized(2, .002);
    assert(c->setState(&stream) == kResultOk);
    assert(ctrl->getParamNormalized(2) == .6123);
    stream.pos = 0;
    stream.data[0] ^= 1;
    assert(c->setState(&stream) != kResultOk);
    assert(ctrl->getParamNormalized(2) == .6123);
    stream.data[0] ^= 1;
    stream.data[3] = '2';
    stream.data[4] = 55;
    stream.n = 448;
    stream.pos = 0;
    ctrl->setParamNormalized(55, 1);
    assert(c->setState(&stream) == kResultOk);
    assert(ctrl->getParamNormalized(55) == 0);
    puts("KRW2 import and neutral extensions OK");
    // A real KRW1 stream has an eight-byte header and the first 36 doubles.
    stream.pos = 0;
    stream.n = 8 + 36 * 8;
    stream.data[3] = '1';
    stream.data[4] = 36;
    ctrl->setParamNormalized(48, 1);
    ctrl->setParamNormalized(2, .2);
    assert(c->setState(&stream) == kResultOk);
    assert(ctrl->getParamNormalized(48) == 0 && ctrl->getParamNormalized(2) == .6123);
    stream.pos = 0;
    stream.n--;
    assert(c->setState(&stream) != kResultOk);
    puts("KRW1 import, defaults and truncated state rejection OK");
    puts("Factory, interfaces, state roundtrip and invalid state rejection OK");
    ProcessSetup setup{kRealtime, kSample32, 128, 48000};
    assert(a->setupProcessing(setup) == kResultOk);
    assert(c->setActive(true) == kResultOk);
    a->setProcessing(true);
    float l[128], r[128];
    float *ptrs[] = {l, r};
    AudioBusBuffers in, out;
    in.channelBuffers32 = out.channelBuffers32 = ptrs;
    in.numChannels = out.numChannels = 2;
    ProcessData d;
    d.inputs = &in;
    d.outputs = &out;
    d.numInputs = d.numOutputs = 1;
    d.numSamples = 128;
    d.symbolicSampleSize = kSample32;
    double sum = 0;
    for (int k = 0; k < 200; k++) {
        for (int j = 0; j < 128; j++)
            l[j] = r[j] = (k + j == 0) ? .5f : 0;
        assert(a->process(d) == kResultOk);
        for (int j = 0; j < 128; j++) {
            assert(std::isfinite(l[j]));
            if (k > 10)
                sum += std::abs(l[j]);
        }
    }
    assert(sum > .001);
    puts("In-place stereo processing and tail OK");
#ifdef _WIN32
    auto v = ctrl->createView("editor");
    assert(v);
    HWND h = CreateWindowExW(0, L"STATIC", L"Krachwerk Test", WS_OVERLAPPEDWINDOW, 0, 0, 1100, 720, nullptr,
                             nullptr, GetModuleHandleW(nullptr), nullptr);
    assert(h);
    ShowWindow(h, SW_SHOW);
    assert(v->attached(h, "HWND") == kResultOk);
    HWND child = GetWindow(h, GW_CHILD);
    assert(child);
    UpdateWindow(child);
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(550, 35));
    SendMessageW(child, WM_LBUTTONUP, 0, MAKELPARAM(550, 35));
    UpdateWindow(child);
    assert(ctrl->getParamNormalized(35) == 1);
    auto click = [&](int x, int y) {
        LPARAM pt = MAKELPARAM(x * 1003 / 1254, y * 658 / 822);
        SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, pt);
        SendMessageW(child, WM_LBUTTONUP, 0, pt);
        UpdateWindow(child);
    };
    click(890, 790);
    click(602, 234);
    assert(ctrl->getParamNormalized(23) > 0);
    click(797, 34);
    click(598, 431);
    assert(ctrl->getParamNormalized(64) > .2);
    v->removed();
    v->release();
    DestroyWindow(h);
    puts("Editor attached and switched to Rack OK");
#endif
    a->setProcessing(false);
    c->setActive(false);
    ctrl->release();
    a->release();
    c->terminate();
    c->release();
    factory->release();
#ifdef _WIN32
    ((bool (*)())sym("ExitDll"))();
    FreeLibrary(lib);
#else
    ((bool (*)())sym("ModuleExit"))();
    dlclose(lib);
#endif
}
