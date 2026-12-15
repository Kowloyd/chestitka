/*
    Čestitka — granular delay / pitch engine
    ----------------------------------------
    Pure C++17, no JUCE dependency, so it can be unit-tested on its own.

    Signal flow (per sample):

        in ─┬───────────────────────────────────────────────► dry
            │
            └─► [capture buffer] ◄── feedback (reprocessed / ping-pong)
                      │
                      ▼
               grain scheduler ──► up to 64 grains (Hann window,
                      │            cubic interpolation, per-grain
                      │            pitch / direction / pan)
                      ▼
                 grain sum ──► [post-delay echo] (feedback type "post")
                      │
                      ▼
                     wet ──► feedback path: DC-block → SVF lowpass
                                              (TONE) → soft-clip

    Freeze stops writing the capture buffer; grains keep reading the
    frozen audio.
*/
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#if defined (__GNUC__) || defined (__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wswitch-enum"
#endif

namespace cestitka
{

//==============================================================================
enum class Mode : int
{
    Random = 0,      // grains at random points inside the delay window
    Density,         // regular grain stream at the delay time
    Lfo,             // grain read point scanned by an LFO
    RandomPitch,     // each grain gets a random (quantized) pitch
    Reverse,         // grains play backwards
    Detune,          // three detuned grain voices (chorus / shimmer-ish)
    PitchDensity,    // classic granular pitch shifter
    PitchLfo,        // pitch stepped by an LFO through the quantizer
    NumModes
};

enum class Quantize : int
{
    Free = 0,
    Semitones,
    Octaves,
    OctavesFifths,
    Major,
    MinorPentatonic,
    Intervals,       // unison, 3rd, 4th, 5th, octave (+ inversions)
    NumQuantize
};

enum class FeedbackType : int
{
    Reprocessed = 0, // wet goes back into the capture buffer
    PostDelay,       // plain echo of the grain output
    PingPong,        // reprocessed, L/R swapped
    GrainRepeat,     // each finished grain is re-triggered, quieter
    NumTypes
};

struct EngineParams
{
    double delaySamples   = 22050.0; // 0 .. 2.5 s
    double grainMs        = 80.0;    // 5 .. 500 ms
    double densityHz      = 12.0;    // grains per second, 0.5 .. 80
    double pitchSemis     = 0.0;     // -12 .. +12
    double mod            = 0.5;     // 0..1, meaning depends on mode
    double feedback       = 0.3;     // 0..1 (≈ 0.98 max internally)
    double toneHz         = 8000.0;  // feedback lowpass cutoff
    double spread         = 0.5;     // 0..1 random pan width
    Mode mode             = Mode::Density;
    Quantize quantize     = Quantize::Semitones;
    FeedbackType fbType   = FeedbackType::Reprocessed;
    bool freeze           = false;
};

//==============================================================================
namespace detail
{
    constexpr double pi = 3.14159265358979323846;

    struct Rng // xorshift32 — fast, deterministic, realtime safe
    {
        uint32_t s = 0x9E3779B9u;
        inline uint32_t next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        inline double uni() noexcept { return (next() >> 8) * (1.0 / 16777216.0); }   // [0,1)
        inline double bi() noexcept { return uni() * 2.0 - 1.0; }                     // [-1,1)
    };

    // Topology-preserving-transform state variable filter (lowpass out)
    struct Svf
    {
        double ic1 = 0, ic2 = 0, g = 0, k = 1.41421356, a1 = 0, a2 = 0, a3 = 0;
        void set (double cutoff, double sr, double q = 0.7071) noexcept
        {
            cutoff = std::clamp (cutoff, 20.0, sr * 0.45);
            g  = std::tan (pi * cutoff / sr);
            k  = 1.0 / q;
            a1 = 1.0 / (1.0 + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        inline double lp (double v0) noexcept
        {
            const double v3 = v0 - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            return v2;
        }
        void reset() noexcept { ic1 = ic2 = 0; }
    };

    // RBJ biquad lowpass, transposed direct form II
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setLowpass (double fc, double sr, double q) noexcept
        {
            const double w = 2.0 * pi * fc / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
            const double a0 = 1.0 + al;
            b0 = (1.0 - c) * 0.5 / a0; b1 = (1.0 - c) / a0; b2 = b0;
            a1 = -2.0 * c / a0;        a2 = (1.0 - al) / a0;
        }
        inline double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1 = z2 = 0; }
    };

