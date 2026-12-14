#pragma once
// ============================================================================
//  Knightcat — tape echo, modelled on the WEM Copicat IC300 (drawing 577, 1979)
//
//  Signal path per channel (two tape tracks share one transport = stereo):
//
//   in -> INPUT pot -> 741 mixer (120k || 100p, 1u coupling)
//        -> [ + Feedback from playback ]
//        -> 741 record amp (x37.3, 560k/15k)  -> record head  (2x oversampled,
//           741 slew + rail limits, Jiles-Atherton tape magnetisation)
//        -> tape loop (positions follow the transport: speed, wow, flutter,
//           instability, motor inertia; erase head clears before record)
//        -> 3 playback heads S/M/L at 19 / 57 / 95 mm  (0.2 / 0.6 / 1.0 s @ 9.5 cm/s; Knightcat spaces them
//           wider than the IC300's 70/220/330 ms so the machine reaches proper delay times)
//           each with speed-dependent gap/spacing loss + head bump, splice dropout
//        -> head buttons (solenoid timing) -> 741 playback preamp + EQ (~90 mV)
//        -> FEEDBACK pot back into the record amp  |  SWELL pot -> output amp
//   dry: mixer -> 27k -> output amp (47k || 100p)  ->  OUTPUT
// ============================================================================
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <atomic>
#include "TapeChar.h"

namespace kc
{
static constexpr float kPi = 3.14159265358979f;

// ---------------------------------------------------------------- small blocks
struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void lp (float fc, float fs) { a = std::exp (-2.0f * kPi * std::min (fc, 0.49f * fs) / fs); }
    inline float processLP (float x) { z = x + a * (z - x); return z; }
    inline float processHP (float x) { z = x + a * (z - x); return x - z; }
    void clear() { z = 0.0f; }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowpass (float fc, float q, float fs)
    {
        fc = std::clamp (fc, 20.0f, 0.45f * fs);
        const float w = 2.0f * kPi * fc / fs, c = std::cos (w), al = std::sin (w) / (2.0f * q), a0 = 1.0f + al;
        b0 = (1.0f - c) * 0.5f / a0; b1 = (1.0f - c) / a0; b2 = b0; a1 = -2.0f * c / a0; a2 = (1.0f - al) / a0;
    }
    void peak (float fc, float q, float db, float fs)
    {
        fc = std::clamp (fc, 10.0f, 0.45f * fs);
        const float A = std::pow (10.0f, db / 40.0f), w = 2.0f * kPi * fc / fs, c = std::cos (w), al = std::sin (w) / (2.0f * q);
        const float a0 = 1.0f + al / A;
        b0 = (1.0f + al * A) / a0; b1 = -2.0f * c / a0; b2 = (1.0f - al * A) / a0; a1 = b1; a2 = (1.0f - al / A) / a0;
    }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void clear() { z1 = z2 = 0.0f; }
};

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    inline float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }   // 0..1
    inline float bi() { return 2.0f * uni() - 1.0f; }
};

// 741 op-amp: rails (soft, ~ +/-11 V on +/-12.5 V supplies) and 0.5 V/us slew rate
struct Op741
{
    float y = 0.0f, slew = 1.0f;
    void prepare (float fs) { slew = 0.5e6f / fs; y = 0.0f; }
    static inline float rail (float v)
    {
        const float a = std::fabs (v);
        if (a < 9.0f) return v;
        return (v > 0 ? 1.0f : -1.0f) * (9.0f + 2.0f * std::tanh ((a - 9.0f) * 0.5f));
    }
    inline float process (float target)
    {
        const float t = rail (target);
        y += std::clamp (t - y, -slew, slew);
        return y;
    }
};

