// Pawnz.cpp - Pawnz: a pawn shop shelf of gadgets to play a track through, for standalone MPCs.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// The sound is in src/pz_engine.h (signal flow at its top), the impulse responses in src/pz_ir.h and Content/pawnz.irs
// (made by tools/irs.py), the parameter list in src/pz_params.h (tools/panel.py), the programs in src/pz_bank.h.
//
// Threads: audio plays and never calls the host (but for the short report after a preset pick, gc_preset_report.h).
// The worker reads files, makes the convolution kernels, runs the file browser and keeps the displays moving, at most 25
// times a second and only what changed. prepare() gives it up to a second and a half to have the first impulses ready.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "pz_engine.h"
#include "pz_bank.h"
#include "gc_banks.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <thread>
#if defined(__linux__)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

using namespace pz;

namespace {
int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
constexpr int kFileKeys = kkclear - kkl1 + 1;
}

class Pawnz : public mpc::Plugin
{
public:
    Pawnz() : mpc::Plugin(makeInfo()), engine_(new Engine())
    {
        for (int i = 0; i < Count; ++i)
        {
            mpc::Param p = descriptor(i);
            if ((i >= kLive0 && i < kbank_gadget) || (i >= kkl1 && i <= kkclear)) p.automatable = false;
            addParam(p);
        }
        for (const Program& pr : bank())
        {
            std::vector<float> v((size_t)Count);
            for (int i = 0; i < Count; ++i) v[(size_t)i] = param(i).def;
            for (const Setting& s : pr.set) v[(size_t)s.p] = s.v;
            addProgram(pr.name, v);
        }
        for (int i = 0; i < Count; ++i) { plain_[i] = param(i).def; last_[i] = -1.0f; }     // -1: every value is new to the first block
        for (int i = 0; i < kFileKeys; ++i) keyLast_[i] = getNormalised(kkl1 + i);
        dir_ = mpc::detail::computePluginFolder();
        quietUntil_.store(nowMs() + 2000);
        for (int b = 0; b < kBands; ++b) yourBands_[b] = 1.0f;
        text_[0] = param(kgadget).choices[0];
    }
    ~Pawnz() override { stopWorker(); }

    void startWorker()
    {
#if !defined(__wasm__)
        if (!worker_.joinable()) worker_ = std::thread([this] { workerLoop(); });
#endif
    }
    void stopWorker()
    {
        { std::lock_guard<std::mutex> lk(mutex_); stop_ = true; }
        wake_.notify_all();
        if (worker_.joinable()) worker_.join();
    }