    // 12th-order Butterworth lowpass: anti-aliasing for grains played faster than 1x.
    // Cutoff ≈ 0.205·fs (9.8 kHz @ 48k): an octave up lands below Nyquist,
    // and content that would fold back is ~45 dB down by 15 kHz.
    struct AntiAlias
    {
        Biquad s[6];
        void set (double sr) noexcept
        {
            static const double q[6] { 3.83064878, 1.30656296, 0.82133982, 0.63023621, 0.54119610, 0.50431448 };
            for (int k = 0; k < 6; ++k) s[k].setLowpass (0.205 * sr, sr, q[k]);
        }
        inline double process (double x) noexcept
        {
            for (auto& b : s) x = b.process (x);
            return x;
        }
        void reset() noexcept { for (auto& b : s) b.reset(); }
    };

    struct DcBlock
    {
        double x1 = 0, y1 = 0, r = 0.9995;
        void set (double sr) noexcept { r = 1.0 - (2.0 * pi * 25.0 / sr); }
        inline double process (double x) noexcept { const double y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
        void reset() noexcept { x1 = y1 = 0; }
    };

    struct Smoothed
    {
        double cur = 0, target = 0, coeff = 0.001;
        void setTime (double seconds, double sr) noexcept { coeff = 1.0 - std::exp (-1.0 / (seconds * sr)); }
        void snap (double v) noexcept { cur = target = v; }
        inline double next() noexcept { cur += (target - cur) * coeff; return cur; }
    };

    inline double softClip (double x) noexcept
    {
        // smooth saturator, unity gain for small signals, asymptote ±1.5
        const double a = 1.5;
        return a * std::tanh (x / a);
    }
}

//==============================================================================
class GranularEngine
{
public:
    static constexpr int maxGrains = 96;
    static constexpr double maxDelaySeconds = 2.5;

    void prepare (double sampleRate, int /*maxBlockSize*/)
    {
        sr = sampleRate;

        // capture buffer: 2.5 s delay + 0.5 s grain * 2x pitch + freeze/repeat headroom
        const auto needed = (size_t) std::ceil (sr * 6.0);
        size_t n = 1;
        while (n < needed) n <<= 1;
        bufSize = n;
        mask = n - 1;
        for (auto& b : buf)   b.assign (bufSize, 0.0f);
        for (auto& b : bufAA) b.assign (bufSize, 0.0f);

        const auto postNeeded = (size_t) std::ceil (sr * (maxDelaySeconds + 0.1));
        size_t p = 1;
        while (p < postNeeded) p <<= 1;
        postSize = p;
        postMask = p - 1;
        for (auto& b : post) b.assign (postSize, 0.0f);

        for (int c = 0; c < 2; ++c)
        {
            dc[c].set (sr); dcPost[c].set (sr);
            aa[c].set (sr);
        }

        for (auto* sm : { &reprocAmt, &pingSwap, &postAmt })
            sm->setTime (0.012, sr);
        writeGain.setTime (0.004, sr);          // ~12 ms to full level
        spliceLen = (int) (0.012 * sr);

        fbSmooth.setTime (0.03, sr);     fbSmooth.snap (params.feedback);
        toneSmooth.setTime (0.05, sr);   toneSmooth.snap (params.toneHz);
        postDelaySmooth.setTime (0.25, sr); postDelaySmooth.snap (params.delaySamples);

        reset();
    }

