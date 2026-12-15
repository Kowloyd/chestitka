// Plugin-level validation (presets, MIDI learn, mono/stereo, filters, tempo sync,
// bypass, sample rates, block sizes, real-time safety).
// Built only with -DCESTITKA_PLUGIN_TESTS=ON.
#include "../Source/PluginProcessor.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <new>

using namespace juce;

//==============================================================================
// Allocation counter: any heap allocation while `watching` is set is counted.
static std::atomic<bool> watching { false };
static std::atomic<int>  allocations { 0 };
void* operator new (std::size_t n)
{
    if (watching.load (std::memory_order_relaxed)) allocations.fetch_add (1);
    if (void* p = std::malloc (n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void  operator delete (void* p) noexcept { std::free (p); }
void  operator delete[] (void* p) noexcept { std::free (p); }
void  operator delete (void* p, std::size_t) noexcept { std::free (p); }
void  operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

//==============================================================================
static int fails = 0;
static void check (bool ok, const String& what)
{
    std::printf ("  %-66s %s\n", what.toRawUTF8(), ok ? "ok" : "FAIL");
    if (! ok) ++fails;
}

struct TestPlayHead : public AudioPlayHead
{
    double bpm = 120.0; bool playing = true;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setIsPlaying (playing); return p;
    }
};

static void setParam (CestitkaProcessor& p, const char* id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

// smooth, band-limited plucks (harmonics <= 600 Hz, 5 ms attack, 50 ms release)
static float pluck (double t)
{
    static const double notes[] = { 146.83, 196.0, 220.0, 293.66 };
    double v = 0;
    for (int k = 0; k < 2; ++k)
    {
        const int n = (int) (t / 0.6) - k;
        if (n < 0) continue;
        const double tn = t - n * 0.6;
        if (tn > 1.2) continue;
        const double env = jmin (1.0, tn / 0.005) * std::exp (-tn * 3.0) * jmin (1.0, (1.2 - tn) / 0.05);
        const double f = notes[n % 4];
        double note = 0;
        for (int h = 1; h * f <= 600.0; ++h) note += std::sin (MathConstants<double>::twoPi * f * h * tn) / h;
        v += note * 0.25 * env;
    }
    return (float) v;
}

// worst click ratio (> 1 = click): 2nd-difference spike vs band-limited bound and local energy
static double worstClick (const std::vector<float>& x, double sr, double fmax = 1300.0)
{
    const double k = std::pow (MathConstants<double>::twoPi * fmax / sr, 2);
    const int W = (int) (0.01 * sr), H = (int) (0.005 * sr);
    std::vector<double> d2 (x.size(), 0.0), cs (x.size() + 1, 0.0);
    for (size_t i = 2; i < x.size(); ++i) d2[i] = std::abs (x[i] - 2 * x[i - 1] + x[i - 2]);
    for (size_t i = 0; i < x.size(); ++i) cs[i + 1] = cs[i] + d2[i] * d2[i];
    double worst = 0;
    for (size_t i = (size_t) W; i + (size_t) W < x.size(); ++i)
    {
        float pk = 0;
        for (int j = -W; j <= W; j += 8) pk = jmax (pk, std::abs (x[(size_t) ((long) i + j)]));
        if (d2[i] <= k * pk * 1.6 + 2e-4) continue;
        const double loc = (cs[i + (size_t) H + 1] - cs[i - (size_t) H] - d2[i] * d2[i]) / (2.0 * H);
        worst = jmax (worst, d2[i] / (6.0 * std::sqrt (jmax (0.0, loc)) + 1e-9));
    }
    return worst;
}

static double rms (const std::vector<float>& v, size_t from, size_t to)
{
    double a = 0; for (size_t i = from; i < to; ++i) a += (double) v[i] * v[i];
    return std::sqrt (a / (double) jmax<size_t> (1, to - from));
}

/** Runs the processor over a generated input; returns the stereo output. */
struct RunResult { std::vector<float> L, R; double cpuPercent = 0; bool finite = true; double peak = 0; int allocs = 0; };

static RunResult run (CestitkaProcessor& p, double sr, int block, double seconds,
                      std::function<void (int, float&, float&)> gen,
                      std::function<void (double)> automate = nullptr, bool variableBlocks = false,
                      bool sendMidi = false)
{
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);
    const int total = (int) (sr * seconds);
    RunResult r; r.L.resize ((size_t) total); r.R.resize ((size_t) total);
    AudioBuffer<float> buf (2, block);
    MidiBuffer midi;
    Random rnd (7);
    int pos = 0, blockIndex = 0;
    const auto t0 = std::chrono::steady_clock::now();
    while (pos < total)
    {
        const int n = jmin (total - pos, variableBlocks ? 1 + rnd.nextInt (block) : block);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i) { float l, rr; gen (pos + i, l, rr); buf.setSample (0, i, l); buf.setSample (1, i, rr); }
        if (automate) automate (pos / sr);
        midi.clear();
        if (sendMidi && (blockIndex % 4) == 0)
            midi.addEvent (MidiMessage::controllerEvent (1, 21, (blockIndex / 4) % 128), 0);
        watching = pos > (int) (sr * 0.5);   // after warm-up: count allocations inside processBlock only
        p.processBlock (buf, midi);
        watching = false;
        for (int i = 0; i < n; ++i)
        {
            const float l = buf.getSample (0, i), rr = buf.getSample (1, i);
            if (! std::isfinite (l) || ! std::isfinite (rr)) r.finite = false;
            r.peak = jmax (r.peak, (double) jmax (std::abs (l), std::abs (rr)));
            r.L[(size_t) (pos + i)] = l; r.R[(size_t) (pos + i)] = rr;
        }
        pos += n; ++blockIndex;
    }
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    r.cpuPercent = 100.0 * secs / seconds;
    p.releaseResources();
    return r;
}

static void resetDefaults (CestitkaProcessor& p)
{
    for (auto* prm : p.getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            r->setValueNotifyingHost (r->getDefaultValue());
}

int main()
{
    ScopedJuceInitialiser_GUI init;

    //--------------------------------------------------------------------------
    std::puts ("\n[presets]");
    {
        CestitkaProcessor proc;
        proc.prepareToPlay (48000.0, 256);
        auto& pm = *proc.presets;
        auto* fb = proc.apvts.getParameter (ParamID::feedback);
        auto* md = proc.apvts.getParameter (ParamID::mode);
        auto* lc = proc.apvts.getParameter (ParamID::loCut);

        check (PresetManager::numFactory() == 20, "20 factory presets");
        pm.load (3);
        check (pm.getCurrentName() == "Svjetlucanje" && ! pm.isDirty(), "factory preset loads, not marked as edited");
        fb->setValueNotifyingHost (0.123f);
        lc->setValueNotifyingHost (lc->convertTo0to1 (400.0f));
        check (pm.isDirty(), "turning a knob marks the preset as edited");
        const String name = String::fromUTF8 ("Moj test \xc4\x8d\xc4\x87\xc5\xbe");
        check (pm.saveUser (name), "save user preset (name with diacritics)");
        const int idx = pm.getCurrent();
        check (pm.isUser (idx) && pm.getCurrentName() == name && ! pm.isDirty(), "saved preset becomes current, in the USER bank");
        fb->setValueNotifyingHost (0.9f); md->setValueNotifyingHost (0.0f); lc->setValueNotifyingHost (0.0f);
        pm.load (0); pm.load (idx);
        check (std::abs (fb->getValue() - 0.123f) < 0.002f, "user preset restores FEEDBACK");
        check (std::abs (md->getValue() - md->convertTo0to1 (3.0f)) < 0.001f, "user preset restores MODE");
        check (std::abs (lc->convertFrom0to1 (lc->getValue()) - 400.0f) < 1.0f, "user preset restores LO CUT");
        const String renamed = "Renamed preset";
        check (pm.renameUser (idx, renamed) && pm.getCurrentName() == renamed, "rename user preset");
        check (pm.getUserFolder().getChildFile (renamed + ".chestitka").existsAsFile()
               && ! pm.getUserFolder().getChildFile (name + ".chestitka").existsAsFile(), "rename moves the file");
        check (pm.stepInBank (true, +1) && pm.isUser (pm.getCurrent()), "arrows stay inside the USER bank");
        check (pm.stepInBank (false, +1) && ! pm.isUser (pm.getCurrent()), "arrows stay inside the FACTORY bank");
        // old preset without LO/HI CUT gets defaults
        pm.getUserFolder().getChildFile ("Old v13.chestitka").replaceWithText (
            "<CHESTITKA_PRESET name=\"Old v13\" version=\"1\"><PARAM id=\"feedback\" value=\"0.5\"/></CHESTITKA_PRESET>");
        lc->setValueNotifyingHost (lc->convertTo0to1 (700.0f));
        pm.refresh();
        for (int i = 0; i < pm.numTotal(); ++i) if (pm.getName (i) == "Old v13") pm.load (i);
        check (std::abs (lc->convertFrom0to1 (lc->getValue()) - 20.0f) < 0.5f, "older preset files load (missing LO CUT -> default)");
        for (int i = pm.numTotal() - 1; i >= PresetManager::numFactory(); --i)
            if (pm.getName (i) == renamed || pm.getName (i) == "Old v13") pm.deleteUser (i);
        check (! pm.getUserFolder().getChildFile (renamed + ".chestitka").existsAsFile(), "delete user preset");

        // project state round trip (incl. preset name and zoom)
        pm.load (5); setParam (proc, ParamID::hiCut, 3000.0f); setParam (proc, ParamID::stereo, 0.0f);
        MemoryBlock mb; proc.getStateInformation (mb);
        CestitkaProcessor other;
        other.setStateInformation (mb.getData(), (int) mb.getSize());
        auto* hc2 = other.apvts.getParameter (ParamID::hiCut);
        check (std::abs (hc2->convertFrom0to1 (hc2->getValue()) - 3000.0f) < 1.0f
               && other.apvts.getRawParameterValue (ParamID::stereo)->load() < 0.5f
               && other.presets->getCurrentName() == "Hor" && other.presets->isDirty(),
               "project state restores HI CUT, MONO and the preset name / edited flag");
    }

    //--------------------------------------------------------------------------
    std::puts ("\n[MIDI learn]");
    {
        CestitkaProcessor proc;
        proc.prepareToPlay (48000.0, 256);
        auto* fb = proc.apvts.getParameter (ParamID::feedback);
        const int fbIdx = proc.learnIndexOf (ParamID::feedback);
        proc.midi.clearAll();
        proc.midi.learnIndex = fbIdx;
        AudioBuffer<float> buf (2, 256);
        { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (3, 74, 50), 0); buf.clear(); proc.processBlock (buf, m); }
        check (proc.midi.learnIndex.load() == -1, "learn finishes after the first CC");
        check (proc.midi.map[(size_t) fbIdx].load() == MidiControl::pack (MidiControl::CC, 3, 74), "FEEDBACK learned CC 74, channel 3");
        { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (3, 74, 127), 0); buf.clear(); proc.processBlock (buf, m); }
        check (fb->getValue() > 0.99f, "the learned CC moves FEEDBACK");
        for (auto* id : { ParamID::stereo, ParamID::loCut, ParamID::hiCut })
        {
            proc.midi.learnIndex = proc.learnIndexOf (id);
            { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 80, 0), 0); buf.clear(); proc.processBlock (buf, m); }
            check (proc.midi.map[(size_t) proc.learnIndexOf (id)].load() >= 0, String ("new control is learnable: ") + id);
        }
        check (proc.midi.map[(size_t) proc.learnIndexOf (ParamID::stereo)].load() == -1, "re-learning a CC moves it to the new control");
        proc.midi.clear (proc.learnIndexOf (ParamID::hiCut));
        check (proc.midi.map[(size_t) proc.learnIndexOf (ParamID::hiCut)].load() == -1, "forget MIDI removes the assignment");
        proc.setZoom (0.2f); check (std::abs (proc.zoom.load() - 0.5f) < 1e-6f, "zoom clamps to 50 %");
        proc.setZoom (3.0f); check (std::abs (proc.zoom.load() - 1.5f) < 1e-6f, "zoom clamps to 150 %");
        proc.setZoom (1.0f);
        proc.midi.clearAll(); proc.saveGlobalSettings();
    }

    //--------------------------------------------------------------------------
    std::puts ("\n[dry path, latency, bypass]");
    {
        CestitkaProcessor proc; resetDefaults (proc);
        check (proc.getLatencySamples() == 0, "no plugin latency reported");
        setParam (proc, ParamID::blend, 0.0f);
        auto r = run (proc, 48000.0, 256, 1.0, [] (int i, float& l, float& rr) { l = pluck (i / 48000.0); rr = -0.5f * l; });
        double err = 0; for (int i = 0; i < 48000; ++i) err = jmax (err, (double) std::abs (r.L[(size_t) i] - pluck (i / 48000.0)));
        check (err < 1e-6, "BLEND 0: output = input, sample exact, no latency");

        resetDefaults (proc);
        setParam (proc, ParamID::feedback, 0.0f);
        setParam (proc, ParamID::bypass, 1.0f);
        r = run (proc, 48000.0, 256, 2.0, [] (int i, float& l, float& rr) { l = pluck (i / 48000.0); rr = l * 0.3f; });
        err = 0; for (int i = 4800; i < 96000; ++i) err = jmax (err, (double) std::abs (r.R[(size_t) i] - 0.3f * pluck (i / 48000.0)));
        check (err < 1e-6, "BYPASS (no repeats left): untouched input, both channels");
    }

    //--------------------------------------------------------------------------
    std::puts ("\n[MONO / STEREO]");
    {
        CestitkaProcessor proc; resetDefaults (proc);
        setParam (proc, ParamID::blend, 1.0f); setParam (proc, ParamID::spread, 0.0f);
        setParam (proc, ParamID::feedback, 0.3f); setParam (proc, ParamID::mode, 1.0f);
        // left-only input, STEREO: nothing may leak into the right channel
        auto r = run (proc, 48000.0, 256, 2.0, [] (int i, float& l, float& rr) { l = pluck (i / 48000.0); rr = 0.0f; });
        const double eL = rms (r.L, 24000, 96000), eR = rms (r.R, 24000, 96000);
        std::printf ("    stereo, L-only input: L %.4f  R %.6f\n", eL, eR);
        check (eR < eL * 0.001, "STEREO keeps L and R independent (no leakage, spread 0)");
        // MONO: both outputs identical
        setParam (proc, ParamID::stereo, 0.0f);
        r = run (proc, 48000.0, 256, 2.0, [] (int i, float& l, float& rr) { l = pluck (i / 48000.0); rr = 0.0f; });
        double diff = 0; for (size_t i = 24000; i < 96000; ++i) diff = jmax (diff, (double) std::abs (r.L[i] - r.R[i]));
        check (diff < 1e-6, "MONO: left and right outputs are identical");
        // gain: correlated (dual-mono) input gives the same level in both modes
        setParam (proc, ParamID::spread, 0.6f);
        setParam (proc, ParamID::stereo, 1.0f);
        auto rs = run (proc, 48000.0, 256, 3.0, [] (int i, float& l, float& rr) { l = rr = pluck (i / 48000.0); });
        setParam (proc, ParamID::stereo, 0.0f);
        auto rm = run (proc, 48000.0, 256, 3.0, [] (int i, float& l, float& rr) { l = rr = pluck (i / 48000.0); });
        const double ls = 0.5 * (rms (rs.L, 24000, 144000) + rms (rs.R, 24000, 144000));
        const double lm = rms (rm.L, 24000, 144000);
        std::printf ("    level stereo %.4f  mono %.4f  (%.2f dB)\n", ls, lm, 20 * std::log10 (lm / ls));
        check (std::abs (20 * std::log10 (lm / ls)) < 1.5, "MONO vs STEREO level within 1.5 dB");
        // switching while playing must not click
        setParam (proc, ParamID::spread, 1.0f);
        auto rsw = run (proc, 48000.0, 256, 4.0, [] (int i, float& l, float& rr) { l = pluck (i / 48000.0); rr = pluck (i / 48000.0 * 1.5); },
                        [&] (double t) { setParam (proc, ParamID::stereo, std::fmod (t, 0.5) < 0.25 ? 1.0f : 0.0f); });
        const double w = jmax (worstClick (rsw.L, 48000.0), worstClick (rsw.R, 48000.0));
        check (w < 1.5, "switching MONO / STEREO while playing: no clicks (worst " + String (w, 2) + ")");
        // mono input bus -> stereo output
        CestitkaProcessor mono; resetDefaults (mono);
        AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (AudioChannelSet::mono()); layout.outputBuses.add (AudioChannelSet::stereo());
        check (mono.checkBusesLayoutSupported (layout), "mono-in / stereo-out layout supported");
        mono.setBusesLayout (layout);
        mono.prepareToPlay (48000.0, 256);
        AudioBuffer<float> b (2, 256); MidiBuffer m; bool ok = true;
        for (int k = 0; k < 400; ++k)
        {
            for (int i = 0; i < 256; ++i) b.setSample (0, i, pluck ((k * 256 + i) / 48000.0));
            b.clear (1, 0, 256);
            mono.processBlock (b, m);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) ok = ok && std::isfinite (b.getSample (c, i));
        }
        check (ok && b.getMagnitude (1, 0, 256) > 0.0f, "mono input feeds both output channels");

        // "Cestitka MIDI" (Logic MIDI-controlled effect): the guitar arrives on the side chain
        CestitkaProcessor sc (true); resetDefaults (sc);
        setParam (sc, ParamID::blend, 0.0f);   // dry only: output must equal the side-chain input
        check (sc.getBusCount (true) == 2, "MIDI variant has a side-chain input bus");
        sc.prepareToPlay (48000.0, 256);
        AudioBuffer<float> b4 (4, 256); MidiBuffer m4; double err = 0;
        for (int k = 0; k < 100; ++k)
        {
            b4.clear();
            for (int i = 0; i < 256; ++i) { const float v = pluck ((k * 256 + i) / 48000.0); b4.setSample (2, i, v); b4.setSample (3, i, v); }
            sc.processBlock (b4, m4);
            for (int i = 0; i < 256; ++i) err = jmax (err, (double) std::abs (b4.getSample (0, i) - pluck ((k * 256 + i) / 48000.0)));
        }
        check (err < 1e-6, "side-chain input is processed (main input silent, as on a Logic instrument track)");
    }

    //--------------------------------------------------------------------------
    std::puts ("\n[LO CUT / HI CUT]");
    {
        CestitkaProcessor proc; resetDefaults (proc);
        setParam (proc, ParamID::blend, 1.0f); setParam (proc, ParamID::feedback, 0.0f);
        setParam (proc, ParamID::mode, 1.0f); setParam (proc, ParamID::mod, 0.0f); setParam (proc, ParamID::spread, 0.0f);
        setParam (proc, ParamID::grain, 80.0f); setParam (proc, ParamID::density, 40.0f);
        auto level = [&] (double freq, float lo, float hi)
        {
            setParam (proc, ParamID::loCut, lo); setParam (proc, ParamID::hiCut, hi);
            auto r = run (proc, 48000.0, 256, 1.5, [freq] (int i, float& l, float& rr)
                          { l = rr = (float) (0.3 * std::sin (MathConstants<double>::twoPi * freq * i / 48000.0)); });
            return 20.0 * std::log10 (rms (r.L, 36000, 72000) + 1e-12);
        };
        const double l100 = level (100.0, 20.0, 20000.0), l100cut = level (100.0, 1000.0, 20000.0);
        const double l8k = level (8000.0, 20.0, 20000.0), l8kcut = level (8000.0, 20.0, 1000.0);
        const double l1k = level (1000.0, 20.0, 20000.0);
        std::printf ("    100 Hz: %.1f dB -> LO CUT 1 kHz %.1f dB | 8 kHz: %.1f dB -> HI CUT 1 kHz %.1f dB | 1 kHz open %.1f dB\n",
                     l100, l100cut, l8k, l8kcut, l1k);
        check (std::abs (l100 - l1k) < 1.0 && std::abs (l8k - l1k) < 1.0, "both filters OFF: flat (100 Hz, 1 kHz, 8 kHz within 1 dB)");
        check (l100 - l100cut > 35.0, "LO CUT at 1 kHz removes 100 Hz (> 35 dB, 12 dB/oct)");
        check (l8k - l8kcut > 30.0, "HI CUT at 1 kHz removes 8 kHz (> 30 dB, 12 dB/oct)");
        // sweeping both filters while playing must not click
        setParam (proc, ParamID::feedback, 0.4f);
        auto r = run (proc, 48000.0, 256, 4.0, [] (int i, float& l, float& rr) { l = rr = pluck (i / 48000.0); },
                      [&] (double t) { setParam (proc, ParamID::loCut, 20.0f + 600.0f * (float) (0.5 + 0.5 * std::sin (t * 3.0)));
                                       setParam (proc, ParamID::hiCut, 1500.0f + 15000.0f * (float) (0.5 + 0.5 * std::sin (t * 2.1))); });
        const double w = worstClick (r.L, 48000.0, 2000.0);
        check (w < 1.5, "sweeping LO CUT and HI CUT: no clicks (worst " + String (w, 2) + ")");
    }

    //--------------------------------------------------------------------------
    std::puts ("\n[tempo sync]");
    {
        CestitkaProcessor proc; resetDefaults (proc);
        TestPlayHead ph; proc.setPlayHead (&ph);
        setParam (proc, ParamID::blend, 1.0f); setParam (proc, ParamID::feedback, 0.0f);
        setParam (proc, ParamID::mode, 1.0f); setParam (proc, ParamID::mod, 0.0f); setParam (proc, ParamID::spread, 0.0f);
        setParam (proc, ParamID::grain, 30.0f); setParam (proc, ParamID::density, 80.0f);
        setParam (proc, ParamID::sync, 1.0f);
        auto onset = [&] (double bpm, int division)
        {
            ph.bpm = bpm;
            setParam (proc, ParamID::division, (float) division);
            auto r = run (proc, 48000.0, 256, 2.6, [] (int i, float& l, float& rr)
                          { l = rr = (i < 480) ? (float) (0.5 * std::sin (MathConstants<double>::twoPi * 1000.0 * i / 48000.0)) : 0.0f; });
            for (size_t i = 0; i < r.L.size(); ++i) if (std::abs (r.L[i]) > 0.05f) return (double) i / 48000.0;
            return -1.0;
        };
        struct Case { double bpm; int div; double expect; const char* name; };
        for (auto c : { Case { 120.0, 8, 0.500, "1/4 @ 120 BPM" }, Case { 150.0, 8, 0.400, "1/4 @ 150 BPM" },
                        Case { 120.0, 5, 0.250, "1/8 @ 120 BPM" }, Case { 120.0, 7, 0.375, "1/8. @ 120 BPM" },
                        Case { 120.0, 6, 1.0 / 3.0, "1/4T @ 120 BPM" }, Case { 100.0, 11, 1.2, "1/2 @ 100 BPM" } })
        {
            const double t = onset (c.bpm, c.div);
            std::printf ("    %-15s expected %.3f s, measured %.3f s\n", c.name, c.expect, t);
            check (std::abs (t - c.expect) < 0.012, String ("sync ") + c.name);
        }
        ph.bpm = 120.0; ph.playing = false;
        check (std::abs (onset (120.0, 8) - 0.5) < 0.012, "sync keeps working with the transport stopped");
        setParam (proc, ParamID::sync, 0.0f); setParam (proc, ParamID::delay, 300.0f);
        const double t = onset (90.0, 8);
        check (std::abs (t - 0.300) < 0.012, "SYNC OFF: free delay time (300 ms) is used, tempo ignored");
        proc.setPlayHead (nullptr);
    }

    //--------------------------------------------------------------------------
    std::puts ("\n[sample rates x block sizes, real-time safety]");
    {
        const int presetsToTest[] = { 12, 14, 13, 6, 9 };   // Kristal, Tunel, Duh, Oktava gore, Mucanje
        double worstCpu = 0; int totalAllocs = 0; bool allFinite = true; double worstPeak = 0, worstClickAll = 0;
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
            for (int block : { 32, 64, 256, 1024, 4096 })
            {
                CestitkaProcessor proc;
                proc.presets->load (presetsToTest[(int) (sr / 1000 + block) % 5]);
                proc.midi.assign (proc.learnIndexOf (ParamID::mod), MidiControl::pack (0, 1, 21));
                allocations = 0;
                auto r = run (proc, sr, block, 2.0,
                              [sr] (int i, float& l, float& rr) { l = pluck (i / sr); rr = pluck (i / sr * 1.25); },
                              nullptr, block == 1024, true);
                totalAllocs += allocations.load();
                allFinite = allFinite && r.finite;
                worstPeak = jmax (worstPeak, r.peak);
                worstCpu = jmax (worstCpu, r.cpuPercent);
                if (block == 256) worstClickAll = jmax (worstClickAll, worstClick (r.L, sr));
                proc.midi.clearAll();
            }
        std::printf ("    worst CPU %.2f %% of real time (one core), worst peak %.2f\n", worstCpu, worstPeak);
        check (allFinite, "44.1 / 48 / 88.2 / 96 / 192 kHz x 32..4096 samples (+ random sizes): all output finite");
        check (worstPeak < 2.0, "no runaway level at any rate / block size");
        check (worstClickAll < 1.5, "no clicks at any sample rate (worst " + String (worstClickAll, 2) + ")");
        check (totalAllocs == 0, "no heap allocations inside processBlock, MIDI in/out active (" + String (totalAllocs) + ")");
        check (worstCpu < 25.0, "CPU well inside real time");
        CestitkaProcessor p2; p2.midi.clearAll(); p2.saveGlobalSettings();
    }

    std::printf (fails ? "\n%d FAILURES\n" : "\nALL PLUGIN TESTS PASSED\n", fails);
    return fails ? 1 : 0;
}
