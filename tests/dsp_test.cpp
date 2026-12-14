// Offline checks for the Knightcat DSP (no JUCE needed).
//   g++ -O2 -std=c++17 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test
#include "dsp/TapeEcho.h"
#include "dsp/ReverbSection.h"
#include <cstdio>
#include <chrono>
#include <string>

using namespace kc;
static const float FS = 48000.0f;

static float rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += (double) v[i] * v[i];
    return (float) std::sqrt (s / std::max<size_t> (1, b - a));
}

// impulse -> time of the first echo peak
static void delayTimes()
{
    for (float spd : { 0.5f, 1.0f, 2.0f })
        for (int h = 0; h < 3; ++h)
        {
            TapeEcho e; e.prepare (FS, 512);
            TapeEcho::Params p; p.swell = 10; p.feedback = 0; p.speed = spd; p.heads[0] = h == 0; p.heads[1] = h == 1; p.heads[2] = h == 2;
            const int N = (int) (FS * 4.5f);
            std::vector<float> in (N, 0.0f), oL (N), oR (N);
            // let the motor settle at the speed first
            std::vector<float> z (N, 0.0f), zl (N), zr (N);
            e.process (z.data(), z.data(), zl.data(), zr.data(), (int) FS, p);
            for (int i = 0; i < 64; ++i) in[(size_t) i] = 0.5f * std::sin (2 * kPi * i / 64.0f) * std::sin (kPi * i / 64.0f);
            e.process (in.data(), in.data(), oL.data(), oR.data(), N, p);
            int best = 0; float bv = 0;
            for (int i = 200; i < N; ++i) if (std::fabs (oL[(size_t) i]) > bv) { bv = std::fabs (oL[(size_t) i]); best = i; }
            printf ("speed %.1fx head %c: first echo %.1f ms (peak %.3f)\n", spd, "SML"[h], best / FS * 1000.0f, bv);
        }
}

static void levels()
{
    // -18 dBFS rms sine 1 kHz, INPUT 5: tape M rms, echo THD-ish, output level
    TapeEcho e; e.prepare (FS, 512);
    TapeEcho::Params p; p.swell = 10; p.feedback = 0; p.heads[0] = true;
    for (float inDb : { -30.0f, -18.0f, -12.0f, -6.0f, 0.0f })
    {
        e.reset();
        const int N = (int) (FS * 1.2f);
        const float a = std::pow (10.0f, inDb / 20.0f) * 1.41421f;
        std::vector<float> in (N), oL (N), oR (N);
        for (int i = 0; i < N; ++i) in[(size_t) i] = a * std::sin (2 * kPi * 1000.0f * i / FS);
        p.swell = 0; e.process (in.data(), in.data(), oL.data(), oR.data(), N, p);
        const float dry = rms (oL, N / 2, N);
        e.reset(); p.swell = 10; e.process (in.data(), in.data(), oL.data(), oR.data(), N, p);
        const float wet = rms (oL, N / 2, N);
        printf ("in %+.0f dBFS: dry out %+.1f dBFS, dry+echo(swell 10) %+.1f dBFS\n", inDb, 20 * std::log10 (dry), 20 * std::log10 (wet));
    }
}