// 2x oversampling with a 31-tap linear-phase half-band FIR (both directions)
struct HalfBand2x
{   // 31-tap half-band (Blackman-windowed sinc). Every odd tap except the centre is exactly zero, and every
    // other sample going up is a stuffed zero, so only the taps that can be non-zero are computed (polyphase):
    // the same sums as the full filter, about a third of the work, and no modulo in the inner loops.
    static constexpr int N = 31, C = 15;
    float h[N] {};
    float up[2 * N] {}, dn[2 * N] {};          // doubled rings: up[p] == up[p + N], reads are contiguous
    int pu = 0, pd = 0;
    void prepare()
    {
        const int M = N - 1;
        double sum = 0.0;
        double t[N];
        for (int i = 0; i < N; ++i)
        {
            const double n = i - M / 2.0;
            const double sinc = n == 0.0 ? 0.5 : std::sin (3.14159265358979323846 * 0.5 * n) / (3.14159265358979323846 * n);
            const double w = 0.42 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * i / M) + 0.08 * std::cos (4.0 * 3.14159265358979323846 * i / M);   // Blackman
            t[i] = ((i & 1) && i != C) ? 0.0 : sinc * w;   // the odd taps are zeros of the sinc
            sum += t[i];
        }
        for (int i = 0; i < N; ++i) h[i] = (float) (t[i] / sum);
        clear();
    }
    void clear() { std::fill (up, up + 2 * N, 0.0f); std::fill (dn, dn + 2 * N, 0.0f); pu = pd = 0; }
    static inline void put (float* buf, int pos, float x) { buf[pos] = x; buf[pos + N] = x; }
    inline float evenTaps (const float* b) const          // taps 0, 2, .. 14
    {
        float acc = 0.0f;
        for (int i = 0; i < C; i += 2) acc += h[i] * b[i];
        return acc;
    }
    inline float fullFir (const float* b) const           // all non-zero taps, in the original order
    {
        float acc = evenTaps (b);
        acc += h[C] * b[C];
        for (int i = C + 1; i < N; i += 2) acc += h[i] * b[i];
        return acc;
    }
    // one input sample -> two oversampled samples
    inline void upsample (float x, float& o0, float& o1)
    {
        pu = (pu + N - 1) % N; put (up, pu, 2.0f * x);
        {   // the newest sample sits on an even tap: only the even taps see non-zero samples
            const float* b = up + pu;
            float acc = evenTaps (b);
            for (int i = C + 1; i < N; i += 2) acc += h[i] * b[i];
            o0 = acc;
        }
        pu = (pu + N - 1) % N; put (up, pu, 0.0f);
        o1 = h[C] * up[pu + C];                            // only the centre tap sees a non-zero sample
    }
    // two oversampled samples -> one output sample
    inline float downsample (float a, float b)
    {
        pd = (pd + N - 1) % N; put (dn, pd, a);
        pd = (pd + N - 1) % N; put (dn, pd, b);
        return fullFir (dn + pd);
    }
};

// Jiles-Atherton tape magnetisation (normalised: m = M/Ms, h = H/a), RK2 per sample
struct Hysteresis
{
    float m = 0.0f, hPrev = 0.0f;
    float alpha = 0.0255f, k = 0.08f, c = 0.85f;   // tuned for a biased, well-behaved tape
    void clear() { m = 0.0f; hPrev = 0.0f; }
    static inline float langevin (float x)
    {
        if (std::fabs (x) < 1.0e-3f) return x / 3.0f;
        return 1.0f / std::tanh (x) - 1.0f / x;
    }
    static inline float dLangevin (float x)
    {
        if (std::fabs (x) < 1.0e-3f) return 1.0f / 3.0f;
        const float s = std::sinh (x);
        return 1.0f / (x * x) - 1.0f / (s * s);
    }
    inline float slope (float h, float mm, float delta) const
    {
        const float q = h + alpha * mm;
        const float man = langevin (q);
        const float dman = dLangevin (q);
        const float diff = man - mm;
        const float dM = ((delta > 0.0f && diff > 0.0f) || (delta < 0.0f && diff < 0.0f)) ? 1.0f : 0.0f;
        float den1 = (1.0f - c) * delta * k - alpha * diff;
        if (std::fabs (den1) < 1.0e-4f) den1 = den1 < 0.0f ? -1.0e-4f : 1.0e-4f;
        float num = (1.0f - c) * dM * diff / den1 + c * dman;
        float den2 = 1.0f - c * alpha * dman;
        if (den2 < 1.0e-3f) den2 = 1.0e-3f;
        return num / den2;
    }
    inline float process (float h)
    {
        const float dhAll = h - hPrev;
        if (dhAll != 0.0f)
        {
            // big jumps (hot transients) are integrated in smaller steps: a single huge RK2 step could
            // overshoot past saturation and leave the tape stuck there (echoes would then go silent)
            const int nSub = std::min (16, 1 + (int) (std::fabs (dhAll) / 0.25f));
            const float dh = dhAll / (float) nSub;
            const float delta = dh > 0.0f ? 1.0f : -1.0f;
            float h0 = hPrev;
            for (int k = 0; k < nSub; ++k)
            {
                const float h1 = h0 + dh;
                const float s1 = slope (h0, m, delta);
                const float m1 = m + s1 * dh;
                const float s2 = slope (h1, m1, delta);
                m += 0.5f * (s1 + s2) * dh;
                if (! std::isfinite (m)) m = langevin (h1 + alpha * 0.0f);
                m = std::clamp (m, -1.0f, 1.0f);
                h0 = h1;
            }
        }
        // physically the magnetisation cannot sit beyond saturation: if it gets pinned there, let it relax
        if (std::fabs (m) > 0.995f) m += 0.002f * (langevin (h + alpha * m) - m);
        hPrev = h;
        return m;
    }
};

// ---------------------------------------------------------------- transport
// One tape loop shared by both tracks. x is the tape position (metres) at the record head.
struct Transport
{
    // geometry (estimates, see the research doc)
    static constexpr float v0 = 0.095f;          // m/s at the original fixed speed
    static constexpr float loopLen = 0.60f;      // m
    static constexpr float capstanR = 0.0084f, pinchR = 0.0056f;

