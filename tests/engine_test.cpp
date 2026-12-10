// Standalone test for the Čestitka granular engine (no JUCE needed).
//   g++ -std=c++17 -O2 -I../Source engine_test.cpp -o engine_test && ./engine_test
#include "GranularEngine.h"
#include <cstdio>
#include <cstring>
#include <string>

using namespace cestitka;

static constexpr double SR = 48000.0;

// smooth, band-limited test signal: additive plucks (harmonics <= 600 Hz),
// 5 ms attack, 50 ms release — the input itself has no clicks or aliasing
static void makePluck (std::vector<float>& v, double seconds)
{
    v.assign ((size_t) (SR * seconds), 0.0f);
    const double notes[] = { 146.83, 196.0, 220.0, 293.66, 246.94, 174.61 };
    const double playUntil = std::min (seconds, 4.0);
    for (int n = 0; n * 0.6 + 1.2 <= playUntil + 1e-9 || n == 0; ++n)
    {
        const double f = notes[n % 6];
        const size_t s0 = (size_t) (n * 0.6 * SR);
        for (size_t i = 0; i < (size_t) (1.2 * SR) && s0 + i < v.size(); ++i)
        {
            const double t = i / SR;
            const double env = std::min (1.0, t / 0.005) * std::exp (-t * 3.0) * std::min (1.0, (1.2 - t) / 0.05);
            double x = 0;
            for (int h = 1; h * f <= 600.0; ++h) x += std::sin (2 * detail::pi * f * h * t) / h;
            v[s0 + i] += (float) (0.25 * env * x);
        }
    }
}

// Click detector: a sample whose 2nd difference is both (a) above what
// band-limited content of this level can produce and (b) a sudden spike
// against the surrounding 5 ms. Returns the worst ratio (> 1 = click).
static double worstClick (const std::vector<float>& x, double fmax = 1250.0)
{
    const double k = std::pow (2 * detail::pi * fmax / SR, 2);
    const int W = 480, H = 240;
    std::vector<double> d2 (x.size(), 0.0), cs (x.size() + 1, 0.0);
    for (size_t i = 2; i < x.size(); ++i) d2[i] = std::abs (x[i] - 2 * x[i - 1] + x[i - 2]);
    for (size_t i = 0; i < x.size(); ++i) cs[i + 1] = cs[i] + d2[i] * d2[i];
    double worst = 0;
    for (size_t i = (size_t) W; i + (size_t) W < x.size(); ++i)
    {
        float pk = 0;
        for (int j = -W; j <= W; j += 8) pk = std::max (pk, std::abs (x[(size_t) ((long) i + j)]));
        if (d2[i] <= k * pk * 1.6 + 2e-4) continue;
        const double loc = (cs[i + H + 1] - cs[i - H] - d2[i] * d2[i]) / (2.0 * H);
        worst = std::max (worst, d2[i] / (6.0 * std::sqrt (loc) + 1e-9));
    }
    return worst;
}

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return;
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 4, sr = (uint32_t) SR;
    auto w32 = [&] (uint32_t x) { std::fwrite (&x, 4, 1, f); };
    auto w16 = [&] (uint16_t x) { std::fwrite (&x, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + dataBytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 (sr); w32 (sr * 4); w16 (4); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (dataBytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t l = (int16_t) std::clamp (L[i] * 32767.0f, -32767.0f, 32767.0f);
        int16_t r = (int16_t) std::clamp (R[i] * 32767.0f, -32767.0f, 32767.0f);
        std::fwrite (&l, 2, 1, f); std::fwrite (&r, 2, 1, f);
    }
    std::fclose (f);
}

struct Result { double peak = 0, rms = 0, tailRms = 0; bool finite = true; int maxGrains = 0; };

static Result run (EngineParams p, double seconds, std::vector<float>* outL = nullptr, std::vector<float>* outR = nullptr,
                   const std::vector<float>* customIn = nullptr)
{
    GranularEngine e;
    e.prepare (SR, 512);
    e.setParams (p);
    std::vector<float> in;
    if (customIn) in = *customIn; else makePluck (in, seconds);
    in.resize ((size_t) (SR * seconds), 0.0f);

    std::vector<float> L (in.size()), R (in.size());
    const int block = 512;
    Result r;
    for (size_t s = 0; s < in.size(); s += block)
    {
        const int n = (int) std::min<size_t> (block, in.size() - s);
        e.setParams (p);
        e.process (in.data() + s, in.data() + s, L.data() + s, R.data() + s, n);
        r.maxGrains = std::max (r.maxGrains, e.activeGrainCount());
    }
    double acc = 0, tacc = 0; size_t tn = 0;
    for (size_t i = 0; i < L.size(); ++i)
    {
        if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) r.finite = false;
        r.peak = std::max (r.peak, (double) std::max (std::abs (L[i]), std::abs (R[i])));
        acc += L[i] * L[i] + R[i] * R[i];
        if (i > L.size() - (size_t) SR) { tacc += L[i] * L[i]; ++tn; }
    }
    r.rms = std::sqrt (acc / (2.0 * L.size()));
    r.tailRms = std::sqrt (tacc / std::max<size_t> (1, tn));
    if (outL) *outL = L;
    if (outR) *outR = R;
    return r;
}

