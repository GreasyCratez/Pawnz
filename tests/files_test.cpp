// files_test.cpp - the player's own impulse responses through the finished library: browse, load, hear, save, reopen, move the
// drive, lose the file. Runs on Linux (tools/files_test.py).   files_test <pawnz.so> <drive folder>
#include "../src/pz_params.h"
#include "mpc_vst2_abi.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <thread>
#include <vector>
using namespace pz;
static int fails = 0;
static void check(bool ok, const char* what, const std::string& got = "") { std::printf("  %s  %s%s%s\n", ok ? "ok  " : "FAIL", what, got.empty() ? "" : ": ", got.c_str()); fails += !ok; }
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : op == audioMasterGetSampleRate ? 44100 : op == audioMasterGetBlockSize ? 128 : 0; }
struct Plug
{
    AEffect* e;
    explicit Plug(const char* so) { auto f = (AEffect * (*)(audioMasterCallback)) dlsym(dlopen(so, RTLD_NOW), "VSTPluginMain"); e = f(host); d(effOpen); d(effSetSampleRate, 0, 0, nullptr, 44100); d(effSetBlockSize, 0, 128); d(effMainsChanged, 0, 1); set(knoise, 1); set(ksignal, 1); set(kreal, 0); wait(); rest(); }
    void rest() { std::this_thread::sleep_for(std::chrono::milliseconds(2100)); wait(); }      // key flips in the first two seconds come from a load, not a finger
    ~Plug() { d(effMainsChanged, 0, 0); d(effClose); }
    VstIntPtr d(VstInt32 op, VstInt32 i = 0, VstIntPtr v = 0, void* p = nullptr, float o = 0) { return e->dispatcher(e, op, i, v, p, o); }
    void set(int p, float plain) { e->setParameter(e, p, descriptor(p).toNormalised(plain)); }
    std::string text(int p) { char b[256] = {}; d(effGetParamDisplay, p, 0, b); return b; }
    std::vector<float> play(int n = 44100, bool click = false)
    {
        std::vector<float> l(n), r(n), a(n), b(n);
        for (int i = 0; i < n; ++i) l[i] = r[i] = click ? (i == 4096 ? 0.5f : 0) : 0.2f * std::sin(i * 0.05f) + 0.1f * std::sin(i * 0.31f);
        for (int i = 0; i + 128 <= n; i += 128) { float *in[2] = { &l[i], &r[i] }, *out[2] = { &a[i], &b[i] }; e->processReplacing(e, in, out, 128); }
        return a;
    }
    void wait() { for (int i = 0; i < 4; ++i) { play(1280); std::this_thread::sleep_for(std::chrono::milliseconds(60)); } }
    void press(int p) { e->setParameter(e, p, 1.0f - e->getParameter(e, p)); wait(); }
    int line(const std::string& s) { for (int i = 0; i < kLines; ++i) if (text(kd_l1 + i).find(s) != std::string::npos) return i; return -1; }
    bool open(const std::string& s) { const int i = line(s); if (i < 0) return false; press(kkl1 + i); return true; }
    void show(const char* t) { std::printf("  [%s] path \"%s\" say \"%s\":", t, text(kd_path).c_str(), text(kd_say).c_str()); for (int i = 0; i < kLines; ++i) std::printf(" | %s", text(kd_l1 + i).c_str()); std::printf("\n"); }
};
// the level of the last bit of music
static double rms(const std::vector<float>& v) { double e = 0; for (size_t i = v.size() / 2; i < v.size(); ++i) e += v[i] * v[i]; return std::sqrt(e / (v.size() / 2)); }
int main(int, char** v)
{
    std::vector<uint8_t> saved;
    {
        Plug p(v[1]);
        p.show("start");
        check(p.open("Pawnz IRs"), "the Pawnz IRs folder is offered"); p.show("folder");
        check(p.line("notes") < 0, "only WAVs and folders are listed");
        p.press(kkgad); check(p.text(kd_say) == "Pick a WAV file first", "load with nothing picked", p.text(kd_say));
        check(p.open("Broken"), "a broken file"); p.press(kkgad); check(p.text(kd_say) == "Cannot read that file", "is refused", p.text(kd_say));
        const auto before = p.play();
        check(p.open("Echo"), "a WAV can be picked"); p.press(kkgad);
        check(p.text(kgadget) == "Your Gadget", "it goes on the shelf", p.text(kgadget)); check(p.text(kd_gad).find("Echo") != std::string::npos, "with its name", p.text(kd_gad));
        const auto after = p.play(); double diff = 0; for (size_t i = 0; i < after.size(); ++i) diff = std::max(diff, (double)std::fabs(after[i] - before[i]));
        check(diff > 0.02 && rms(after) > 0.01, "and is heard", std::to_string(diff));
        check(p.open("Deep"), "a folder opens"); p.show("sub");
        check(p.open("Hall 96k"), "24 bit, 96 kHz, stereo"); p.press(kkroom); check(p.text(kroom) == "Your Room", "as a room", p.text(kroom)); p.set(krmamt, 60); p.wait();
        p.press(kkback); check(p.line("Echo") >= 0, "back to the folder above"); check(p.open("Float"), "a 32 bit float WAV"); p.press(kkcov); check(p.text(kcover) == "Your Cover", "as a cover", p.text(kcover));
        for (int i = 0; i < 4 && p.line("Many") < 0; ++i) p.press(kkdown);
        check(p.open("Many"), "a long folder, a page further on"); const std::string a = p.text(kd_l1); p.press(kkdown); const std::string b = p.text(kd_l1); p.press(kkup); check(a != b && p.text(kd_l1) == a, "page down and up", a + " / " + b);
        check(rms(p.play()) > 0.005, "all three together still sound");
        void* c = nullptr; const VstIntPtr n = p.d(effGetChunk, 0, 0, &c); saved.assign((uint8_t*)c, (uint8_t*)c + n);
    }
    auto reopen = [&](const char* what, bool there) {
        Plug p(v[1]); p.d(effSetChunk, 0, (VstIntPtr)saved.size(), saved.data()); p.wait(); p.rest();
        std::printf("  %s: \"%s\" \"%s\" \"%s\"\n", what, p.text(kd_gad).c_str(), p.text(kd_cov).c_str(), p.text(kd_room).c_str());
        check((p.text(kd_gad).find("Missing") == std::string::npos) == there, there ? "the files are found again" : "a missing file is named");
        check(p.text(kgadget) == "Your Gadget" && p.text(kroom) == "Your Room", "the project keeps its choices"); check(rms(p.play()) > 0.005, "and it plays");
        if (there) { p.press(kkclear); check(p.text(kd_gad) == "Nothing loaded yet", "clear", p.text(kd_gad)); check(rms(p.play()) > 0.005, "sound goes on without them"); }
    };
    reopen("a saved project", true);
    const std::string dir = std::string(v[2]) + "/Pawnz IRs", off = dir + " away";
    std::rename(dir.c_str(), off.c_str()); reopen("with the folder gone", false); std::rename(off.c_str(), dir.c_str());
    {   // the Banks folder in the plugin's own folder, on the Bank knobs
        auto turn = [](Plug& p, int k, int n) { p.set(k, (float)n); p.wait(); p.wait(); };
        std::vector<uint8_t> kept;
        {
            Plug p(v[1]);
            check(p.text(kbank_gadget) == "None", "a Bank knob starts at None", p.text(kbank_gadget));
            const auto before = p.play();
            turn(p, kbank_gadget, 1); check(p.text(kbank_gadget) == "Alpha" && p.text(kgadget) == "Your Gadget" && p.text(kd_gad).find("Alpha") != std::string::npos, "Bank Gadget 1 loads the first file", p.text(kbank_gadget) + " / " + p.text(kd_gad));
            const auto after = p.play(); double diff = 0; for (size_t i = 0; i < after.size(); ++i) diff = std::max(diff, (double)std::fabs(after[i] - before[i]));
            check(diff > 0.02 && rms(after) > 0.01, "and is heard", std::to_string(diff));
            turn(p, kbank_cover, 2); check(p.text(kbank_cover) == "Beta" && p.text(kcover) == "Your Cover" && p.text(kd_cov).find("Beta") != std::string::npos, "Bank Cover reads a folder inside", p.text(kd_cov));
            turn(p, kbank_room, 4); check(p.text(kbank_room) == "Own" && p.text(kroom) == "Your Room" && p.text(kd_room).find("Own") != std::string::npos, "Bank Room: a Banks folder straight in the plugin's folder", p.text(kd_room));
            turn(p, kbank_gadget, 70); check(p.text(kbank_gadget) == "--" && p.text(kd_gad).find("Alpha") != std::string::npos, "past the last file nothing changes", p.text(kd_gad));
            turn(p, kbank_gadget, 3); check(p.text(kd_say) == "Cannot read that file" && p.text(kd_gad).find("Alpha") != std::string::npos, "a broken file changes nothing", p.text(kd_say));
            turn(p, kbank_gadget, 2);
            void* c = nullptr; const VstIntPtr n = p.d(effGetChunk, 0, 0, &c); kept.assign((uint8_t*)c, (uint8_t*)c + n);
            check(p.open("Pawnz IRs") && p.open("Echo"), "the file page still works"); p.press(kkgad);
            check(p.text(kbank_gadget) == "None" && p.text(kd_gad).find("Echo") != std::string::npos, "a file from elsewhere puts the knob at None", p.text(kbank_gadget));
            p.press(kkclear); check(p.text(kbank_cover) == "None" && p.text(kbank_room) == "None", "Clear puts the knobs at None", p.text(kbank_cover) + " / " + p.text(kbank_room));
        }
        const std::string first = std::string(v[2]) + "/VST2 Plugins/GreasyCratez - VST - Pawnz/Content/Banks/Alpha.wav";
        for (int gone = 0; gone < 2; ++gone)
        {
            if (gone) std::rename(first.c_str(), (first + ".away").c_str());
            Plug q(v[1]); q.d(effSetChunk, 0, (VstIntPtr)kept.size(), kept.data()); q.wait(); q.rest();
            check(q.text(kbank_gadget) == "Beta" && q.text(kbank_cover) == "Beta" && q.text(kbank_room) == "Own" && q.text(kd_gad).find("Beta") != std::string::npos,
                  gone ? "also after an earlier file was removed" : "a project brings files and knobs back", q.text(kbank_gadget) + " / " + q.text(kbank_cover) + " / " + q.text(kbank_room));
            if (gone) std::rename((first + ".away").c_str(), first.c_str());
        }
    }
    std::printf("FILES: %s\n", fails ? "FAILED" : "all pass"); std::fflush(stdout);
    return fails ? 1 : 0;
}