static void echoGainAndDistortion()
{
    // isolate the echo: swell 10, measure first-echo level and harmonic content vs input level
    for (float inDb : { -60.0f, -45.0f, -30.0f, -18.0f, -9.0f, 0.0f })
    {
        TapeEcho e; e.prepare (FS, 512);
        TapeEcho::Params p; p.swell = 10; p.feedback = 0; p.heads[2] = true; p.heads[0] = false;
        const int N = (int) (FS * 2.0f);
        const float a = std::pow (10.0f, inDb / 20.0f) * 1.41421f;
        std::vector<float> in (N, 0.0f), oL (N), oR (N), dl (N), dr (N);
        const int burst = (int) (FS * 0.25f);
        for (int i = 0; i < burst; ++i) in[(size_t) i] = a * std::sin (2 * kPi * 1000.0f * i / FS);
        e.process (in.data(), in.data(), oL.data(), oR.data(), N, p);
        // dry-only reference
        TapeEcho e2; e2.prepare (FS, 512); TapeEcho::Params p2 = p; p2.swell = 0;
        e2.process (in.data(), in.data(), dl.data(), dr.data(), N, p2);
        std::vector<float> echo (N);
        for (int i = 0; i < N; ++i) echo[(size_t) i] = oL[(size_t) i] - dl[(size_t) i];
        const size_t a0 = (size_t) (FS * 1.07f), a1 = (size_t) (FS * 1.22f);
        auto band = [&] (float f0)
        {   // strongest component within +-25 Hz of f0 (wow/flutter moves the pitch a little)
            double best = 0;
            for (float f = f0 - 25.0f; f <= f0 + 25.0f; f += 2.5f)
            {
                double c = 0, s = 0;
                for (size_t i = a0; i < a1; ++i) { const double ph = 2 * M_PI * f * i / FS; c += echo[i] * std::cos (ph); s += echo[i] * std::sin (ph); }
                best = std::max (best, c * c + s * s);
            }
            return std::sqrt (best) * 2.0 / (double) (a1 - a0);
        };
        const float fund = (float) (band (1000.0f) / 1.41421);
        double hsum = 0; for (int k = 2; k <= 6; ++k) { const double hk = band (1000.0f * k) / 1.41421; hsum += hk * hk; }
        const float thd = (float) std::sqrt (hsum) / std::max (1e-9f, fund);
        printf ("echo @ in %+.0f dBFS: echo level %+.1f dB re input, THD %.2f %%\n", inDb, 20 * std::log10 (fund / (a / 1.41421f)), 100 * thd);
    }
}

static void runaway()
{
    for (float fb : { 3.0f, 5.0f, 6.0f, 7.0f, 8.0f, 8.5f, 9.0f, 10.0f })
    {
        TapeEcho e; e.prepare (FS, 512);
        TapeEcho::Params p; p.swell = 6; p.feedback = fb; p.heads[1] = true; p.heads[0] = false;
        const int N = (int) (FS * 12.0f);
        std::vector<float> in (N, 0.0f), oL (N), oR (N);
        for (int i = 0; i < (int) (FS * 0.05f); ++i) in[(size_t) i] = 0.25f * std::sin (2 * kPi * 440.0f * i / FS);
        e.process (in.data(), in.data(), oL.data(), oR.data(), N, p);
        bool finite = true; for (auto v : oL) if (! std::isfinite (v)) finite = false;
        printf ("feedback %.1f: level at 1s %+.1f dB, 4s %+.1f dB, 11.5s %+.1f dB %s\n", fb,
                20 * std::log10 (rms (oL, (size_t) FS * 1, (size_t) (FS * 1.5)) + 1e-9f),
                20 * std::log10 (rms (oL, (size_t) FS * 4, (size_t) (FS * 4.5)) + 1e-9f),
                20 * std::log10 (rms (oL, (size_t) (FS * 11.5), (size_t) (FS * 12.0)) + 1e-9f), finite ? "" : "NAN!");
    }
}