    // The host's own thread, while nothing is being processed.
    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        const float fs = sampleRate > 1000.0 && sampleRate <= 200000.0 ? (float)sampleRate : 44100.0f;
        std::unique_lock<std::mutex> lk(mutex_);
        if (fs != rate_)
        {
            rate_ = fs; ready_ = false;
            engine_->prepare(fs);
            for (int i = 0; i < Count; ++i) last_[i] = -1.0f;
#if defined(__wasm__)
            build();
#else
            wake_.notify_all();
            wake_.wait_for(lk, std::chrono::milliseconds(1500), [this] { return ready_ || stop_ || !worker_.joinable(); });
#endif
        }
        resetPending_.store(true, std::memory_order_release);
    }
    void reset() override
    {
        resetPending_.store(true, std::memory_order_release);
        resync_.store(true, std::memory_order_release);
    }

    // a program pick leaves the file browser, the displays and the player's files alone
    void beforePick() { picking_.store(true, std::memory_order_release); for (int i = 0; i < Count; ++i) kept_[i] = getNormalised(i); }
    void afterPick()
    {
        for (int i = kpower; i < Count; ++i) if (i < kBent0 || i >= kLive0) setNormalised(i, kept_[i]);
        picking_.store(false, std::memory_order_release);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const bool again = resetPending_.exchange(false, std::memory_order_acq_rel);
        if (again) engine_->restart();
        bool moved = again;
        for (int i = 0; i < kLive0; ++i)
        {
            const float nv = getNormalised(i);
            if (nv == last_[i]) continue;
            last_[i] = nv; plain_[i] = param(i).toPlain(nv); moved = true;
        }
        if (moved) engine_->set(plain_);
        const mpc::Transport& t = ctx.transport;
        const double bpm = t.tempoValid && t.bpm > 1.0 ? t.bpm : 120.0;
        const float* l = ctx.inputs[0];
        const float* r = ctx.numInputs > 1 ? ctx.inputs[1] : l;
        engine_->process(l, r, ctx.outputs[0], ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0], ctx.numFrames, bpm, t.playing && t.ppqValid, t.ppqPos);
    }

    bool formatValue(int i, float v, std::string& out) override
    {
        char b[48];
        auto say = [&](const char* f, double x) { std::snprintf(b, sizeof b, f, x); out = b; return true; };
        const mpc::Param& p = param(i);
        if (const int t = textOf(i); t >= 0) { std::lock_guard<std::mutex> lk(txt_); out = text_[t]; return true; }
        if (i >= kbank_gadget) { out = shelf_.text((int)std::lround(v)); return true; }
        if (i >= kLive0 || (i >= kkl1 && i <= kkclear)) { out.clear(); return true; }
        switch (i)
        {
            case ksignal: case knoise:
            {   // As Sold says what that is
                const int n = (int)std::lround(v), g = std::clamp((int)std::lround(get(kgadget)), 0, kGadgets - 1);
                if (n > 0) return false;
                out = param(i).choices[(size_t)(i == ksignal ? kShop[g].signal : kShop[g].noise)] + " *";
                return true;
            }
            case koutput: case klow: case khigh: case kvolume: return say("%+.1f dB", v);
            case kreal: return v < 0.5f ? (out = "New", true) : say("%.0f %%", v);
            case kntone: case kcvtone: case krmtone: return std::fabs(v) < 0.5f ? (out = "Flat", true) : v < 0 ? say("Dark %.0f", -v) : say("Bright %.0f", v);
            case ktuning: return std::fabs(v) < 0.5f ? (out = "On Station", true) : say("%+.0f", v);
            case klowcut: return v < 0.5f ? (out = "Off", true) : say("%.0f Hz", 20.0 * std::pow(100.0, v * 0.01));
            case khighcut: { if (v > 99.5f) { out = "Off"; return true; } const double f = 20000.0 * std::pow(0.03, 1.0 - v * 0.01); return f < 1000 ? say("%.0f Hz", f) : say("%.1f kHz", f * 0.001); }
            case krate: return v > 99.5f ? (out = "Off", true) : say("%.1f kHz", 1.1 * std::pow(44.0, v * 0.01));
            case kbits: return v > 15.95f ? (out = "Off", true) : say("%.1f bit", v);
            case kdist: { const double d = 5.0 * std::pow(60.0, v * 0.01); return v < 0.5f ? (out = "Close", true) : d < 100 ? say("%.0f cm", d) : say("%.1f m", d * 0.01); }
            case klows: return v < 0.5f ? (out = "Off", true) : say("Under %.0f Hz", 40.0 * std::pow(8.0, v * 0.01));
            case kpre: return say("%.0f ms", v);
            default: break;
        }
        const std::string unit = unitOf[i];
        if (unit == "%" && v < 0.5f && p.min == 0.0f && i != kmix && i != kwidth && i != krmwidth) { out = "Off"; return true; }
        if (!unit.empty()) { std::snprintf(b, sizeof b, "%.*f %s", p.kind == mpc::Param::Kind::Float ? p.decimals : 0, (double)v, unit.c_str()); out = b; return true; }
        return false;
    }

    // ----- state: the player's three files (parameters are saved by the framework)
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        std::string u[3];
        { std::lock_guard<std::mutex> lk(txt_); for (int t = 0; t < 3; ++t) u[t] = user_[t]; }
        const uint32_t head[4] = { kMagic, (uint32_t)u[0].size(), (uint32_t)u[1].size(), (uint32_t)u[2].size() };
        out.resize(16);
        std::memcpy(out.data(), head, 16);
        for (const std::string& q : u) out.insert(out.end(), q.begin(), q.end());
    }
    void loadExtraState(const uint8_t* data, size_t size) override
    {
        quietUntil_.store(nowMs() + 2000);
        uint32_t h[4] = {};
        if (size >= 16) std::memcpy(h, data, 16);
        if (h[0] == kMagic && h[1] <= 4096 && h[2] <= 4096 && h[3] <= 4096 && size >= 16 + (size_t)h[1] + h[2] + h[3])
        {
            std::lock_guard<std::mutex> lk(txt_);
            const char* q = (const char*)data + 16;
            for (int t = 0; t < 3; ++t) { user_[t].assign(q, h[1 + t]); q += h[1 + t]; ++serial_[t]; }
        }
        restored_.store(true, std::memory_order_release);
        wake_.notify_all();
    }