    float fs = 48000.0f;
    double x = 0.0;          // tape position at the record head
    float speedCur = 1.0f;   // knob speed with motor inertia
    float spin = 1.0f;       // 0 = motor stopped, 1 = running
    float v = v0;            // instantaneous tape speed (m/s)
    float wowPh = 0.0f, pinchPh = 0.0f;
    float flutLP1 = 0.0f, flutLP2 = 0.0f;
    float drift = 0.0f, drift2 = 0.0f, jitter = 0.0f;
    float drag = 0.0f, dragTarget = 0.0f; int dragHold = 0;
    float dev = 0.0f;        // fractional speed deviation of this sample (wow, flutter, drag)
    Rng rng;

    void prepare (float sampleRate) { fs = sampleRate; reset(); }
    void reset() { x = 0.0; speedCur = 1.0f; spin = 1.0f; v = v0; wowPh = pinchPh = 0.0f; flutLP1 = flutLP2 = drift = drift2 = jitter = drag = dragTarget = 0.0f; dragHold = 0; }

    // speed modulation sources (Ornstein-Uhlenbeck noise with set spread and correlation time)
    OUNoise flutN, wowDrift, motorDrift, jitN;
    float wowLfo = 0.0f, setFs = -1.0f;
    float cCap = 0.0f, cSpinUp = 0.0f, cSpinDown = 0.0f, cDragIn = 0.0f, cDragOut = 0.0f;   // per-sample smoothing, set with the rate
    void setupNoise()
    {
        flutN.set (fs, 0.012f, 1.0f);      // ~13 Hz bandwidth: guides, bearings, capstan scrape
        wowDrift.set (fs, 0.9f, 1.0f);     // the slow wander of a worn pinch roller / stretched loop
        motorDrift.set (fs, 2.5f, 1.0f);   // motor speed drift
        jitN.set (fs, 0.06f, 1.0f);        // nervous motor regulation
        cCap = 1.0f - std::exp (-1.0f / (0.25f * fs));
        cSpinUp = 1.0f - std::exp (-1.0f / (0.35f * fs)); cSpinDown = 1.0f - std::exp (-1.0f / (0.7f * fs));
        cDragIn = 1.0f - std::exp (-1.0f / (0.05f * fs)); cDragOut = 1.0f - std::exp (-1.0f / (0.6f * fs));
        setFs = fs;
    }

    // advance one sample; returns the tape speed
    //   wowAmt 0..1   -> slow pitch wander up to ~2.4 % (seasick)
    //   flutAmt 0..1  -> fast flutter up to ~0.55 %
    //   instability   -> motor drift, nervous regulation and drag events (the loop catching)
    inline float tick (float speedTarget, bool power, float instability, float wowAmt = 0.0f, float flutAmt = 0.0f)
    {
        if (setFs != fs) setupNoise();
        speedCur += cCap * (speedTarget - speedCur);                              // capstan follows the knob
        spin += (power ? cSpinUp : cSpinDown) * ((power ? 1.0f : 0.0f) - spin);   // spin-up / spin-down
        const float base = v0 * speedCur * spin;

        // the Copicat's own wow: capstan and pinch-roller eccentricity, once per revolution
        wowPh += base / (2.0f * kPi * capstanR) / fs;   if (wowPh > 1.0f) wowPh -= 1.0f;
        pinchPh += base / (2.0f * kPi * pinchR) / fs;   if (pinchPh > 1.0f) pinchPh -= 1.0f;
        float mod = 0.0011f * std::sin (2.0f * kPi * wowPh) + 0.0005f * std::sin (2.0f * kPi * pinchPh + 1.3f);
        // its own flutter (~0.08 % rms)
        const float fl = flutN.step (rng.bi());
        mod += (0.0008f + 0.0055f * flutAmt) * fl;
        // a worn deck's wow: a slow, wandering cycle plus drift
        if (wowAmt > 0.0005f)
        {
            const float wd = wowDrift.step (rng.bi());
            wowLfo += (0.55f + 0.25f * wd) * std::max (0.2f, speedCur) / fs;  if (wowLfo > 1.0f) wowLfo -= 1.0f;
            mod += 0.024f * wowAmt * (0.7f * std::sin (2.0f * kPi * wowLfo + 0.8f * wd) + 0.3f * std::clamp (wd, -2.0f, 2.0f) * 0.5f);
        }
        // instability: worn motor, slipping capstan, dragging loop
        if (instability > 0.001f)
        {
            mod += instability * (0.004f * motorDrift.step (rng.bi()) + 0.0015f * jitN.step (rng.bi()));
            if (dragHold > 0) --dragHold;
            else if (rng.uni() < instability * 0.22f / fs)
            {
                dragTarget = -(0.02f + 0.06f * rng.uni()) * instability;
                dragHold = (int) ((0.08f + 0.25f * rng.uni()) * fs);
            }
            if (dragHold == 0) dragTarget = 0.0f;
            drag += (dragTarget < drag ? cDragIn : cDragOut) * (dragTarget - drag);
            mod += drag;
        }
        else { drag *= 0.999f; mod += drag; }
        v = std::max (0.0f, base * (1.0f + mod));
        dev = mod;
        x += (double) v / (double) fs;
        return v;
    }
};