static void stressAndCpu()
{
    TapeEcho e; e.prepare (FS, 512);
    ReverbSection r; r.prepare (FS, 512);
    TapeEcho::Params p; p.heads[0] = p.heads[1] = p.heads[2] = true; p.feedback = 10; p.swell = 10; p.input = 10; p.instability = 1.0f;
    const int B = 512; const int blocks = (int) (FS * 20 / B);
    std::vector<float> L (B), R (B), oL (B), oR (B);
    Rng rng; bool finite = true; float pk = 0;
    auto t0 = std::chrono::high_resolution_clock::now();
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < B; ++i) { L[(size_t) i] = rng.bi(); R[(size_t) i] = rng.bi(); }
        p.speed = 0.5f + 1.5f * (0.5f + 0.5f * std::sin (b * 0.01f));
        p.power = (b / 300) % 4 != 3;
        e.process (L.data(), R.data(), oL.data(), oR.data(), B, p);
        r.setTarget ((b / 40) % kNumReverbs, 0.5f + 0.5f * std::sin (b * 0.013f), 0.5f + 0.5f * std::sin (b * 0.007f), 0.5f);
        r.process (oL.data(), oR.data(), B);
        for (int i = 0; i < B; ++i) { if (! std::isfinite (oL[(size_t) i]) || ! std::isfinite (oR[(size_t) i])) finite = false; pk = std::max (pk, std::fabs (oL[(size_t) i])); }
    }
    auto t1 = std::chrono::high_resolution_clock::now();
    const double secs = std::chrono::duration<double> (t1 - t0).count();
    printf ("stress 20 s (all heads, feedback 10, input 10, instability 1, speed sweeps, power toggles, reverb hopping): %s, peak %.2f, CPU %.1f %% of one core\n",
            finite ? "finite" : "NAN!", pk, 100.0 * secs / 20.0);
}

static void reverbTrims (bool write)
{
    // loudness of each reverb's wet signal for a pink-ish burst; trims bring them to a common level
    std::vector<float> t (kNumReverbs);
    const int N = (int) (FS * 3.0f);
    for (int k = 0; k < kNumReverbs; ++k)
    {
        ReverbSection r; r.prepare (FS, 512);
        Rng rng; float b0 = 0, b1 = 0;
        std::vector<float> L (512), R (512);
        double acc = 0; int cnt = 0;
        for (int pos = 0; pos < N; pos += 512)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float w = (pos + i) < (int) (FS * 0.5f) ? rng.bi() * 0.25f : 0.0f;
                b0 = 0.99f * b0 + 0.1f * w; b1 = 0.6f * b1 + w;   // simple tilt
                L[(size_t) i] = R[(size_t) i] = 0.5f * (b0 + 0.3f * b1);
            }
            r.setTarget (k, 0.5f, 0.5f, 1.0f);
            r.process (L.data(), R.data(), 512);
            for (int i = 0; i < 512; ++i) { acc += L[(size_t) i] * L[(size_t) i] + R[(size_t) i] * R[(size_t) i]; ++cnt; }
        }
        t[(size_t) k] = (float) std::sqrt (acc / cnt);
    }
    // reference: median
    auto s = t; std::sort (s.begin(), s.end()); const float ref = s[s.size() / 2];
    if (write)
    {
        FILE* f = fopen ("../Source/ReverbTrims.h", "w");
        fprintf (f, "// Generated by tests/dsp_test --trims: per-entry wet level trims (loudness matched).\n#pragma once\nstatic const float kReverbTrims[%d] = {\n", kNumReverbs);
        for (int k = 0; k < kNumReverbs; ++k)
        {
            const float tr = std::clamp (ref / std::max (1e-6f, t[(size_t) k]), 0.25f, 4.0f);
            fprintf (f, "    %.4ff,   // %s\n", tr, kReverbs[k].name);
        }
        fprintf (f, "};\n"); fclose (f);
    }
    printf ("reverb loudness spread: min %.1f dB, max %.1f dB re median\n", 20 * std::log10 (s.front() / ref), 20 * std::log10 (s.back() / ref));
}

int main (int argc, char** argv)
{
    std::string mode = argc > 1 ? argv[1] : "all";
    if (mode == "--trims") { reverbTrims (true); return 0; }
    if (mode == "--thd") { echoGainAndDistortion(); return 0; }
    delayTimes();
    levels();
    echoGainAndDistortion();
    runaway();
    stressAndCpu();
    reverbTrims (false);
    return 0;
}