private:
    static constexpr uint32_t kMagic = 0x315A4E50;   // "PNZ1"
    enum Text { tNow, tPath, tLine0, tGad = tLine0 + kLines, tCov, tRoom, tSay, kTexts };

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Pawnz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('P', 'w', 'n', 'z');         // == "uid" in plugin.json
        i.version = 1010;                                    // 0.1.1 = X*10000 + Y*1000 + Z*10
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.wantsMidi = false;
        i.tailSamples = 88200;
        return i;
    }
    static int textOf(int p)
    {
        if (p == kd_now) return tNow;
        if (p == kd_path) return tPath;
        if (p >= kd_l1 && p < kd_l1 + kLines) return tLine0 + p - kd_l1;
        if (p >= kd_gad && p <= kd_say) return tGad + p - kd_gad;
        return -1;
    }
    static int paramOf(int t) { return t == tNow ? kd_now : t == tPath ? kd_path : t < tGad ? kd_l1 + t - tLine0 : kd_gad + t - tGad; }

    // ================================================ the worker ===================================================
    void workerLoop()
    {
#if defined(__linux__)
        setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10);
#endif
        std::unique_lock<std::mutex> lk(mutex_);
        while (!stop_)
        {
            if (rate_ <= 0.0f || ready_) wake_.wait_for(lk, std::chrono::milliseconds(40), [this] { return stop_ || (rate_ > 0.0f && !ready_); });
            if (stop_) break;
            build();                                         // (gives the lock back while it works)
            lk.unlock();
            if (!picking_.load(std::memory_order_acquire)) { keysTick(); screenTick(); }
            lk.lock();
        }
    }
    // Under mutex_: makes what is wanted and not there yet. A change of sample rate meanwhile throws the result away.
    void build()
    {
        Engine& e = *engine_;
        e.gadgetMail.clean(); e.yourMail.clean(); e.placeMail.clean(); e.roomMail.clean();
        const float fs = rate_;
        if (fs <= 0.0f) return;
        auto away = [&](auto&& work) { mutex_.unlock(); auto r = work(); mutex_.lock(); return r; };
        if (!bankTried_) { bankTried_ = true; bankOk_ = away([&] { return bank_.load(dir_ + "/Content/pawnz.irs"); }); if (!bankOk_) say(tSay, "Content folder is missing"); if (fs != rate_) return; }
        if (built_ != fs)
        {
            Gadgets* g = away([&] { Gadgets* q = new Gadgets; for (int i = 0; i < kGadgets; ++i) q->k[i] = makeGadget(bank_.ir[0][(size_t)i].ok() ? bank_.ir[0][(size_t)i] : flat(), fs); return q; });
            if (fs != rate_ || stop_) { delete g; return; }
            e.gadgetMail.post(g); built_ = fs; havePlace_.serial = haveSpace_.serial = haveYour_ = ~0u;
        }
        uint32_t serial[3]; std::string path[3];
        { std::lock_guard<std::mutex> t(txt_); for (int i = 0; i < 3; ++i) { serial[i] = serial_[i]; path[i] = user_[i]; } }
        for (int i = 0; i < 3; ++i) if (readSerial_[i] != serial[i]) { readSerial_[i] = serial[i]; away([&] { readUser(i, path[i]); return 0; }); if (fs != rate_ || stop_) return; }
        if (haveYour_ != serial[0])
        {
            Kernel* k = away([&] { return makeGadget(yours_[0].ok() ? yours_[0] : flat(), fs); });
            if (fs != rate_) { delete k; return; }
            e.yourMail.post(k); haveYour_ = serial[0]; havePlace_.serial = ~0u;
        }
        Place p; p.cover = pick(kcover); p.mic = pick(kmic); p.amount = get(kcvamt); p.size = get(kcvsize); p.tone = get(kcvtone); p.dist = get(kdist); p.angle = get(kangle); p.serial = serial[1];
        if (!(p == havePlace_))
        {
            Kernel* k = away([&] { return makePlace(bank_, yours_[1], yourBands_, p, fs); });
            if (fs != rate_) { delete k; return; }
            e.placeMail.post(k); havePlace_ = p;
        }
        Space s; s.room = pick(kroom); s.size = get(krmsize); s.decay = get(kdecay); s.tone = get(krmtone); s.serial = serial[2];
        if (!(s == haveSpace_))
        {
            Kernel* k = away([&] { return makeRoom(bank_, yours_[2], s, fs); });
            if (fs != rate_) { delete k; return; }
            e.roomMail.post(k); haveSpace_ = s;
        }
        if (!ready_) { ready_ = true; wake_.notify_all(); }
    }
    int pick(int p) const { return (int)std::lround(get(p)); }
    static const Ir& flat() { static const Ir f = [] { Ir q; q.c[0].assign(1, 1.0f); return q; }(); return f; }

    void readUser(int t, const std::string& path)
    {
        static const float ms[3] = { 200, 1000, 1600 };
        static const char* const none[3] = { "Nothing loaded yet", "Nothing loaded yet", "Nothing loaded yet" };
        yours_[t] = Ir();
        if (path.empty()) say(tGad + t, none[t]);
        else
        {
            Audio a;
            std::string found = relocate(path, dir_);
            if (found.empty()) { shelf_.look(dir_); found = shelf_.path(shelf_.find(path)); }   // the plugin was moved
            if (found.empty() || !loadWav(found, 4.0f, a)) say(tGad + t, "Missing: " + fitText(stem(path), 18));
            else { yours_[t] = fromFile(a, ms[t], t == 2); say(tGad + t, fitText(a.name, 26)); }
        }
        if (t == 0) { if (yours_[0].ok()) bandPower(yours_[0].c[0], yours_[0].rate, yourBands_); else for (float& b : yourBands_) b = 1.0f; }
    }

    void say(int t, const std::string& s) { std::lock_guard<std::mutex> lk(txt_); if (text_[t] == s) return; text_[t] = s; changed_[t] = true; }
    void show(int p, float norm)
    {
        float& shown = shown_[p - kLive0];
        if (shown == norm && getNormalised(p) == norm) return;
        setNormalised(p, norm); shown = norm;
        notifyHostParameterChanged(p);
    }
    void put(int p, float plain) { const float n = param(p).toNormalised(plain); if (getNormalised(p) == n) return; setNormalised(p, n); notifyHostParameterChanged(p); }
    void screenTick()
    {
        if (resync_.exchange(false, std::memory_order_acq_rel)) for (float& s : shown_) s = -1.0f;
        const bool on = getNormalised(kpower) >= 0.5f;
        say(tNow, on ? param(kgadget).choices[(size_t)std::clamp(engine_->gadgetNow.load(std::memory_order_relaxed), 0, kGadgets - 1)] : std::string("Switched Off"));
        const float m = engine_->meter.load(std::memory_order_relaxed);
        show(kd_meter, m < 0.0126f ? 0.0f : (float)std::clamp((int)std::floor((20.0f * std::log10(m) + 38.0f) / 3.0f), 0, kMeter - 1) / (float)(kMeter - 1));
        show(kd_slot, on && getNormalised(ksurf) >= 0.5f ? (float)(1 + engine_->slotNow.load(std::memory_order_relaxed)) / 4.0f : 0.0f);
        show(kd_pick, (float)(pickLine() + 1) / (float)kLines);
        for (int t = 0; t < kTexts; ++t)                         // the MPC reads a text again when its parameter moves
        {
            bool c; { std::lock_guard<std::mutex> lk(txt_); c = changed_[t]; changed_[t] = false; }
            const int p = paramOf(t);
            if (c) flip_[t] = !flip_[t];
            show(p, flip_[t] ? 1.0f : 0.0f);
        }
    }

    // ----- the file browser: seven lines, page up and down; a touch on a folder opens it, on a file picks it
    int pickLine() const { const int k = cursor_ - top_; return cursor_ >= 0 && k >= 0 && k < kLines ? k : -1; }
    void openFolder(const std::string& dir, const std::string& from)
    {
        brDir_ = dir;
        int other = 0;
        list_ = dir.empty() ? listPlaces(dir_) : listFolder(dir, false, &other);
        top_ = 0; cursor_ = -1;
        for (size_t i = 0; i < list_.size(); ++i) if (list_[i].path == from) { top_ = (int)i / kLines * kLines; }
        say(tSay, other > 0 ? "Only WAV files are shown" : dir.empty() ? "Pick a WAV, then load it" : "");
        lines();
    }
    void lines()
    {
        const int n = (int)list_.size();
        for (int k = 0; k < kLines; ++k)
        {
            const int i = top_ + k;
            std::string s;
            if (i < n) s = list_[(size_t)i].dir ? "[" + fitText(list_[(size_t)i].name, 30) + "]" : fitText(list_[(size_t)i].name, 32);
            if (n == 0 && k == 0) s = brDir_.empty() ? "No drives found" : "No folders or WAV files here";
            say(tLine0 + k, s);
        }
        say(tPath, (brDir_.empty() ? std::string("Drives and places") : fitText(brDir_, 30)) + (n > kLines ? "   " + std::to_string(top_ / kLines + 1) + " / " + std::to_string((n + kLines - 1) / kLines) : ""));
    }
    void take(int t, const std::string& path)                    // a file of yours becomes Your Gadget, Cover or Room
    {
        { std::lock_guard<std::mutex> lk(txt_); user_[t] = path; ++serial_[t]; }
        put(t == 0 ? kgadget : t == 1 ? kcover : kroom, (float)((t == 0 ? kGadgets : t == 1 ? kCovers : kRooms) - 1));
        say(tSay, t == 0 ? "On the shelf as Your Gadget" : t == 1 ? "In use as Your Cover" : "In use as Your Room");
    }
    void lookBanks() { if (shelf_.look(dir_)) for (int t = 0; t < 3; ++t) notifyHostParameterChanged(kbank_gadget + t); }
    // The Bank knobs: a file of the plugin's Banks folder. They follow what is loaded in another way.
    void banksTick()
    {
        for (int t = 0; t < 3; ++t)
        {
            const int p = kbank_gadget + t, n = bankKnob_[t].turned(pick(p), nowMs() < quietUntil_.load(std::memory_order_relaxed));
            if (n == 0) lookBanks();                             // back at None: look for new files
            const std::string file = n > 0 ? shelf_.path(n) : std::string();
            Audio a;
            if (!file.empty()) { if (loadWav(file, 0.5f, a)) take(t, file); else say(tSay, "Cannot read that file"); }
            if (!bankKnob_[t].idle()) continue;
            uint32_t serial; std::string used;
            { std::lock_guard<std::mutex> lk(txt_); serial = serial_[t]; used = user_[t]; }
            if (serial == bankSerial_[t]) continue;
            bankSerial_[t] = serial;
            const int place = shelf_.find(used);
            put(p, (float)place); bankKnob_[t].set(place);
            notifyHostParameterChanged(p);                       // the same place may have another name now
        }
    }
    bool pressed(int p)                                          // every touch flips the key; flips that come with a load are none
    {
        float& l = keyLast_[p - kkl1]; const float v = getNormalised(p);
        if (std::fabs(v - l) < 0.25f) return false;
        l = v;
        return nowMs() >= quietUntil_.load(std::memory_order_relaxed);
    }
    void keysTick()
    {
        if (restored_.exchange(false, std::memory_order_acq_rel)) for (int i = 0; i < kFileKeys; ++i) keyLast_[i] = getNormalised(kkl1 + i);
        if (!opened_) { opened_ = true; openFolder("", ""); lookBanks(); }
        banksTick();
        const int n = (int)list_.size();
        for (int k = 0; k < kLines; ++k)
            if (pressed(kkl1 + k) && top_ + k < n)
            {
                const BrowseEntry e = list_[(size_t)(top_ + k)];
                if (e.dir) { openFolder(e.path, ""); return; }
                cursor_ = top_ + k; say(tSay, "Load it as a gadget, a cover or a room");
            }
        if (pressed(kkup) && top_ > 0) { top_ -= kLines; lines(); }
        if (pressed(kkdown) && top_ + kLines < n) { top_ += kLines; lines(); }
        if (pressed(kkback) && !brDir_.empty())
        {
            const std::string from = brDir_; bool place = false;
            for (const BrowseEntry& pl : listPlaces(dir_)) place = place || pl.path == from;
            const size_t k = from.find_last_of('/');
            openFolder(place || k == std::string::npos || k == 0 ? std::string() : from.substr(0, k), from);
        }
        for (int t = 0; t < 3; ++t)
            if (pressed(kkgad + t))
            {
                if (cursor_ < 0 || cursor_ >= n || list_[(size_t)cursor_].dir) { say(tSay, "Pick a WAV file first"); continue; }
                Audio a;
                if (!loadWav(list_[(size_t)cursor_].path, 0.5f, a)) { say(tSay, "Cannot read that file"); continue; }
                take(t, list_[(size_t)cursor_].path);
            }
        if (pressed(kkclear)) { std::lock_guard<std::mutex> lk(txt_); for (int t = 0; t < 3; ++t) if (!user_[t].empty()) { user_[t].clear(); ++serial_[t]; } }
    }

    std::unique_ptr<Engine> engine_;
    float last_[Count] = {}, plain_[Count] = {};              // audio thread only
    std::atomic<bool> resetPending_{ true }, resync_{ true }, picking_{ false }, restored_{ false };
    std::atomic<int64_t> quietUntil_{ 0 };
    float kept_[Count] = {};
    // under mutex_
    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable wake_;
    bool stop_ = false, ready_ = false;
    float rate_ = 0;
    // worker only
    std::string dir_, brDir_;
    Bank bank_; bool bankTried_ = false, bankOk_ = false, opened_ = false;
    Ir yours_[3]; float yourBands_[kBands] = {};
    Place havePlace_; Space haveSpace_; uint32_t haveYour_ = ~0u, readSerial_[3] = { ~0u, ~0u, ~0u };
    float built_ = 0, shown_[Count - kLive0] = {}, keyLast_[kFileKeys] = {};
    bool flip_[kTexts] = {};
    std::vector<BrowseEntry> list_;
    gcbanks::Shelf shelf_{ gcbanks::wav }; gcbanks::Knob bankKnob_[3]; uint32_t bankSerial_[3] = {};
    int top_ = 0, cursor_ = -1;
    // under txt_
    std::mutex txt_;
    std::string user_[3], text_[kTexts];
    uint32_t serial_[3] = {};
    bool changed_[kTexts] = {};
};

// The entry: GC_PLUGIN_ENTRY's (gc_preset_report.h), plus the worker: started once the plugin object is completely built,
// stopped on effClose before it is deleted.
namespace {
VstIntPtr pawnzDispatcher(AEffect* e, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt)
{
    Pawnz* p = e != nullptr && e->object != nullptr ? static_cast<Pawnz*>(static_cast<mpc::Plugin*>(e->object)) : nullptr;
    if (p != nullptr && opcode == effClose) p->stopWorker();
    const bool program = p != nullptr && opcode == effSetProgram;
    if (program) p->beforePick();
    const VstIntPtr r = gc::PresetReporting<Pawnz>::dispatcher(e, opcode, index, value, ptr, opt);
    if (program) p->afterPick();
    return r;
}
}  // namespace

extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)
{
    AEffect* e = gc::PresetReporting<Pawnz>::create(host);
    if (e == nullptr) return nullptr;
    e->dispatcher = &pawnzDispatcher;
    if (e->object != nullptr) static_cast<Pawnz*>(static_cast<mpc::Plugin*>(e->object))->startWorker();
    return e;
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
