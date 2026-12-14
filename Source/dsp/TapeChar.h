#pragma once
// ============================================================================
//  Knightcat — tape character building blocks (our own code)
//
//  HeadLoss   playback-head losses from magnetic recording theory (Wallace / Bertram):
//             for a recorded wavelength lambda = v / f  (wavenumber k = 2*pi*f / v)
//               spacing loss    exp(-k d)                    d = head-to-tape spacing
//               thickness loss  (1 - exp(-k t)) / (k t)      t = effective coating depth
//               gap loss        sin(k g / 2) / (k g / 2)     g = playback gap length
//             All three depend on tape speed, so the top end opens up at 2x and closes
//             at 0.5x exactly as a real machine does. Realised as a linear-phase FIR that
//             is redesigned when the speed (or the head wear) changes.
//  OUNoise    Ornstein-Uhlenbeck process with a set standard deviation and time constant
//             (smooth random drift for wow, motor drift and flutter).
//  DropoutMap damage written along the tape loop itself (oxide shedding, creases, dirt):
//             every head that reads a damaged spot drops out at the same place on the tape,
//             so the dropouts repeat with the loop like they do on a worn cartridge.
// ============================================================================
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace kc
{
struct HeadLoss
{
    static constexpr int N = 63;                 // odd: symmetric, linear phase, 31 samples of delay
    static constexpr int kDelay = (N - 1) / 2;
    static constexpr int K = 128;                // frequency samples 0..fs/2
    std::array<float, N> h {};
    std::array<float, 2 * N> z {};               // doubled ring: contiguous reads
    int w = 0;

    // v: tape speed (m/s); spacing / thickness / gap in metres.
    // comp 0..1: the machine's fixed electrical record/playback equalisation, set up at the nominal
    // speed vRef to make good the losses of a clean head (it does not follow the speed: slow tape
    // still goes dark, fast tape gets bright, worn heads still lose their top).
    static double lossAt (double f, double v, double spacing, double thickness, double gap)
    {
        const double k = 2.0 * 3.14159265358979 * f / v;
        const double sp = std::exp (-k * spacing);
        const double kt = k * thickness;
        const double th = kt < 1.0e-6 ? 1.0 : (1.0 - std::exp (-kt)) / kt;
        const double kg = 0.5 * k * gap;
        const double gp = kg < 1.0e-6 ? 1.0 : (kg < 3.14159265 ? std::fabs (std::sin (kg) / kg) : 0.0);
        return sp * th * gp;
    }
    void design (float fs, float v, float spacing, float thickness, float gap, float comp = 0.0f, float vRef = 0.095f)
    {
        v = std::max (v, 0.004f);

        std::array<double, K + 1> H {};
        for (int i = 0; i <= K; ++i)
        {
            const double f = 0.5 * fs * i / K;
            double e = 1.0;
            if (comp > 0.0f)
            {   // treble equalisation, limited to +9 dB and rolled off above 14 kHz like a real EQ stage
                const double ref = lossAt (std::min (f, 14000.0), vRef, 1.0e-6, thickness, gap * 0.5);
                e = std::min (2.8, std::pow (1.0 / std::max (ref, 1.0e-3), (double) comp));
                if (f > 14000.0) e = 1.0 + (e - 1.0) * std::exp (-(f - 14000.0) / 3000.0);
            }
            H[(size_t) i] = e * lossAt (f, v, spacing, thickness, gap);
        }
        // frequency sampling with a Hann window (zero-phase prototype, shifted by kDelay)
        static const std::array<double, 2 * K> cosT = [] { std::array<double, 2 * K> t {}; for (int j = 0; j < 2 * K; ++j) t[(size_t) j] = std::cos (3.14159265358979 * j / K); return t; }();
        double sum = 0.0;
        for (int n = 0; n < N; ++n)
        {
            const int m = n - kDelay;
            const int mm = ((m % (2 * K)) + 2 * K) % (2 * K);
            double acc = H[0];
            int idx = 0;
            for (int i = 1; i < K; ++i) { idx += mm; if (idx >= 2 * K) idx -= 2 * K; acc += 2.0 * H[(size_t) i] * cosT[(size_t) idx]; }
            acc += H[K] * ((m & 1) ? -1.0 : 1.0);
            acc /= (2.0 * K);
            const double win = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * (n + 1) / (N + 1));
            h[(size_t) n] = (float) (acc * win);
            sum += h[(size_t) n];
        }
        // the losses are 1 at DC: keep the low end exactly at unity
        if (std::fabs (sum) > 1.0e-6) for (auto& c : h) c = (float) (c / sum);
    }
    void copyFrom (const HeadLoss& o) { h = o.h; }
    int zeros = 0;                               // how many silent samples in a row (a lifted head reads nothing)
    inline float process (float x)
    {
        if (x == 0.0f)
        {   // once the whole window is silent the output is exactly zero: nothing to compute
            if (zeros >= N) return 0.0f;
            ++zeros;
        }
        else zeros = 0;
        z[(size_t) w] = x; z[(size_t) (w + N)] = x;
        const float* p = z.data() + w + 1;          // oldest .. newest
        float y = 0.0f;
        for (int i = 0; i < N; ++i) y += h[(size_t) (N - 1 - i)] * p[i];
        if (++w >= N) w = 0;
        return y;
    }
    void clear() { z.fill (0.0f); w = 0; zeros = 0; }
};