    void reset()
    {
        for (auto& b : buf)   std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : bufAA) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : post)  std::fill (b.begin(), b.end(), 0.0f);
        for (auto& g : grains) g.active = false;
        writeIndex = (int64_t) bufSize; // start "one buffer in" so read positions never go negative
        postWrite = 0;
        lastWet[0] = lastWet[1] = 0.0;
        samplesToNextGrain = 0.0;
        lfoPhase = 0.0;
        normSmooth = 1.0;
        for (int i = 0; i < 3; ++i) { lastInStream[i] = -1; lastSerial[i] = 0; }
        for (int c = 0; c < 2; ++c) { dc[c].reset(); lp[c].reset(); dcPost[c].reset(); lpPost[c].reset(); aa[c].reset(); }
        reprocAmt.snap (1.0); pingSwap.snap (0.0); postAmt.snap (0.0); writeGain.snap (1.0);
        wasFrozen = writeStopped = false;
        frozenHead = pendingWrite = 0;
    }

    void setParams (const EngineParams& p) noexcept
    {
        params = p;
        params.delaySamples = std::clamp (p.delaySamples, 0.0, maxDelaySeconds * sr);
        params.grainMs      = std::clamp (p.grainMs, 5.0, 500.0);
        params.densityHz    = std::clamp (p.densityHz, 0.25, 120.0);
        params.pitchSemis   = std::clamp (p.pitchSemis, -12.0, 12.0);
        params.feedback     = std::clamp (p.feedback, 0.0, 1.0);
        fbSmooth.target         = std::pow (params.feedback, 0.8) * 1.08; // top of the knob = runaway, held by soft-clip
        toneSmooth.target       = params.toneHz;
        postDelaySmooth.target  = std::max (params.delaySamples, 0.01 * sr);

        // feedback routing is cross-faded, never switched (no clicks)
        reprocAmt.target = (params.fbType == FeedbackType::Reprocessed || params.fbType == FeedbackType::PingPong) ? 1.0 : 0.0;
        pingSwap.target  = params.fbType == FeedbackType::PingPong ? 1.0 : 0.0;
        postAmt.target   = params.fbType == FeedbackType::PostDelay ? 1.0 : 0.0;
    }