// ---------------------------------------------------------------- the machine
class TapeEcho
{
public:
    struct Params
    {
        float input = 5.0f, swell = 3.0f, feedback = 3.0f, output = 5.0f;   // panel knobs 0..10 (swell = dry/wet)
        float speed = 1.0f;          // 0.5 .. 2 (x original)
        float instability = 0.0f;    // 0..1 (preset only)
        float thru = 0.0f;           // 0..1: the dry signal played back off the tape (preset only)
        // tape character (preset only)
        float wow = 0.0f;            // 0..1 slow pitch wander (up to ~2.4 %)
        float flutter = 0.0f;        // 0..1 fast flutter (up to ~0.55 %)
        float hiss = 0.0f;           // 0..1 tape noise floor
        float age = 0.0f;            // 0..1 worn tape / dirty heads: more head-to-tape spacing, thinner lows
        float dropouts = 0.0f;       // 0..1 damaged spots along the loop
        float pitch = 0.0f;          // PITCH dial: echoes transposed, semitones (-24..+24)
        float tone = 1.0f;           // 0..1 playback bandwidth (1 = the Copicat's own, 0 = ~2.5 kHz, like an old VHS track)
        bool heads[3] { true, false, false };
        bool power = true;
    };

    static constexpr float headDist[3] = { 0.019f, 0.057f, 0.095f };       // metres after the record head (0.2 / 0.6 / 1.0 s at 9.5 cm/s)
    // "through tape": the whole signal is recorded and played straight back off the tape, as if the reel had been
    // recorded on a steady deck and played on this worn one: it picks up the tape's saturation, loss, hiss and the
    // playback deck's wow and flutter (pitch), at a nominal 12 ms. The clean dry is delayed to match when blended.
    static constexpr float thruDelay = 0.012f;

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = (float) sampleRate;
        tr.prepare (fs);
        int n = 1;
        while (n < (int) (fs * 6.0f)) n <<= 1;
        cap = n; mask = n - 1;
        xs.assign ((size_t) n, 0.0);
        for (auto& t : track) t.m.assign ((size_t) n, 0.0f);
        wcount = 0;
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = chan[c];
            ch.hb.prepare(); ch.recAmp.prepare (2.0f * fs); ch.mixAmp.prepare (fs); ch.hys.clear();
            ch.mixLP.lp (1.0f / (2.0f * kPi * 120.0e3f * 100.0e-12f), fs);     // 13.3 kHz
            ch.mixHP.lp (1.0f / (2.0f * kPi * 47.0e3f * 1.0e-6f), fs);         // 3.4 Hz coupling
            ch.pbHP.lp (55.0f, fs);                                           // playback EQ low turnover
            ch.pbLP.lp (10300.0f, fs);                                        // 33k || 470p
            ch.outLP.lp (1.0f / (2.0f * kPi * 47.0e3f * 100.0e-12f), fs);     // 34 kHz
            ch.recHP.lp (8.0f, fs);
            for (auto& h : ch.loss) h.clear();
            for (auto& h : ch.bump) h.clear();
            ch.thruLoss.clear(); ch.thruBump.clear();
            ch.thruHP.lp (25.0f, fs);                                         // keep the low end of the whole signal
            ch.thruLP.lp (10300.0f, fs);
            ch.toneA.clear(); ch.toneB.clear(); ch.thruToneA.clear(); ch.thruToneB.clear();
            for (auto& d : ch.dropLP) { d.lp (1800.0f, fs); d.clear(); }
            ch.shift.prepare (fs);
        }
        thruSm = 0.0f;
        for (int i = 0; i < 3; ++i) { headGain[i] = 0.0f; headDelay[i] = 0; headOn[i] = false; dip[i] = 1.0f; lastLoop[i] = 0; }
        for (auto& r : readIdx) r = 0;
        sm = Smooth {};
        smInit = false;
        pwr = 1.0f;
        lossSpeed = -1.0f; lossAge = -1.0f; toneSet = -1.0f; ageHP = -1.0f; lossV = Transport::v0;
        drops = DropoutMap {};
        hissRng.s = 0xC0FFEE11u;
    }

    void reset()
    {
        std::fill (xs.begin(), xs.end(), 0.0);
        for (auto& t : track) std::fill (t.m.begin(), t.m.end(), 0.0f);
        wcount = 0;
        tr.reset();
        for (auto& ch : chan) { ch.hb.clear(); ch.hys.clear(); ch.mixLP.clear(); ch.mixHP.clear(); ch.pbHP.clear(); ch.pbLP.clear(); ch.outLP.clear(); ch.recHP.clear();
                                for (auto& h : ch.loss) h.clear(); for (auto& h : ch.bump) h.clear(); ch.fbState = 0.0f;
                                ch.thruLoss.clear(); ch.thruBump.clear(); ch.thruHP.clear(); ch.thruLP.clear(); ch.dryLine.fill (0.0f);
                                ch.toneA.clear(); ch.toneB.clear(); ch.thruToneA.clear(); ch.thruToneB.clear(); for (auto& d : ch.dropLP) d.clear(); ch.shift.clear(); }
        tauT = thruDelay;
        for (auto& r : readIdx) r = 0;
    }

    // ---- UI feedback (read from the editor thread)
    std::atomic<double> uiTapePos { 0.0 };      // metres
    std::atomic<float>  uiSpeed { 1.0f };       // tape speed / original
    std::atomic<float>  uiPlayLevel { 0.0f };

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const Params& p)
    {
        const float* in[2] = { inL, inR };
        float* out[2] = { outL, outR };
        if (! smInit) { sm.set (p); smInit = true; }
        float peak = 0.0f;
        int done = 0;
        while (done < n)
        {
            const int len = std::min (32, n - done);
            // per-chunk: head losses follow the actual tape speed and the head/tape wear (Wallace spacing,
            // coating thickness and gap losses, see TapeChar.h); head bump scales with speed
            // the losses follow the running speed (smoothed: wow and flutter do not redesign them)
            lossV += (1.0f - std::exp (-(float) len / (0.04f * fs))) * (tr.v - lossV);
            const float vr = std::max (0.05f, lossV / Transport::v0);
            const float ageNow = std::clamp (p.age, 0.0f, 1.0f);
            if (std::fabs (vr - lossSpeed) > 0.012f * std::max (0.3f, lossSpeed) || std::fabs (ageNow - lossAge) > 0.01f)
            {
                lossSpeed = vr; lossAge = ageNow;
                const float v = Transport::v0 * vr;
                const float spacing = 1.0e-6f + 4.5e-6f * ageNow;           // worn tape, dirty heads: more spacing
                for (int h = 0; h < 3; ++h)
                {
                    chan[0].loss[h].design (fs, v, spacing, kCoat, kGap[h], 0.55f, Transport::v0);
                    chan[1].loss[h].copyFrom (chan[0].loss[h]);
                }
                chan[0].thruLoss.design (fs, v, spacing * 0.8f, kCoat, kGap[3], 0.9f, Transport::v0);
                chan[1].thruLoss.copyFrom (chan[0].thruLoss);
                for (auto& ch : chan)
                {
                    for (int h = 0; h < 3; ++h) ch.bump[h].peak (72.0f * vr, 1.1f, 2.0f, fs);
                    ch.thruBump.peak (72.0f * vr, 1.1f, 2.0f, fs);
                }
            }
            if (std::fabs (ageNow - ageHP) > 0.01f)
            {   // old tape loses its lows as well (and the playback preamp's turnover feels higher)
                ageHP = ageNow;
                for (auto& ch : chan) { ch.pbHP.lp (55.0f + 140.0f * ageNow, fs); ch.thruHP.lp (25.0f + 120.0f * ageNow, fs); }
            }
            const float toneNow = std::clamp (p.tone, 0.0f, 1.0f);
            if (std::fabs (toneNow - toneSet) > 0.005f)
            {
                toneSet = toneNow;
                const float fc = std::min (0.45f * fs, 2500.0f * std::pow (8.0f, toneNow));
                for (auto& ch : chan)
                {
                    ch.toneA.lowpass (fc, 0.54f, fs); ch.toneB.lowpass (fc * 1.08f, 1.31f, fs);
                    ch.thruToneA.lowpass (fc, 0.54f, fs); ch.thruToneB.lowpass (fc * 1.08f, 1.31f, fs);
                }
            }
            drops.build (p.dropouts, Transport::loopLen, 0xD12A5EEDu);
            const bool toneOn = toneNow < 0.97f;
            const float hissLvl = 0.0009f * (1.0f + 16.0f * p.hiss * p.hiss + 3.0f * ageNow);
            const auto smT = Smooth::targets (p);
            const float smC = Smooth::coef (fs);
            const float cPwr = 1.0f - std::exp (-1.0f / (0.03f * fs));
            const float cDip = 1.0f - std::exp (-1.0f / (0.006f * fs));
            const float cThru = 1.0f - std::exp (-1.0f / (0.03f * fs));
            for (int i = 0; i < len; ++i)
            {
                const int s = done + i;
                sm.step (smT, smC);
                // transport
                const float v = tr.tick (sm.speed, p.power, p.instability, p.wow, p.flutter);
                const float vr2 = v / Transport::v0;
                const float gv = std::clamp (vr2 / 0.3f, 0.0f, 1.0f);
                pwr += cPwr * ((p.power ? 1.0f : 0.0f) - pwr);

                // head buttons: solenoid drops the head (~45 ms), spring lifts it
                for (int h = 0; h < 3; ++h)
                {
                    if (p.heads[h] != headOn[h]) { headOn[h] = p.heads[h]; headDelay[h] = headOn[h] ? (int) (0.045f * fs) : (int) (0.012f * fs); }
                    if (headDelay[h] > 0) --headDelay[h];
                    else
                    {
                        const float tgt = headOn[h] ? 1.0f : 0.0f;
                        const float rate = 1.0f / ((headOn[h] ? 0.025f : 0.03f) * fs);
                        headGain[h] = tgt > headGain[h] ? std::min (tgt, headGain[h] + rate) : std::max (tgt, headGain[h] - rate);
                    }
                    // splice crossing this head
                    const double under = tr.x - (double) headDist[h];
                    const int64_t loopNo = (int64_t) std::floor (under / (double) Transport::loopLen);
                    if (loopNo != lastLoop[h]) { lastLoop[h] = loopNo; if (wcount > cap / 4) dip[h] = 0.55f; }
                    dip[h] += (1.0f - dip[h]) * cDip;
                }

                const double xNow = tr.x;
                thruSm += cThru * (std::clamp (p.thru, 0.0f, 1.0f) - thruSm);
                float thruSig[2] {};
                const bool thruOn = thruSm > 0.0005f;
                if (thruOn)
                {   // as if the reel had been recorded on a steady deck and played back on this one: the
                    // playback deck's speed deviation becomes pitch (delay follows the integral of it)
                    const float d = tr.dev;
                    tauT += (-d - (tauT - thruDelay) / 0.8f) / fs;
                    tauT = std::clamp (tauT, thruDelay - 0.06f, thruDelay + 0.06f);
                    const float tau = thruDelay + 0.0105f * std::tanh ((tauT - thruDelay) / 0.0105f);
                    const double pos = (double) wcount - (double) tau * fs;
                    const int64_t i0 = (int64_t) std::floor (pos);
                    if (i0 - 1 > wcount - cap + 4 && i0 + 2 < wcount)
                    {
                        const float f = (float) (pos - (double) i0);
                        for (int c = 0; c < 2; ++c)
                        {
                            const auto& b = track[c].m;
                            const float xm1 = b[(size_t) ((i0 - 1) & mask)], a0 = b[(size_t) (i0 & mask)],
                                        a1 = b[(size_t) ((i0 + 1) & mask)], a2 = b[(size_t) ((i0 + 2) & mask)];
                            const float c1 = 0.5f * (a1 - xm1);
                            const float c2 = xm1 - 2.5f * a0 + 2.0f * a1 - 0.5f * a2;
                            const float c3 = 0.5f * (a2 - xm1) + 1.5f * (a0 - a1);
                            thruSig[c] = ((c3 * f + c2) * f + c1) * f + a0;
                        }
                    }
                }
                else tauT = thruDelay;
                float headSig[2][3] {}, headDrop[3] { 1.0f, 1.0f, 1.0f };
                for (int h = 0; h < 3; ++h)
                {
                    float m0, m1;
                    if (headGain[h] > 0.0f && readHead (h, xNow - (double) headDist[h], m0, m1))
                    { headSig[0][h] = m0; headSig[1][h] = m1; headDrop[h] = drops.at (xNow - (double) headDist[h]); }
                }
                const float thruDrop = drops.at (xNow - 0.002);

                for (int c = 0; c < 2; ++c)
                {
                    auto& ch = chan[c];
                    // ---- playback heads -> preamp
                    float pb = 0.0f;
                    for (int h = 0; h < 3; ++h)
                    {
                        float y = ch.bump[h].process (ch.loss[h].process (headSig[c][h]));
                        if (headDrop[h] < 0.999f)
                        {   // a damaged spot: level falls and the top end goes first
                            const float lp = ch.dropLP[h].processLP (y);
                            y = headDrop[h] * (headDrop[h] * y + (1.0f - headDrop[h]) * lp);
                        }
                        else ch.dropLP[h].processLP (y);
                        const float g = headGain[h] * dip[h];
                        if (g > 0.0f) y += g * hissRng.bi() * hissLvl * gv;   // tape hiss under an engaged head
                        pb += g * y;
                    }
                    pb *= gv;
                    pb = ch.pbLP.processLP (ch.pbHP.processHP (pb));
                    if (toneOn) pb = ch.toneB.process (ch.toneA.process (pb));
                    const float vPb = pb * kPbScale;                              // volts at the preamp output (~90 mV nominal)

                    // ---- input stage: INPUT pot + 741 mixer
                    float vMix = in[c][s] * kInVolts * sm.inGain;
                    vMix = ch.mixHP.processHP (ch.mixLP.processLP (vMix));
                    vMix = ch.mixAmp.process (vMix);

                    // ---- record amp: mixer + FEEDBACK injection, 2x oversampled nonlinear part
                    const float fbInj = vPb * 0.511f * sm.fbGain;
                    const float recIn = (vMix * pwr + fbInj) * kRecGain;
                    float u0, u1;
                    ch.hb.upsample (recIn, u0, u1);
                    const float m0 = ch.hys.process (ch.recAmp.process (u0) * kHScale);
                    const float m1 = ch.hys.process (ch.recAmp.process (u1) * kHScale);
                    float mRec = ch.hb.downsample (m0, m1);
                    mRec = ch.recHP.processHP (mRec);
                    track[c].m[(size_t) (wcount & mask)] = mRec;

                    // ---- output amp: dry (27k) + echo via SWELL (10k pot + 10k) into 47k || 100p
                    const float vEcho = ch.shift.run (vPb * 2.35f * kEchoNorm, p.pitch) * sm.swellGain;
                    float vDry = vMix * 1.74f;
                    // clean dry delayed to line up with the tape path whenever through-tape is in use
                    ch.dryLine[(size_t) (wcount & 2047)] = vDry;
                    const float dl = std::clamp (thruSm * 8.0f, 0.0f, 1.0f);
                    if (dl > 0.0f)
                    {
                        const int dd = (int) std::lround (thruDelay * fs) + HeadLoss::kDelay;
                        vDry = (1.0f - dl) * vDry + dl * ch.dryLine[(size_t) ((wcount - dd) & 2047)];
                    }
                    if (thruOn)
                    {   // the whole signal off the tape: same playback chain as an echo head, levelled to the dry path
                        float y = ch.thruBump.process (ch.thruLoss.process (thruSig[c]));
                        if (thruDrop < 0.999f)
                        {
                            const float lp = ch.dropLP[3].processLP (y);
                            y = thruDrop * (thruDrop * y + (1.0f - thruDrop) * lp);
                        }
                        else ch.dropLP[3].processLP (y);
                        y += hissRng.bi() * hissLvl * gv;
                        y = ch.thruLP.processLP (ch.thruHP.processHP (y * gv));
                        if (toneOn) y = ch.thruToneB.process (ch.thruToneA.process (y));
                        const float vThru = y * kPbScale * kThruLevel * 1.74f;
                        vDry = (1.0f - thruSm) * vDry + thruSm * vThru;
                    }
                    const float vOut = ch.outLP.processLP (vDry * sm.dryGain + vEcho);
                    const float yUnit = vOut * kOutScale * sm.outGain;
                    const float yEcho = vEcho * kOutScale * sm.outGain;
                    // power off: clean bypass for the dry signal, echoes glide out with the tape
                    out[c][s] = pwr * yUnit + (1.0f - pwr) * (in[c][s] + yEcho);
                    peak = std::max (peak, std::fabs (vPb));
                }
                xs[(size_t) (wcount & mask)] = xNow;
                ++wcount;
            }
            done += len;
        }
        uiTapePos.store (tr.x);
        uiSpeed.store (tr.v / Transport::v0);
        uiPlayLevel.store (peak);
    }

    float currentSpeed() const { return tr.v / Transport::v0; }