struct OUNoise
{
    float x = 0.0f, a = 0.0f, b = 0.0f;
    // sd: standard deviation of the output, tau: correlation time (s)
    void set (float fs, float tau, float sd)
    {
        a = std::exp (-1.0f / (std::max (tau, 1.0e-4f) * fs));
        b = sd * std::sqrt (1.0f - a * a) * 1.7320508f;   // uniform(-1,1) has sd 1/sqrt(3)
    }
    inline float step (float uniformBi) { x = a * x + b * uniformBi; return x; }
};

struct DropoutMap
{
    static constexpr float cell = 0.001f;        // 1 mm resolution along the loop
    std::vector<float> g;                        // gain along the loop
    float amount = -1.0f;
    float loopLen = 0.6f;

    void build (float amt, float loop, uint32_t seed)
    {
        amt = std::clamp (amt, 0.0f, 1.0f);
        if (std::fabs (amt - amount) < 0.02f && ! g.empty()) return;
        amount = amt; loopLen = loop;
        const int n = (int) std::lround (loop / cell);
        g.assign ((size_t) n, 1.0f);
        if (amt <= 0.0f) return;
        uint32_t s = seed;
        auto uni = [&s]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); };
        const int spots = (int) std::lround (3.0f + 45.0f * amt * amt);
        for (int k = 0; k < spots; ++k)
        {
            const int c0 = (int) (uni() * n);
            const int len = 2 + (int) ((3.0f + 30.0f * uni()) * (0.4f + amt));
            const float depth = std::min (0.97f, (0.15f + 0.75f * uni()) * (0.35f + 0.65f * amt));
            for (int j = 0; j < len; ++j)
            {   // smooth edges: a dropout fades in and out over a few mm
                const float e = std::sin (3.14159265f * (j + 0.5f) / (float) len);
                auto& v = g[(size_t) ((c0 + j) % n)];
                v = std::min (v, 1.0f - depth * std::sqrt (e));
            }
        }
    }
    // gain at tape position x (metres from an arbitrary origin)
    inline float at (double x) const
    {
        if (g.empty() || amount <= 0.0f) return 1.0f;
        double p = std::fmod (x, (double) loopLen); if (p < 0) p += loopLen;
        const double fi = p / cell;
        const int i0 = (int) fi; const float f = (float) (fi - i0);
        const int n = (int) g.size();
        return g[(size_t) (i0 % n)] * (1.0f - f) + g[(size_t) ((i0 + 1) % n)] * f;
    }
};
// PITCH dial: the echoes played back transposed. Two read heads sweep a short window of the echo signal
// in opposite phase (sin^2 windows, which sum to 1); 0 semitones is a clean bypass.
struct EchoPitch
{
    std::vector<float> b; int mask = 0, w = 0;
    float ph = 0.0f, win = 2400.0f, ratio = 1.0f, mix = 0.0f, fs = 48000.0f;
    void prepare (float sampleRate)
    {
        fs = sampleRate; win = 0.055f * fs;
        int n = 1; while (n < (int) (win * 2.5f) + 8) n <<= 1;
        b.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; ph = 0.0f; mix = 0.0f;
    }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    inline float read (float d) const
    {
        const int i = (int) d; const float f = d - (float) i;
        auto at = [this] (int k) { return b[(size_t) ((w - 1 - k) & mask)]; };
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    // semis: transposition; returns the echo, transposed (blended in/out smoothly around 0)
    inline float run (float x, float semis)
    {
        b[(size_t) w] = x; w = (w + 1) & mask;
        const float tgt = std::fabs (semis) > 0.01f ? 1.0f : 0.0f;
        mix += (tgt - mix) * (1.0f - std::exp (-1.0f / (0.03f * fs)));
        if (mix < 1.0e-4f) { ph = 0.0f; return x; }
        if (tgt > 0.0f) ratio = std::pow (2.0f, semis / 12.0f);
        ph += (1.0f - ratio) / win;                  // the read delay moves against the pitch change
        while (ph >= 1.0f) ph -= 1.0f; while (ph < 0.0f) ph += 1.0f;
        float y = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            float p = ph + 0.5f * (float) k; if (p >= 1.0f) p -= 1.0f;
            const float s = std::sin (3.14159265f * p);
            y += s * s * read (2.0f + p * win);
        }
        return mix * y + (1.0f - mix) * x;
    }
};
// PITCH dial: the whole machine transposed (tuning), -24..+24 semitones. A read head runs through a short
// delay line at the new speed; when it reaches the end of its range it jumps back (or forward) by about a
// window, to the point where the waveform matches best (cross-correlation search over the last few ms),
// and the two heads are cross-faded. Matching the waveform keeps the level and the tone steady (no comb
// filtering, no warble). Stereo-linked; 0 semitones is a clean bypass.
struct MachinePitch
{
    std::vector<float> b[2]; int mask = 0, w = 0;
    float fs = 48000.0f, ratio = 1.0f, mix = 0.0f;
    float dA = 0.0f, dOld = 0.0f; int xf = -1;
    int W = 1680, P = 576, M = 576, XF = 384, minD = 64, maxD = 2400;
    void prepare (float sampleRate)
    {
        fs = sampleRate;
        W = (int) (0.030f * fs); P = (int) (0.010f * fs); M = (int) (0.010f * fs); XF = (int) (0.007f * fs);
        minD = (int) (0.002f * fs) + 4; maxD = minD + W + P;
        int n = 1; while (n < maxD + W + 2 * P + M + 16) n <<= 1;
        for (auto& v : b) v.assign ((size_t) n, 0.0f);
        mask = n - 1; w = 0; mix = 0.0f; dA = (float) (minD + W / 2); xf = -1;
    }
    inline float rd (int c, float d) const
    {
        const int i = (int) d; const float f = d - (float) i;
        auto at = [this, c] (int k) { return b[c][(size_t) ((w - 1 - k) & mask)]; };
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    inline float mono (int k) const { return b[0][(size_t) ((w - 1 - k) & mask)] + b[1][(size_t) ((w - 1 - k) & mask)]; }
    int bestJump (float from, int target) const
    {   // the delay near 'target' whose recent waveform best continues what the head at 'from' is playing
        const int f0 = (int) from;
        float best = -1.0e30f; int bo = target;
        for (int o = -P; o <= P; o += 2)
        {
            const int cand = target + o;
            if (cand < minD || cand > maxD + W) continue;
            float acc = 0.0f, e = 1.0e-9f;
            for (int j = 0; j < M; j += 3) { const float a = mono (f0 + j), c = mono (cand + j); acc += a * c; e += c * c; }
            const float sc = acc / std::sqrt (e);
            if (sc > best) { best = sc; bo = cand; }
        }
        return bo;
    }
    void process (float* L, float* R, int n, float semis)
    {
        const float tgt = std::fabs (semis) > 0.01f ? 1.0f : 0.0f;
        const float k = 1.0f - std::exp (-1.0f / (0.03f * fs));
        if (tgt > 0.0f) ratio = std::pow (2.0f, semis / 12.0f);
        const float step = ratio - 1.0f;
        for (int i = 0; i < n; ++i)
        {
            b[0][(size_t) w] = L[i]; b[1][(size_t) w] = R[i]; w = (w + 1) & mask;
            mix += (tgt - mix) * k;
            if (mix < 1.0e-4f && tgt == 0.0f) { dA = (float) (minD + W / 2); xf = -1; continue; }
            dA -= step; if (xf >= 0) dOld -= step;
            if (xf < 0 && (dA < (float) minD || dA > (float) maxD))
            {
                const int target = step > 0.0f ? (int) dA + W : (int) dA - W;
                dOld = dA; dA = (float) bestJump (dA, std::max (minD, target)); xf = 0;
            }
            float yl = rd (0, std::max (1.0f, dA)), yr = rd (1, std::max (1.0f, dA));
            if (xf >= 0)
            {
                const float t = (float) xf / (float) XF;
                const float ol = rd (0, std::max (1.0f, dOld)), orr = rd (1, std::max (1.0f, dOld));
                yl = ol + t * (yl - ol); yr = orr + t * (yr - orr);
                if (++xf >= XF) xf = -1;
            }
            L[i] = mix * yl + (1.0f - mix) * L[i];
            R[i] = mix * yr + (1.0f - mix) * R[i];
        }
    }
};
} // namespace kc