// dominant frequency via a Goertzel scan (40..1200 Hz, 0.5 Hz steps)
static double estimateFreq (const std::vector<float>& x, size_t from, size_t to)
{
    double bestF = 0, bestP = -1;
    for (double f = 40.0; f < 1200.0; f += 0.5)
    {
        const double w = 2 * detail::pi * f / SR, c = 2 * std::cos (w);
        double s1 = 0, s2 = 0;
        for (size_t i = from; i < to; ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
        const double p = s1 * s1 + s2 * s2 - c * s1 * s2;
        if (p > bestP) { bestP = p; bestF = f; }
    }
    return bestF;
}

int main (int argc, char** argv)
{
    const char* modeNames[] = { "random", "density", "lfo", "randompitch", "reverse", "detune", "pitchdensity", "pitchlfo" };
    const char* fbNames[]   = { "reprocessed", "post", "pingpong", "grainrepeat" };
    int failures = 0;

    // 1. every mode × feedback type, moderate settings: finite, audible, bounded
    for (int m = 0; m < (int) Mode::NumModes; ++m)
        for (int f = 0; f < (int) FeedbackType::NumTypes; ++f)
        {
            EngineParams p;
            p.mode = (Mode) m; p.fbType = (FeedbackType) f;
            p.delaySamples = 0.35 * SR; p.grainMs = 90; p.densityHz = 14;
            p.pitchSemis = (m >= 5 || m == 3) ? 12 : 0; p.mod = 0.5; p.feedback = 0.5; p.toneHz = 6000; p.spread = 0.6;
            auto r = run (p, 5.0);
            const bool ok = r.finite && r.peak < 4.0 && r.rms > 1e-4;
            if (! ok) ++failures;
            std::printf ("%-13s %-12s peak %.3f  rms %.4f  grains %2d  %s\n", modeNames[m], fbNames[f], r.peak, r.rms, r.maxGrains, ok ? "ok" : "FAIL");
        }

    // 2. stability: max feedback for 20 s in every feedback type must stay bounded
    for (int f = 0; f < (int) FeedbackType::NumTypes; ++f)
    {
        EngineParams p; p.mode = Mode::Density; p.fbType = (FeedbackType) f; p.feedback = 1.0;
        p.delaySamples = 0.2 * SR; p.grainMs = 120; p.densityHz = 20; p.toneHz = 20000;
        auto r = run (p, 20.0);
        const bool ok = r.finite && r.peak < 6.0;
        if (! ok) ++failures;
        std::printf ("stability fb=1 %-12s peak %.3f tail %.4f %s\n", fbNames[f], r.peak, r.tailRms, ok ? "ok" : "FAIL");
    }

    // 3. pitch accuracy: 220 Hz sine through PitchDensity at +12 / -12 / +7
    {
        std::vector<float> sine ((size_t) (SR * 3));
        for (size_t i = 0; i < sine.size(); ++i) sine[i] = (float) (0.5 * std::sin (2 * detail::pi * 220.0 * i / SR));
        for (double semis : { 12.0, -12.0, 7.0 })
        {
            EngineParams p; p.mode = Mode::PitchDensity; p.pitchSemis = semis; p.feedback = 0; p.delaySamples = 0;
            p.grainMs = 60; p.densityHz = 40; p.mod = 0.0; p.spread = 0; p.quantize = Quantize::Free;
            std::vector<float> L, R;
            run (p, 3.0, &L, &R, &sine);
            const double fEst = estimateFreq (L, (size_t) SR, (size_t) (2.5 * SR));
            const double expect = 220.0 * std::pow (2.0, semis / 12.0);
            const bool ok = std::abs (fEst - expect) / expect < 0.03;
            if (! ok) ++failures;
            std::printf ("pitch %+5.1f st: expected %.1f Hz, got %.1f Hz %s\n", semis, expect, fEst, ok ? "ok" : "FAIL");
        }
    }

    // 4. freeze: input stops, frozen texture keeps sounding
    {
        EngineParams p; p.mode = Mode::Random; p.freeze = false; p.feedback = 0;
        GranularEngine e; e.prepare (SR, 512);
        std::vector<float> in; makePluck (in, 4.0);
        std::vector<float> L (in.size()), R (in.size());
        for (size_t s = 0; s < in.size(); s += 512)
        {
            p.freeze = s > (size_t) (1.0 * SR);
            e.setParams (p);
            std::vector<float> silent (512, 0.0f);
            const float* src = p.freeze ? silent.data() : in.data() + s;
            e.process (src, src, L.data() + s, R.data() + s, 512);
        }
        double tail = 0; for (size_t i = (size_t) (3 * SR); i < (size_t) (4 * SR); ++i) tail += L[i] * L[i];
        tail = std::sqrt (tail / SR);
        const bool ok = tail > 1e-3;
        if (! ok) ++failures;
        std::printf ("freeze sustains: tail rms %.4f %s\n", tail, ok ? "ok" : "FAIL");
    }

    // 5. quantizer
    {
        struct { double in; Quantize q; double out; } cases[] = {
            { 5.4, Quantize::Semitones, 5 }, { 8.0, Quantize::Octaves, 12 }, { -6.0, Quantize::OctavesFifths, -7 },
            { 3.4, Quantize::Major, 4 }, { 8.6, Quantize::MinorPentatonic, 10 }, { 2.4, Quantize::Intervals, 4 } };
        for (auto& c : cases)
        {
            const double got = GranularEngine::quantizeSemis (c.in, c.q);
            if (std::abs (got - c.out) > 1e-9) { ++failures; std::printf ("quantize %.1f -> %.1f (expected %.1f) FAIL\n", c.in, got, c.out); }
        }
        std::printf ("quantizer ok\n");
    }

    // 6. clicks: parameter automation, freeze toggling and routing changes must stay click-free
    {
        struct Case { const char* name; void (*automate) (EngineParams&, double); };
        const Case cases[] = {
            { "delay sweep",       [] (EngineParams& p, double t) { p.delaySamples = (0.05 + 0.25 * (1 + std::sin (t * 1.3))) * SR; } },
            { "grain sweep",       [] (EngineParams& p, double t) { p.grainMs = 10 + 100 * (1 + std::sin (t * 1.7)); } },
            { "density sweep",     [] (EngineParams& p, double t) { p.densityHz = 1 + 30 * (1 + std::sin (t * 1.1)); } },
            { "pitch sweep",       [] (EngineParams& p, double t) { p.mode = Mode::PitchDensity; p.delaySamples = 0; p.pitchSemis = 12 * std::sin (t * 0.9); } },
            { "freeze toggling",   [] (EngineParams& p, double t) { p.freeze = std::fmod (t, 1.0) > 0.5; } },
            { "freeze +12 st",     [] (EngineParams& p, double t) { p.mode = Mode::PitchDensity; p.pitchSemis = 12; p.delaySamples = 0; p.feedback = 0; p.freeze = std::fmod (t, 1.0) > 0.5; } },
            { "fb type switching", [] (EngineParams& p, double t) { p.fbType = (FeedbackType) ((int) (t * 2) % 4); } },
            { "mode switching",    [] (EngineParams& p, double t) { p.mode = (Mode) ((int) (t * 2) % 8); p.pitchSemis = 7; } },
            { "feedback/tone",     [] (EngineParams& p, double t) { p.feedback = 0.5 + 0.5 * std::sin (t * 0.7); p.toneHz = 500 + 4000 * (1 + std::sin (t * 2.3)); } },
        };
        for (auto& c : cases)
        {
            GranularEngine e; e.prepare (SR, 256);
            std::vector<float> in; makePluck (in, 6.0);
            std::vector<float> L (in.size()), R (in.size());
            EngineParams p; p.delaySamples = 0.3 * SR; p.feedback = 0.5;
            for (size_t s = 0; s < in.size(); s += 256)
            {
                c.automate (p, s / SR);
                e.setParams (p);
                e.process (in.data() + s, in.data() + s, L.data() + s, R.data() + s, 256);
            }
            const double w = std::max (worstClick (L), worstClick (R));
            const bool ok = w < 1.5;
            if (! ok) ++failures;
            std::printf ("clicks: %-18s worst %.2f %s\n", c.name, w, ok ? "ok" : "FAIL");
        }
    }

    // 7. anti-aliasing: a tone that would fold back when shifted up an octave must be gone
    for (double f : { 5000.0, 15000.0 })
    {
        GranularEngine e; e.prepare (SR, 512);
        EngineParams p; p.mode = Mode::PitchDensity; p.pitchSemis = 12; p.delaySamples = 0; p.feedback = 0; p.mod = 0; p.spread = 0;
        p.grainMs = 60; p.densityHz = 40;
        e.setParams (p);
        const size_t N = (size_t) SR * 2;
        std::vector<float> in (N), L (N), R (N);
        for (size_t i = 0; i < N; ++i) in[i] = (float) (0.5 * std::sin (2 * detail::pi * f * i / SR));
        e.process (in.data(), in.data(), L.data(), R.data(), (int) N);
        double a = 0; for (size_t i = N / 2; i < N; ++i) a += L[i] * L[i];
        const double db = 20 * std::log10 (std::sqrt (a / (N / 2)) / 0.35355 + 1e-12);
        const bool ok = f < 12000 ? db > -1.0 : db < -60.0;
        if (! ok) ++failures;
        std::printf ("anti-alias: %5.0f Hz +12 st -> %6.1f dB %s\n", f, db, ok ? "ok" : "FAIL");
    }

    // optional: render demo wavs
    if (argc > 1 && std::strcmp (argv[1], "--wav") == 0)
    {
        for (int m = 0; m < (int) Mode::NumModes; ++m)
        {
            EngineParams p; p.mode = (Mode) m; p.delaySamples = 0.3 * SR; p.grainMs = 110; p.densityHz = 12;
            p.pitchSemis = (m == 3 || m >= 5) ? 12 : 0; if (m == 5) p.pitchSemis = 0; p.mod = 0.6; p.feedback = 0.45; p.toneHz = 5000; p.spread = 0.7;
            std::vector<float> in, L, R; makePluck (in, 6.0); in.resize ((size_t) (SR * 6));
            run (p, 6.0, &L, &R, &in);
            for (size_t i = 0; i < L.size(); ++i) { L[i] = 0.75f * in[i] + 0.75f * L[i]; R[i] = 0.75f * in[i] + 0.75f * R[i]; }
            writeWav (std::string ("demo_") + std::to_string (m + 1) + "_" + modeNames[m] + ".wav", L, R);
        }
        std::printf ("wrote demo wavs\n");
    }

    std::printf (failures == 0 ? "\nALL TESTS PASSED\n" : "\n%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