private:
    // read tape track at position xt for both tracks (cubic Hermite between written samples)
    inline bool readHead (int h, double xt, float& out0, float& out1)
    {
        if (wcount < 4) return false;
        int64_t& r = readIdx[h];
        const int64_t oldest = wcount - cap + 4;
        if (r < oldest) r = oldest;
        if (xs[(size_t) (r & mask)] > xt)
        {   // target older than the read pointer (speed reversal never happens; only after reset)
            if (r <= oldest) return false;
            while (r > oldest && xs[(size_t) (r & mask)] > xt) --r;
            if (xs[(size_t) (r & mask)] > xt) return false;
        }
        while (r + 2 < wcount && xs[(size_t) ((r + 1) & mask)] <= xt) ++r;
        if (r + 2 >= wcount) return false;
        const double x0 = xs[(size_t) (r & mask)], x1 = xs[(size_t) ((r + 1) & mask)];
        const double dx = x1 - x0;
        const float f = dx > 1.0e-12 ? (float) std::clamp ((xt - x0) / dx, 0.0, 1.0) : 0.0f;
        const int64_t im1 = std::max (oldest, r - 1);
        auto herm = [&] (const std::vector<float>& b)
        {
            const float xm1 = b[(size_t) (im1 & mask)], a0 = b[(size_t) (r & mask)],
                        a1 = b[(size_t) ((r + 1) & mask)], a2 = b[(size_t) ((r + 2) & mask)];
            const float c1 = 0.5f * (a1 - xm1);
            const float c2 = xm1 - 2.5f * a0 + 2.0f * a1 - 0.5f * a2;
            const float c3 = 0.5f * (a2 - xm1) + 1.5f * (a0 - a1);
            return ((c3 * f + c2) * f + c1) * f + a0;
        };
        out0 = herm (track[0].m); out1 = herm (track[1].m);
        return true;
    }

    // knob smoothing + tapers (pots on the IC300: 250k gain, 10k log Swell, 10k Feedback)
    struct Smooth
    {
        float inGain = 1.0f, swellGain = 0.1f, dryGain = 1.0f, fbGain = 0.3f, outGain = 1.0f, speed = 1.0f;
        static float dbKnob (float k, float dbAtMax)   // 0 -> off, 5 -> 0 dB, 10 -> dbAtMax
        {
            if (k <= 0.0f) return 0.0f;
            const float db = k >= 5.0f ? (k - 5.0f) / 5.0f * dbAtMax : -(5.0f - k) / 5.0f * 30.0f;
            const float g = std::pow (10.0f, db / 20.0f);
            return k < 0.6f ? g * (k / 0.6f) : g;
        }
        // SWELL is a wet/dry dial: 0 = all dry, 10 = echo only. Equal-power law (sin/cos), so the overall loudness
        // stays steady through the sweep; the echo is levelled so that "all wet" sits at the dry level.
        static float wetLaw (float k) { const float t = std::clamp (k / 10.0f, 0.0f, 1.0f); return std::sin (t * 1.5707963f); }
        static float dryLaw (float k) { const float t = std::clamp (k / 10.0f, 0.0f, 1.0f); return std::cos (t * 1.5707963f); }
        static float loopTaper (float k)
        {   // loop gain per repeat: long trails from the middle of the knob, runaway only near the top
            const float t = std::clamp (k, 0.0f, 10.0f);
            if (t <= 5.0f) return 0.86f * std::pow (t / 5.0f, 1.1f);
            if (t <= 8.5f) return 0.86f + 0.14f * std::pow ((t - 5.0f) / 3.5f, 0.9f);
            return 1.0f + 0.35f * std::pow ((t - 8.5f) / 1.5f, 1.2f);
        }
        void set (const Params& p)
        {
            inGain = dbKnob (p.input, 18.0f); swellGain = wetLaw (p.swell); dryGain = dryLaw (p.swell); fbGain = loopTaper (p.feedback);
            outGain = dbKnob (p.output, 12.0f); speed = p.speed;
        }
        struct Targets { float in, swell, dry, fb, out, speed; };
        static Targets targets (const Params& p)   // the knob laws, worked out once per block
        {
            return { dbKnob (p.input, 18.0f), wetLaw (p.swell), dryLaw (p.swell), loopTaper (p.feedback), dbKnob (p.output, 12.0f), p.speed };
        }
        static float coef (float fs) { return 1.0f - std::exp (-1.0f / (0.02f * fs)); }
        inline void step (const Targets& t, float c)
        {
            inGain += c * (t.in - inGain);
            swellGain += c * (t.swell - swellGain);
            dryGain += c * (t.dry - dryGain);
            fbGain += c * (t.fb - fbGain);
            outGain += c * (t.out - outGain);
            speed = t.speed;
        }
    };

    // calibration (volts): -18 dBFS rms in at INPUT 5 -> 46 mV at the mixer -> 1.7 V rms record
    static constexpr float kInVolts = 0.365f;                  // V per unit sample at 0 dB INPUT
    static constexpr float kRecGain = 37.33f;                  // 560k / 15k
    static constexpr float kHScale = 0.5f;                     // record amp volts -> normalised H
    static constexpr float kPbScale = 0.090f / 0.275f;         // tape M (~0.275 rms nominal) -> 90 mV
    static constexpr float kOutScale = 1.0f / (0.365f * 1.74f); // dry path at unity
    static constexpr float kThruLevel = 0.046f / 0.090f;
    static constexpr float kEchoNorm = 0.389f;                  // first echo at full wet = dry level (measured)

    struct Track { std::vector<float> m; } track[2];
    struct Chan
    {
        HalfBand2x hb; Op741 recAmp, mixAmp; Hysteresis hys;
        OnePole mixLP, mixHP, pbHP, pbLP, outLP, recHP;
        HeadLoss loss[3]; Biquad bump[3];
        HeadLoss thruLoss; Biquad thruBump;
        OnePole thruHP, thruLP;
        Biquad toneA, toneB, thruToneA, thruToneB;      // playback bandwidth (VHS / cassette tracks)
        OnePole dropLP[4];                              // a dropout also loses top end
        EchoPitch shift;                                // PITCH dial
        std::array<float, 2048> dryLine {};
        float fbState = 0.0f;
    } chan[2];
    std::vector<double> xs;
    int64_t wcount = 0, readIdx[4] {};
    int cap = 1, mask = 0;
    float fs = 48000.0f;
    Transport tr;
    float headGain[3] {}, dip[3] { 1, 1, 1 };
    int headDelay[3] {};
    bool headOn[3] {};
    int64_t lastLoop[3] {};
    Smooth sm; bool smInit = false;
    float pwr = 1.0f, lossSpeed = -1.0f, thruSm = 0.0f;
    float tauT = thruDelay, lossV = Transport::v0;
    float lossAge = -1.0f, toneSet = -1.0f, ageHP = -1.0f;
    DropoutMap drops;
    Rng hissRng;
    // head geometry (m): gap lengths of the three echo heads and the monitor head; tape coating depth
    static constexpr float kGap[4] = { 3.0e-6f, 3.3e-6f, 3.6e-6f, 2.2e-6f };
    static constexpr float kCoat = 4.0e-6f;
};
} // namespace kc