    // in/out: two channels. "wetOut" receives only the processed signal.
    void process (const float* inL, const float* inR, float* wetL, float* wetR, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const double fb = fbSmooth.next();

            // ---- tone filter in the feedback path (updated every 16 samples)
            if ((toneCounter++ & 15) == 0)
            {
                const double t = toneSmooth.next16();
                for (int c = 0; c < 2; ++c) { lp[c].set (t, sr); lpPost[c].set (t, sr); }
            }

            const double rAmt = reprocAmt.next(), swp = pingSwap.next(), pAmt = postAmt.next();

            // ---- 1. write input (+ feedback) into the capture buffer
            // Freeze: new grains only read audio up to the moment of the press
            // (frozenHead). Recording keeps going just long enough for grains
            // that were already playing to finish cleanly, then stops.
            if (params.freeze != wasFrozen)
            {
                if (params.freeze)
                {
                    frozenHead   = writeIndex;
                    pendingWrite = remainingForwardGrainSamples();
                }
                else
                {
                    if (writeStopped)
                        spliceOnUnfreeze();   // smooth seam between frozen past and new audio
                    writeStopped = false;
                    pendingWrite = 0;
                }
                wasFrozen = params.freeze;
            }

            bool doWrite = ! params.freeze;
            if (params.freeze && pendingWrite > 0) { doWrite = true; --pendingWrite; }
            if (! doWrite) writeStopped = true;

            if (doWrite)
            {
                const double l = lastWet[0], r = lastWet[1];
                const double l2 = l + swp * (r - l), r2 = r + swp * (l - r);   // ping-pong = swapped channels
                const double fbL = detail::softClip (lp[0].lp (dc[0].process (l2)) * fb) * rAmt;
                const double fbR = detail::softClip (lp[1].lp (dc[1].process (r2)) * fb) * rAmt;

                const double wg = writeGain.next();
                const double xL = (inL[i] + fbL) * wg;
                const double xR = (inR[i] + fbR) * wg;

                const size_t w = (size_t) writeIndex & mask;
                buf[0][w]   = (float) xL;
                buf[1][w]   = (float) xR;
                bufAA[0][w] = (float) aa[0].process (xL);
                bufAA[1][w] = (float) aa[1].process (xR);
                ++writeIndex;
            }

            // ---- 2. scheduler
            samplesToNextGrain -= 1.0;
            if (samplesToNextGrain <= 0.0)
            {
                spawnFromScheduler();
                ++spawnCounter;
                samplesToNextGrain += nextInterval();
            }
            advanceLfo();

            // ---- 3. render grains
            double sumL = 0.0, sumR = 0.0;
            for (auto& g : grains)
            {
                if (! g.active) continue;

                const double phase = g.age * g.invLength;     // 0..1
                const double win   = 0.5 - 0.5 * std::cos (2.0 * detail::pi * phase);
                const double pos   = g.start + g.age * g.rate;

                // Freeze guard: a frozen write head stands still, so a forward
                // grain could run past it into stale audio. Fade it out first.
                if (writeStopped && g.rate > 0.0 && ! g.dying)
                {
                    const double room = ((double) writeIndex - 4.0 - pos) / g.rate; // samples until it would cross
                    if (room < guardLen)
                    {
                        g.dying = true;
                        g.dieStep = 1.0 / std::max (1.0, room);
                    }
                }
                if (g.dying)
                {
                    g.dieGain -= g.dieStep;
                    if (g.dieGain <= 0.0) { g.active = false; continue; }
                }

                const double a = win * g.gain * g.dieGain;
                const auto& src = g.antiAlias ? bufAA : buf;

                sumL += readCubic (src[0], pos) * a * g.panL;
                sumR += readCubic (src[1], pos) * a * g.panR;

                g.age += 1.0;
                if (g.age >= g.length)
                    finishGrain (g);
            }

            // Overlap normalisation (smoothed so density sweeps don't pump).
            // Hann windows of one stream sum to 0.5 * overlap. Phase-aligned
            // grains add coherently (divide by the sum), scattered grains add in
            // power (divide by its square root). Separate streams add in power.
            const double hannSum = std::max (1.0, 0.5 * params.densityHz * params.grainMs * 0.001);
            const double c       = coherence();
            const double target  = 1.0 / (std::pow (hannSum, 0.5 + 0.5 * c) * std::sqrt (voicesPerSpawn()));
            normSmooth += (target - normSmooth) * 0.0005;
            sumL *= normSmooth;
            sumR *= normSmooth;

            // ---- 4. post-delay echo of the grain output (always running, faded in/out)
            double outL = sumL, outR = sumR;
            {
                const double d  = postDelaySmooth.next();
                const double eL = readPost (0, d);
                const double eR = readPost (1, d);
                const double pfb = fb * pAmt;
                const size_t pw = postWrite & postMask;
                post[0][pw] = (float) (sumL * pAmt + detail::softClip (lpPost[0].lp (dcPost[0].process (eL)) * pfb));
                post[1][pw] = (float) (sumR * pAmt + detail::softClip (lpPost[1].lp (dcPost[1].process (eR)) * pfb));
                ++postWrite;
                outL += eL;
                outR += eR;
            }

            lastWet[0] = outL;
            lastWet[1] = outR;
            wetL[i] = (float) outL;
            wetR[i] = (float) outR;
        }
    }

    // Snapshot of the playing grains for the GUI visualiser (call on the audio thread).
    struct GrainView { float ageSeconds, semitones, amplitude, pan; bool reverse; };
    int snapshot (GrainView* out, int maxCount) const noexcept
    {
        int n = 0;
        const double head = (double) refHead();
        for (auto& g : grains)
        {
            if (! g.active || n >= maxCount) continue;
            const double phase = g.age * g.invLength;
            const double win   = 0.5 - 0.5 * std::cos (2.0 * detail::pi * phase);
            const double pos   = g.start + g.age * g.rate;
            out[n++] = { (float) ((head - pos) / sr),
                         (float) (12.0 * std::log2 (std::abs (g.rate))),
                         (float) (win * g.gain * g.dieGain),
                         (float) ((g.panR - g.panL) / 1.41421356),
                         g.rate < 0.0 };
        }
        return n;
    }

    // increments every time the scheduler fires (GUI "grain" LED)
    uint32_t spawnCount() const noexcept { return spawnCounter; }

    int activeGrainCount() const noexcept
    {
        int n = 0;
        for (auto& g : grains) n += g.active ? 1 : 0;
        return n;
    }

    // ---------------------------------------------------------------- quantizer
    static double quantizeSemis (double s, Quantize q) noexcept
    {
        auto nearestIn = [] (double v, const double* table, int n)
        {
            const double sign = v < 0 ? -1.0 : 1.0;
            const double a = std::abs (v);
            double best = table[0];
            for (int i = 1; i < n; ++i)
                if (std::abs (table[i] - a) < std::abs (best - a)) best = table[i];
            return sign * best;
        };

        switch (q)
        {
            case Quantize::Free:          return s;
            case Quantize::Semitones:     return std::round (s);
            case Quantize::Octaves:       { static const double t[] = { 0, 12 };              return nearestIn (s, t, 2); }
            case Quantize::OctavesFifths: { static const double t[] = { 0, 7, 12 };           return nearestIn (s, t, 3); }
            case Quantize::Major:         { static const double t[] = { 0, 2, 4, 5, 7, 9, 11, 12 }; return nearestIn (s, t, 8); }
            case Quantize::MinorPentatonic:{ static const double t[] = { 0, 3, 5, 7, 10, 12 }; return nearestIn (s, t, 6); }
            case Quantize::Intervals:     { static const double t[] = { 0, 4, 5, 7, 12 };     return nearestIn (s, t, 5); }
            default:                      return s;
        }
    }

private:
    struct Grain
    {
        bool   active = false;
        double start = 0;      // absolute (virtual) sample index
        double rate = 1;       // playback rate, negative = reverse
        double age = 0;
        double length = 1;
        double invLength = 1;
        double gain = 1;
        double panL = 1, panR = 1;
        int    repeatsLeft = 0;
        int    stream = 0;
        uint32_t serial = 0;
        bool   antiAlias = false;
        bool   dying = false;
        double dieGain = 1.0, dieStep = 0.0;
    };

    // ------------------------------------------------------------------ helpers
    double voicesPerSpawn() const noexcept { return params.mode == Mode::Detune ? 3.0 : 1.0; }

    // 0 = grains scattered (random phase), 1 = grains phase-aligned
    double coherence() const noexcept
    {
        switch (params.mode)
        {
            case Mode::Density: case Mode::PitchDensity:          return 1.0 - params.mod;
            case Mode::Lfo: case Mode::PitchLfo: case Mode::Detune: return 1.0;
            default:                                              return 0.0;
        }
    }

    inline double readCubic (const std::vector<float>& channel, double pos) const noexcept
    {
        const double fl = std::floor (pos);
        const double t  = pos - fl;
        const auto i = (int64_t) fl;
        const float* b = channel.data();
        const double y0 = b[(size_t) (i - 1) & mask];
        const double y1 = b[(size_t) (i)     & mask];
        const double y2 = b[(size_t) (i + 1) & mask];
        const double y3 = b[(size_t) (i + 2) & mask];
        // Catmull-Rom / Hermite
        const double c1 = 0.5 * (y2 - y0);
        const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
        const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    inline double readPost (int ch, double delay) const noexcept
    {
        const double pos = (double) postWrite - delay;
        const double fl = std::floor (pos);
        const double t = pos - fl;
        const auto i = (int64_t) fl;
        const double a = post[(size_t) ch][(size_t) i & postMask];
        const double b = post[(size_t) ch][(size_t) (i + 1) & postMask];
        return a + (b - a) * t;
    }

    void advanceLfo() noexcept
    {
        // MOD → LFO rate 0.05 .. 8 Hz (exponential)
        const double rate = 0.05 * std::pow (160.0, params.mod);
        lfoPhase += rate / sr;
        if (lfoPhase >= 1.0) lfoPhase -= 1.0;
    }

    double lfoSine() const noexcept { return std::sin (2.0 * detail::pi * lfoPhase); }
    double lfoTri()  const noexcept { return 1.0 - 4.0 * std::abs (lfoPhase - 0.5); }  // -1..1

    double nextInterval() noexcept
    {
        const double base = sr / params.densityHz;
        switch (params.mode)
        {
            case Mode::Random:
            case Mode::RandomPitch:
                // exponential-ish jitter: asynchronous granular cloud
                return std::max (16.0, base * (1.0 + (rng.uni() * 1.6 - 0.8) * params.mod));
            case Mode::PitchDensity:
                return std::max (16.0, base * (1.0 + (rng.uni() - 0.5) * 0.3 * params.mod));
            default:
                return std::max (16.0, base);
        }
    }

    // pan: equal-power, width = spread
    void randomPan (Grain& g, double bias = 0.0) noexcept
    {
        const double p = std::clamp (bias + rng.bi() * params.spread, -1.0, 1.0); // -1..1
        const double ang = (p + 1.0) * 0.25 * detail::pi;
        g.panL = std::cos (ang) * 1.41421356;
        g.panR = std::sin (ang) * 1.41421356;
    }

    int64_t remainingForwardGrainSamples() const noexcept
    {
        double m = 0.0;
        for (auto& g : grains)
            if (g.active) m = std::max (m, g.length - g.age);
        return (int64_t) m + 8;
    }

    int64_t refHead() const noexcept { return params.freeze ? frozenHead : writeIndex; }

    // Leaving freeze: fade the last few ms before the write head to zero and
    // fade the new input in, so no grain ever reads a hard jump at the seam.
    void spliceOnUnfreeze() noexcept
    {
        for (int k = 0; k < spliceLen; ++k)
        {
            const size_t idx = (size_t) (writeIndex - 1 - k) & mask;
            const float gk = (float) (0.5 - 0.5 * std::cos (detail::pi * (double) k / (double) spliceLen)); // 0 at the head → 1
            buf[0][idx] *= gk;  buf[1][idx] *= gk;
            bufAA[0][idx] *= gk; bufAA[1][idx] *= gk;
        }
        // the anti-alias filters still hold the audio from when recording
        // stopped; the new input fades in from silence, so start them from rest
        aa[0].reset();
        aa[1].reset();
        writeGain.snap (0.0);
        writeGain.target = 1.0;
    }

    // Best offset (<= 0, i.e. slightly more delay) so a new grain continues
    // the waveform of the grain it overlaps: WSOLA-style cross-correlation.
    // Removes the phasey / "beating" sound of plain granular pitch shifting.
    double alignOffset (double startPos, double rate, double newLen, const Grain& prev) noexcept
    {
        const int W = std::min ({ (int) (0.008 * sr), (int) alignScratch.size() * 2 - 2, (int) newLen });
        const int R = (int) (0.012 * sr);
        if (prev.length - prev.age < W) return 0.0;

        auto mono = [this] (double pos) noexcept
        {
            const size_t i = (size_t) (int64_t) std::floor (pos) & mask;
            return (double) buf[0][i] + (double) buf[1][i];
        };

        const double pp = prev.start + prev.age * prev.rate;
        int n = 0;
        for (int m = 0; m < W; m += 2) alignScratch[(size_t) n++] = (float) mono (pp + m * rate);

        auto score = [&] (int delta) noexcept
        {
            double xy = 0.0, yy = 1e-12;
            int k = 0;
            for (int m = 0; m < W; m += 2)
            {
                const double y = mono (startPos + delta + m * rate);
                xy += alignScratch[(size_t) k++] * y;
                yy += y * y;
            }
            return xy / std::sqrt (yy);
        };

        int best = 0;
        double bestScore = score (0);
        for (int d = -4; d >= -R; d -= 4)
        {
            const double sc = score (d);
            if (sc > bestScore) { bestScore = sc; best = d; }
        }
        const int coarse = best;
        for (int d = coarse - 3; d <= std::min (0, coarse + 3); ++d)
        {
            if (d == coarse) continue;
            const double sc = score (d);
            if (sc > bestScore) { bestScore = sc; best = d; }
        }
        return (double) best;
    }

    // Starts one grain. "delay" is the user delay for this grain (samples),
    // "semis" its pitch, "reverse" its direction. Grains of the same "stream"
    // can be phase-aligned to each other ("align").
    void startGrain (double delay, double semis, bool reverse, double panBias = 0.0,
                     int stream = 0, bool align = false)
    {
        Grain* slot = nullptr;
        for (auto& g : grains) if (! g.active) { slot = &g; break; }
        if (slot == nullptr) return; // all voices busy: skip (never click)

        Grain& g = *slot;
        const double len   = std::max (32.0, params.grainMs * 0.001 * sr);
        double rate        = std::pow (2.0, semis / 12.0);
        if (reverse) rate = -rate;

        // Make sure the grain never reads past the write head (causality).
        // While not frozen the write head advances by `len` during the grain.
        const double headAdvance = params.freeze ? 0.0 : len;
        double minDelay;
        if (rate > 0) minDelay = std::max (0.0, rate * len - headAdvance) + 4.0;
        else          minDelay = 4.0;
        const double maxDelay = std::max (minDelay, (double) bufSize - std::abs (rate) * len - 2.0 * sr - 0.02 * sr);

        const double head = (double) refHead();
        double d = std::clamp (delay, minDelay, maxDelay);
        double start = head - d;

        if (align)
        {
            const int li = lastInStream[stream];
            if (li >= 0 && grains[(size_t) li].active && grains[(size_t) li].stream == stream
                && grains[(size_t) li].serial == lastSerial[stream])
            {
                start += alignOffset (start, rate, len, grains[(size_t) li]);
                d = std::clamp (head - start, minDelay, maxDelay);
                start = head - d;
            }
        }

        g.active    = true;
        g.rate      = rate;
        g.length    = len;
        g.invLength = 1.0 / len;
        g.age       = 0.0;
        g.start     = start;
        g.gain      = 1.0;
        g.repeatsLeft = 64;
        g.stream    = stream;
        g.serial    = ++serialCounter;
        g.antiAlias = std::abs (rate) > 1.06;   // > 1 semitone up: read band-limited copy
        g.dying     = false;
        g.dieGain   = 1.0;
        randomPan (g, panBias);

        lastInStream[stream] = (int) (slot - grains.data());
        lastSerial[stream]   = g.serial;
    }

    void spawnFromScheduler()
    {
        const double D     = params.delaySamples;
        const double P     = params.pitchSemis;
        const double M     = params.mod;
        const auto   Q     = params.quantize;

        switch (params.mode)
        {
            case Mode::Random:
            {
                // read point anywhere in [D*(1-M), D] plus pitch transposition
                const double d = D * (1.0 - M * rng.uni());
                startGrain (d, quantizeSemis (P, Q), false);
                break;
            }
            case Mode::Density:
            {
                // MOD = share of "loose" grains with a random read offset (up to 30 ms);
                // the rest stay phase-aligned → smooth, full-level repeats.
                if (rng.uni() < M) startGrain (D + M * 0.03 * sr * rng.uni(), quantizeSemis (P, Q), false);
                else               startGrain (D, quantizeSemis (P, Q), false, 0.0, 0, true);
                break;
            }
            case Mode::Lfo:
            {
                const double d = D * (0.5 + 0.5 * lfoSine());
                startGrain (d, quantizeSemis (P, Q), false, 0.0, 0, true);
                break;
            }
            case Mode::RandomPitch:
            {
                // MOD = probability the grain is pitched; PITCH = range
                double semis = 0.0;
                if (rng.uni() < M)
                    semis = quantizeSemis (P * rng.bi(), Q);
                startGrain (D, semis, false);
                break;
            }
            case Mode::Reverse:
            {
                const double d = D + M * D * rng.uni();
                startGrain (d, quantizeSemis (P, Q), true);
                break;
            }
            case Mode::Detune:
            {
                // three voices: centre + two detuned (MOD = up to ±40 cents), panned L/C/R
                const double cents = 0.40 * M;
                const double base  = quantizeSemis (P, Q);
                startGrain (D, base,          false,  0.0, 0, true);
                startGrain (D, base - cents,  false, -0.7, 1, true);
                startGrain (D, base + cents,  false,  0.7, 2, true);
                break;
            }
            case Mode::PitchDensity:
            {
                // MOD = texture: 0 = clean aligned shifter, 1 = rough scattered grains
                if (rng.uni() < M)
                    startGrain (D + M * params.grainMs * 0.001 * sr * 0.5 * rng.uni(), quantizeSemis (P, Q), false);
                else
                    startGrain (D, quantizeSemis (P, Q), false, 0.0, 0, true);
                break;
            }
            case Mode::PitchLfo:
            {
                startGrain (D, quantizeSemis (P * lfoTri(), Q), false, 0.0, 0, true);
                break;
            }
            default: break;
        }
    }

    void finishGrain (Grain& g) noexcept
    {
        if (params.fbType == FeedbackType::GrainRepeat && g.repeatsLeft > 0)
        {
            const double fb = std::min (fbSmooth.cur, 0.97); // repeats must always decay
            const double newGain = g.gain * fb;
            const double oldest  = (double) writeIndex - (double) bufSize + 2.0 * sr;
            const double lo      = std::min (g.start, g.start + g.rate * g.length);
            if (newGain > 0.003 && lo > oldest)
            {
                g.gain = newGain;
                g.age = 0.0;
                --g.repeatsLeft;
                return; // replays the same slice of audio — a stutter that decays
            }
        }
        g.active = false;
    }

    // ------------------------------------------------------------------- state
    double sr = 44100.0;
    EngineParams params;

    std::array<std::vector<float>, 2> buf, bufAA, post;
    size_t bufSize = 0, mask = 0, postSize = 0, postMask = 0;
    int64_t writeIndex = 0;
    size_t postWrite = 0;

    std::array<Grain, maxGrains> grains {};
    detail::Rng rng;
    double samplesToNextGrain = 0.0;
    double lfoPhase = 0.0;
    double lastWet[2] { 0, 0 };
    double normSmooth = 1.0;
    unsigned toneCounter = 0;
    int lastInStream[3] { -1, -1, -1 };
    uint32_t lastSerial[3] { 0, 0, 0 };
    uint32_t serialCounter = 0;
    uint32_t spawnCounter = 0;
    std::array<float, 1024> alignScratch {};

    struct ToneSmooth : detail::Smoothed
    {
        // advance 16 steps' worth at once (called every 16 samples)
        double next16() noexcept { const double c = 1.0 - std::pow (1.0 - coeff, 16.0); cur += (target - cur) * c; return cur; }
    };

    detail::Smoothed fbSmooth, postDelaySmooth;
    ToneSmooth toneSmooth;
    detail::Svf lp[2], lpPost[2];
    detail::DcBlock dc[2], dcPost[2];
    detail::AntiAlias aa[2];
    detail::Smoothed reprocAmt, pingSwap, postAmt, writeGain;
    bool wasFrozen = false, writeStopped = false;
    int64_t frozenHead = 0, pendingWrite = 0;
    int spliceLen = 192;
    static constexpr double guardLen = 144.0; // ~3 ms fade before a frozen grain would cross the head
};

} // namespace cestitka

#if defined (__GNUC__) || defined (__clang__)
 #pragma GCC diagnostic pop
#endif
