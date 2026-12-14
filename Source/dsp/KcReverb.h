#pragma once
// ============================================================================
//  Knightcat — reverb engine (our own code, written for Knightcat)
//
//  Three structures, chosen per reverb entry (ReverbList.h):
//
//  ROOMS / CHAMBERS / HALLS / AMBIENT — a 16-line feedback delay network
//     predelay -> early reflections (sparse multitap, its own pattern per side)
//              -> input diffuser: 4 stages of (16 short delays, 16-point Hadamard, polarity flips),
//                 lossless, so the colour of the source is kept while the echo density explodes
//              -> 16 modulated delay lines (lengths spread exponentially, never commensurate),
//                 a Householder reflection as the feedback matrix (lossless, every line feeds
//                 every line), and a 3-band decay in every line: low / mid / high reverb times
//                 set from the entry's RT60 so the tail darkens naturally like a real space.
//     References for the ideas: Jot & Chaigne (FDN with frequency-dependent decay), Gerzon
//     (orthogonal feedback matrices), Smith (Householder FDN), Luff (diffuser built from
//     delays + Hadamard), Moorer (early reflections ahead of the late field).
//
//  PLATES — a figure-eight allpass tank (the topology described in Dattorro, "Effect Design
//     Part 1", 1997): 4 input allpass diffusers, two cross-coupled branches of modulated
//     allpass -> delay -> 3-band damping -> allpass -> delay, stereo taken from 7 taps per side.
//
//  SPRINGS — dispersive waveguide loops (after Välimäki, Parker & Abel's spring reverb
//     studies): each spring is a delay loop holding a long chain of first-order allpasses,
//     so high frequencies arrive later than low ones — the "boing" chirp — with its own
//     length, damping and a little tension wobble; three springs make the stereo tank.
//
//  Options per entry: shimmer (grain pitch shifter in the feedback path), a gate (hold +
//  release keyed by the input), reverse (the tail played backwards in overlapping windows),
//  lo-fi (bandwidth, sample-rate and bit reduction), loop drive (soft saturation in the tank).
// ============================================================================
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace kcr
{
static constexpr float kPi = 3.14159265358979f;

struct Rand
{
    uint32_t s = 0x9E3779B9u;
    explicit Rand (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // 0..1
    inline float bi() { return 2.0f * uni() - 1.0f; }
};

struct Line
{
    std::vector<float> b; int mask = 0, w = 0;
    void alloc (int n) { int c = 1; while (c < n + 4) c <<= 1; b.assign ((size_t) c, 0.0f); mask = c - 1; w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    inline void push (float x) { b[(size_t) w] = x; w = (w + 1) & mask; }
    inline float at (int d) const { return b[(size_t) ((w - 1 - d) & mask)]; }     // d = 0: newest
    inline float frac (float d) const
    {   // 4-point Hermite, d >= 1
        const int i = (int) d; const float f = d - (float) i;
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
};

struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void lp (float fc, float fs) { a = std::exp (-2.0f * kPi * std::min (fc, 0.49f * fs) / fs); }
    inline float lpf (float x) { z = x + a * (z - x); return z; }
    void clear() { z = 0.0f; }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (int type, float fc, float q, float fs)
    {
        fc = std::clamp (fc, 5.0f, 0.47f * fs);
        const float w = 2.0f * kPi * fc / fs, c = std::cos (w), al = std::sin (w) / (2.0f * q), a0 = 1.0f + al;
        if (type == 0) { b0 = (1 - c) * 0.5f / a0; b1 = (1 - c) / a0; b2 = b0; }          // low-pass
        else          { b0 = (1 + c) * 0.5f / a0; b1 = -(1 + c) / a0; b2 = b0; }          // high-pass
        a1 = -2.0f * c / a0; a2 = (1.0f - al) / a0;
    }
    void bypass() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    inline float run (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void clear() { z1 = z2 = 0.0f; }
};

// 3-band decay: split with two one-pole low-passes (perfect reconstruction), weight each band
struct Decay3
{
    OnePole lo, hi; float gL = 0, gM = 0, gH = 0;
    inline float run (float x) { const float l = lo.lpf (x), h = hi.lpf (x); return gL * l + gM * (h - l) + gH * (x - h); }
    void clear() { lo.clear(); hi.clear(); }
};

struct Allpass
{   // Schroeder allpass around a delay line: y = -g x + d,  d.in = x + g y
    Line l; int d = 1; float g = 0.5f;
    inline float run (float x) { const float v = l.at (d - 1); const float in = x + g * v; l.push (in); return v - g * in; }
    inline float runMod (float x, float dm) { const float v = l.frac (std::max (1.0f, dm - 1.0f)); const float in = x + g * v; l.push (in); return v - g * in; }
};

struct Lfo
{
    float ph = 0.0f, inc = 0.0f, drift = 0.0f;
    inline float tick (Rand& r)
    {
        drift += 0.0005f * (r.bi() * 0.6f - drift * 0.02f);
        ph += inc * (1.0f + 0.15f * drift); if (ph >= 1.0f) ph -= 1.0f;
        return std::sin (2.0f * kPi * ph);
    }
};

// grain pitch shifter: two read heads sweep a short window in opposite phase, sin^2 windows sum to 1
struct PitchShift
{
    Line l; float ph = 0.0f, win = 2400.0f, ratio = 2.0f;
    void prepare (float fs) { win = 0.07f * fs; l.alloc ((int) (win * 2.2f) + 8); ph = 0.0f; }
    void setRatio (float r) { ratio = r; }
    inline float run (float x)
    {
        l.push (x);
        ph += (ratio - 1.0f) / win; while (ph >= 1.0f) ph -= 1.0f; while (ph < 0.0f) ph += 1.0f;
        float y = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            float p = ph + 0.5f * (float) k; if (p >= 1.0f) p -= 1.0f;
            const float d = 2.0f + (1.0f - p) * win;
            const float wv = std::sin (kPi * p);
            y += wv * wv * l.frac (d);
        }
        return y;
    }
};

// 16-point Hadamard (fast Walsh-Hadamard, orthonormal)
inline void hadamard16 (float* x)
{
    for (int h = 1; h < 16; h <<= 1)
        for (int i = 0; i < 16; i += h << 1)
            for (int j = i; j < i + h; ++j) { const float a = x[j], b = x[j + h]; x[j] = a + b; x[j + h] = a - b; }
    for (int i = 0; i < 16; ++i) x[i] *= 0.25f;
}

// ---------------------------------------------------------------------------- entry description
struct Spec
{
    int algo = 0;            // 0 network (rooms, halls, ambient), 1 plate, 2 spring
    float rt = 1.5f;         // mid reverb time (s)
    float size = 1.0f;       // geometry scale
    float pre = 10.0f;       // predelay (ms)
    float lowMul = 1.0f, highMul = 0.5f;     // low / high band reverb time relative to mid
    float xLow = 350.0f, xHigh = 4500.0f;    // band edges (Hz)
    float diff = 0.8f;       // input diffusion 0..1
    float er = 0.5f, erSize = 30.0f, late = 1.0f;  // early level, early spread (ms), late level
    float mod = 0.25f, modRate = 0.6f;       // line modulation depth (ms) and rate (Hz)
    float lowCut = 60.0f, highCut = 16000.0f, width = 1.0f;
    float shimmer = 0.0f, shimPitch = 12.0f; // shimmer amount 0..1, interval (semitones)
    float gate = 0.0f;       // gate hold (s), 0 = off
    float reverse = 0.0f;    // reverse window (s), 0 = off
    float lofi = 0.0f;       // 0..1
    float drive = 0.0f;      // tank saturation 0..1
};

// ============================================================================ the engine
class Engine
{
public:
    void prepare (float sampleRate)
    {
        fs = sampleRate;
        const float kMaxSize = 2.6f;
        pre.alloc ((int) (0.6f * fs)); preR.alloc ((int) (0.6f * fs));
        setSampleRateDependent();
        for (int c = 0; c < 2; ++c) erLine[c].alloc ((int) (0.2f * fs));
        for (int s = 0; s < 4; ++s) for (int i = 0; i < 16; ++i) dif[s][i].alloc ((int) (0.09f * kMaxSize * fs));
        for (int i = 0; i < 16; ++i) fdn[i].alloc ((int) ((0.17f * kMaxSize + 0.012f) * fs));
        // plate
        const float ps = fs / 29761.0f * kMaxSize;
        for (int i = 0; i < 4; ++i) pIn[i].l.alloc ((int) (400 * ps) + 8);
        for (int k = 0; k < 2; ++k)
        {
            pAp1[k].l.alloc ((int) (950 * ps) + 64); pAp2[k].l.alloc ((int) (2700 * ps) + 8);
            pD1[k].alloc ((int) (4500 * ps) + 8); pD2[k].alloc ((int) (3800 * ps) + 8);
        }
        // springs
        for (int k = 0; k < 3; ++k) sp[k].loop.alloc ((int) (0.12f * fs));
        for (int c = 0; c < 2; ++c) { shim[c].prepare (fs); rev[c].alloc ((int) (2.0f * fs)); }
        clear();
    }

    void clear()
    {
        pre.clear(); preR.clear(); for (auto& l : erLine) l.clear();
        for (auto& s : dif) for (auto& l : s) l.clear();
        for (auto& l : fdn) l.clear();
        for (auto& d : dec) d.clear();
        for (auto& a : pIn) a.l.clear();
        for (int k = 0; k < 2; ++k) { pAp1[k].l.clear(); pAp2[k].l.clear(); pD1[k].clear(); pD2[k].clear(); pDec[k].clear(); pFb[k] = 0.0f; }
        pBw.clear();
        for (auto& s : sp) { s.loop.clear(); for (auto& z : s.ax) z.fill (0.0f); for (auto& z : s.ay) z.fill (0.0f); s.lp.clear(); s.hp.clear(); s.fb = 0.0f; }
        apK = std::clamp ((int) std::lround (fs / 14000.0f), 1, 32); apW = 0;
        for (int c = 0; c < 2; ++c)
        {
            shim[c].l.clear(); shimHP[c].clear(); shimLP[c].clear(); rev[c].clear();
            outHP[c].clear(); outLP[c].clear(); erLP[c].clear(); lfLP[c].clear(); lfHP[c].clear(); lofiHold[c] = 0.0f;
        }
        for (auto& f : fdnOut) f = 0.0f;
        shimFb[0] = shimFb[1] = 0.0f; gateEnv = 0.0f; gateG = 0.0f; gateHold = 0; revPh = 0.0f; lofiPh = 0.0f;
    }

    // set everything (structure + continuous); timeMul / sizeMul are the panel's TIME and SIZE
    void configure (const Spec& s, float timeMul, float sizeMul)
    {
        sp0 = s;
        const float size = std::clamp (s.size * sizeMul, 0.2f, 2.6f);
        curSize = size;
        Rand r (0x51ED27u + (uint32_t) (s.algo * 977) + (uint32_t) (s.size * 1000.0f));
        preD = std::clamp (s.pre * (0.6f + 0.4f * sizeMul) * 0.001f * fs, 1.0f, 0.58f * fs);

        // early reflections: 18 taps per side, denser towards the end, alternating polarity
        for (int c = 0; c < 2; ++c)
        {
            Rand rr (0xE41u + (uint32_t) c * 7919u + (uint32_t) (s.erSize * 10.0f));
            const float span = std::clamp (s.erSize * std::sqrt (sizeMul), 2.0f, 190.0f) * 0.001f * fs;
            float tot = 0.0f;
            for (int k = 0; k < kEr; ++k)
            {
                const float t = std::pow ((k + 0.3f + 0.6f * rr.uni()) / (float) kEr, 1.35f);
                erT[c][k] = std::max (1, (int) (t * span));
                erG[c][k] = (0.35f + 0.65f * rr.uni()) * (1.0f - 0.65f * t) * ((rr.next() & 1u) ? 1.0f : -1.0f);
                tot += erG[c][k] * erG[c][k];
            }
            const float nrm = 1.0f / std::sqrt (std::max (tot, 1.0e-4f));
            for (int k = 0; k < kEr; ++k) erG[c][k] *= nrm;
            erLP[c].lp (std::min (9000.0f, 3000.0f + 0.6f * s.highCut), fs);
        }

        if (s.algo == 0)
        {   // network geometry
            for (int st = 0; st < 4; ++st)
            {
                for (int i = 0; i < 16; ++i) difP[st][i] = i;
                const float stageMs = (6.0f + 14.0f * s.diff) * std::pow (1.55f, (float) st) * size;
                for (int i = 0; i < 16; ++i)
                {
                    difD[st][i] = std::max (1, (int) ((0.08f + 0.92f * ((i + r.uni()) / 16.0f)) * stageMs * 0.001f * fs));
                    difF[st][i] = (r.next() & 1u) ? 1.0f : -1.0f;
                }
                // shuffle the channel order between stages
                for (int i = 15; i > 0; --i) { const int j = (int) (r.uni() * (float) (i + 1)) % (i + 1); std::swap (difP[st][i], difP[st][j]); }
            }
            const float dMin = 0.028f * size, dMax = 0.105f * size;
            for (int i = 0; i < 16; ++i)
            {
                const float t = (i + 0.15f + 0.7f * r.uni()) / 16.0f;
                lineD[i] = std::max (16.0f, dMin * std::pow (dMax / dMin, t) * fs);
                lfo[i].inc = s.modRate * (0.55f + 0.9f * r.uni()) / fs;
                lfo[i].ph = r.uni();
                modDepth[i] = s.mod * 0.001f * fs * (0.5f + 0.5f * r.uni());
            }
            // stereo pickups: two orthogonal sign patterns
            for (int i = 0; i < 16; ++i) { outSL[i] = (i & 1) ? -1.0f : 1.0f; outSR[i] = ((i >> 1) & 1) ? -1.0f : 1.0f; }
        }
        else if (s.algo == 1)
        {
            const float k = fs / 29761.0f * size;
            const int inLen[4] = { 142, 107, 379, 277 };
            const float inG[4] = { 0.75f, 0.75f, 0.625f, 0.625f };
            for (int i = 0; i < 4; ++i) { pIn[i].d = std::max (2, (int) (inLen[i] * k)); pIn[i].g = inG[i] * (0.55f + 0.45f * s.diff); }
            const int ap1[2] = { 672, 908 }, d1[2] = { 4453, 4217 }, ap2[2] = { 1800, 2656 }, d2[2] = { 3720, 3163 };
            for (int b = 0; b < 2; ++b)
            {
                pAp1[b].d = (int) (ap1[b] * k); pAp1[b].g = -0.7f;
                pAp2[b].d = (int) (ap2[b] * k); pAp2[b].g = 0.5f;
                pD1L[b] = (int) (d1[b] * k); pD2L[b] = (int) (d2[b] * k);
                pLfo[b].inc = s.modRate * (b ? 1.13f : 0.87f) / fs; pLfo[b].ph = b ? 0.25f : 0.0f;
            }
            pModD = std::min (s.mod * 0.001f * fs, 0.9f * (float) pAp1[0].d);
            // output taps (positions from the paper, scaled)
            const int tL[7] = { 266, 2974, 1913, 1996, 1990, 187, 1066 }, tR[7] = { 353, 3627, 1228, 2673, 2111, 335, 121 };
            for (int i = 0; i < 7; ++i) { pTL[i] = std::max (1, (int) (tL[i] * k)); pTR[i] = std::max (1, (int) (tR[i] * k)); }
            pBw.lp (std::min (0.45f * fs, s.highCut * 1.2f), fs);
        }
        else
        {   // springs: lengths in ms, spread so the three never line up
            const float lens[3] = { 31.0f, 37.7f, 44.9f };
            for (int k = 0; k < 3; ++k)
            {
                auto& q = sp[k];
                q.len = lens[k] * size * 0.001f * fs;
                q.a = -0.66f - 0.05f * (float) k * s.diff;       // dispersion: lows travel slower, the chirp
                q.wob.inc = (1.7f + 0.6f * (float) k) / fs; q.wob.ph = 0.3f * (float) k;
                q.lp.lp (std::min (s.highCut * (1.0f - 0.07f * (float) k), 7000.0f), fs);
                q.hp.lp (90.0f, fs);
            }
        }
        update (timeMul);

        // output stage
        for (int c = 0; c < 2; ++c)
        {
            outHP[c].set (1, s.lowCut, 0.707f, fs); outLP[c].set (0, s.highCut, 0.707f, fs);
            shimHP[c].set (1, 420.0f, 0.707f, fs); shimLP[c].set (0, 7500.0f, 0.707f, fs);
            shim[c].setRatio (std::pow (2.0f, s.shimPitch / 12.0f) * (c ? 1.0015f : 0.9985f));
            lfHP[c].set (1, 250.0f + 400.0f * s.lofi, 0.6f, fs); lfLP[c].set (0, 5200.0f - 2600.0f * s.lofi, 0.6f, fs);
        }
        revW = std::clamp (s.reverse, 0.05f, 0.95f) * fs;
        gateHoldN = (int) (s.gate * fs);
    }

    // continuous: reverb time only (no structural change)
    void update (float timeMul)
    {
        const auto& s = sp0;
        rtNow = std::clamp (s.rt * timeMul, 0.08f, 60.0f);
        const float rtL = std::clamp (rtNow * s.lowMul, 0.05f, 90.0f), rtH = std::clamp (rtNow * s.highMul, 0.03f, 60.0f);
        auto g = [this] (float delaySamples, float rt) { return std::min (0.99985f, std::pow (10.0f, -3.0f * delaySamples / (fs * rt))); };
        if (s.algo == 0)
        {
            for (int i = 0; i < 16; ++i)
            {
                dec[i].lo.lp (s.xLow, fs); dec[i].hi.lp (s.xHigh, fs);
                dec[i].gL = g (lineD[i], rtL); dec[i].gM = g (lineD[i], rtNow); dec[i].gH = g (lineD[i], rtH);
            }
        }
        else if (s.algo == 1)
        {   // the decay is applied twice per branch: share the branch's length between the two
            for (int b = 0; b < 2; ++b)
            {
                const float half = 0.5f * (float) (pAp1[b].d + pD1L[b] + pAp2[b].d + pD2L[b]);
                pDec[b].lo.lp (s.xLow, fs); pDec[b].hi.lp (s.xHigh, fs);
                pDec[b].gL = g (half, rtL); pDec[b].gM = g (half, rtNow); pDec[b].gH = g (half, rtH);
                pG[b] = g (half, rtNow);
            }
        }
        else
        {
            for (auto& q : sp)
            {
                // the allpass chain adds roughly kAp * (1-a)/(1+a) samples at low frequencies
                const float loopLen = q.len + (float) (kAp * apK);   // an allpass delays K samples on average
                q.g = g (loopLen, rtNow);
            }
        }
    }

    // stereo in, wet stereo out (y may alias x)
    void process (const float* xL, const float* xR, float* yL, float* yR, int n)
    {
        const auto& s = sp0;
        const float erLev = s.er, lateLev = s.late;
        const float wid = s.width;
        const float shimAmt = s.shimmer;
        const float drv = s.drive;
        for (int i = 0; i < n; ++i)
        {
            const float inL = xL[i], inR = xR[i];
            // gate key from the dry input
            if (gateHoldN > 0)
            {
                const float a = std::max (std::fabs (inL), std::fabs (inR));
                gateEnv = std::max (a, gateEnv * gateRel);
                if (gateEnv > 0.0125f) gateHold = gateHoldN;
                else if (gateHold > 0) --gateHold;
            }
            float mono = 0.5f * (inL + inR), side = 0.5f * (inL - inR);
            // shimmer: pitched copy of the tail fed back into the input
            if (shimAmt > 0.0f) { mono += shimAmt * 0.5f * (shimFb[0] + shimFb[1]); side += shimAmt * 0.25f * (shimFb[0] - shimFb[1]); }
            pre.push (mono + side); preR.push (mono - side);
            const float pl = pre.frac (std::max (1.0f, preD)), pr = preR.frac (std::max (1.0f, preD));

            // early reflections
            erLine[0].push (pl); erLine[1].push (pr);
            float eL = 0.0f, eR = 0.0f;
            if (erLev > 0.0f)
            {
                for (int k = 0; k < kEr; ++k) { eL += erG[0][k] * erLine[0].at (erT[0][k]); eR += erG[1][k] * erLine[1].at (erT[1][k]); }
                eL = erLP[0].lpf (eL); eR = erLP[1].lpf (eR);
            }

            float lL = 0.0f, lR = 0.0f;
            if (s.algo == 0) runNetwork (pl, pr, eL, eR, lL, lR, drv);
            else if (s.algo == 1) runPlate (pl, pr, lL, lR, drv);
            else runSprings (pl, pr, lL, lR);

            float wL = erLev * eL + lateLev * lL, wR = erLev * eR + lateLev * lR;
            if (shimAmt > 0.0f)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const float src = c ? lR : lL;
                    float v = shimLP[c].run (shimHP[c].run (shim[c].run (src)));
                    shimFb[c] = 1.2f * std::tanh (v * 0.8333f);
                }
            }
            // stereo width (mid/side)
            const float m = 0.5f * (wL + wR), sd = 0.5f * (wL - wR) * wid;
            wL = m + sd; wR = m - sd;
            if (s.reverse > 0.0f) reverseRun (wL, wR);
            if (s.lofi > 0.0f) lofiRun (wL, wR);
            if (gateHoldN > 0)
            {
                const float tgt = gateHold > 0 ? 1.0f : 0.0f;
                gateG += (tgt > gateG ? gateAtk : gateRelG) * (tgt - gateG);
                wL *= gateG; wR *= gateG;
            }
            yL[i] = outLP[0].run (outHP[0].run (wL));
            yR[i] = outLP[1].run (outHP[1].run (wR));
        }
    }

    void setSampleRateDependent()
    {
        gateRel = std::exp (-1.0f / (0.05f * fs));
        gateAtk = 1.0f - std::exp (-1.0f / (0.0015f * fs));
        gateRelG = 1.0f - std::exp (-1.0f / (0.025f * fs));
    }

    float currentSize() const { return curSize; }

private:
    // --------------------------------------------------------------- network
    inline void runNetwork (float pl, float pr, float eL, float eR, float& oL, float& oR, float drv)
    {
        float v[16];
        // spread the stereo input across the 16 channels (plus a little of the early field)
        const float a = 0.3535534f;   // 1/sqrt(8)
        for (int i = 0; i < 16; ++i) v[i] = a * ((i & 1) ? pr + 0.3f * eR : pl + 0.3f * eL);
        // diffuser
        const float dm = sp0.diff;
        for (int st = 0; st < 4; ++st)
        {
            float t[16];
            for (int i = 0; i < 16; ++i) { dif[st][i].push (v[i]); t[difP[st][i]] = dif[st][i].at (difD[st][i]) * difF[st][i]; }
            hadamard16 (t);
            if (dm >= 0.999f) std::copy (t, t + 16, v);
            else { const float cs = std::cos (dm * 1.5707963f), sn = std::sin (dm * 1.5707963f); for (int i = 0; i < 16; ++i) v[i] = cs * dif[st][i].at (0) + sn * t[i]; }
        }
        // feedback delay network
        float r[16], sum = 0.0f;
        for (int i = 0; i < 16; ++i)
        {
            const float d = lineD[i] + modDepth[i] * (1.0f + lfo[i].tick (rnd));
            float x = fdn[i].frac (std::max (2.0f, d));
            x = dec[i].run (x);
            r[i] = x; sum += x;
        }
        float L = 0.0f, R = 0.0f;
        for (int i = 0; i < 16; ++i) { L += outSL[i] * r[i]; R += outSR[i] * r[i]; }
        const float hh = sum * (2.0f / 16.0f);
        for (int i = 0; i < 16; ++i)
        {
            float y = r[i] - hh + v[i];
            if (drv > 0.0f) y = sat (y, drv);
            fdn[i].push (y);
        }
        oL = L * 0.5f; oR = R * 0.5f;
    }

    // --------------------------------------------------------------- plate
    inline void runPlate (float pl, float pr, float& oL, float& oR, float drv)
    {
        float x = pBw.lpf (0.5f * (pl + pr));
        for (auto& a : pIn) x = a.run (x);
        float br[2];
        for (int b = 0; b < 2; ++b)
        {
            const float in = x + pFb[1 - b];
            const float md = (float) pAp1[b].d + pModD * pLfo[b].tick (rnd);
            float y = pAp1[b].runMod (in, std::max (2.0f, md));
            pD1[b].push (y);
            y = pD1[b].at (pD1L[b] - 1);
            y = pDec[b].run (y);
            y = pAp2[b].run (y);
            pD2[b].push (y);
            y = pD2[b].at (pD2L[b] - 1) * pG[b];
            if (drv > 0.0f) y = sat (y, drv);
            br[b] = y;
        }
        pFb[0] = br[0]; pFb[1] = br[1];
        // taps: left from branch delays (signs as in the paper's table)
        const float L = pD1[1].at (pTL[0]) + pD1[1].at (pTL[1]) - pAp2[1].l.at (pTL[2]) + pD2[1].at (pTL[3])
                      - pD1[0].at (pTL[4]) - pAp2[0].l.at (pTL[5]) - pD2[0].at (pTL[6]);
        const float R = pD1[0].at (pTR[0]) + pD1[0].at (pTR[1]) - pAp2[0].l.at (pTR[2]) + pD2[0].at (pTR[3])
                      - pD1[1].at (pTR[4]) - pAp2[1].l.at (pTR[5]) - pD2[1].at (pTR[6]);
        oL = 0.42f * L; oR = 0.42f * R;
    }

    // --------------------------------------------------------------- springs
    static constexpr int kAp = 72;
    struct Spring
    {
        Line loop; float len = 1500.0f, a = -0.62f, g = 0.8f, fb = 0.0f;
        std::array<std::array<float, 32>, kAp> ax {}, ay {};   // stretched allpass states (K samples each)
        OnePole lp, hp; Lfo wob;
    } sp[3];
    int apK = 3, apW = 0;
    inline float springRun (Spring& q, float in)
    {
        q.loop.push (in + q.fb);
        float y = q.loop.frac (std::max (2.0f, q.len * (1.0f + 0.0016f * q.wob.tick (rnd))));
        // dispersion: chain of stretched allpasses  y[n] = a x[n] + x[n-K] - a y[n-K]
        // (K = a few samples keeps the dispersion below ~7 kHz, where a spring has it)
        for (int st = 0; st < kAp; ++st)
        {
            auto& X = q.ax[(size_t) st]; auto& Y = q.ay[(size_t) st];
            const float o = q.a * y + X[(size_t) apW] - q.a * Y[(size_t) apW];
            X[(size_t) apW] = y; Y[(size_t) apW] = o; y = o;
        }
        y = q.lp.lpf (y);
        y -= q.hp.lpf (y);
        q.fb = q.g * y;
        return y;
    }
    inline void runSprings (float pl, float pr, float& oL, float& oR)
    {
        const float m = 0.5f * (pl + pr);
        const float s0 = springRun (sp[0], 0.8f * pl + 0.2f * pr), s1 = springRun (sp[1], m), s2 = springRun (sp[2], 0.2f * pl + 0.8f * pr);
        if (++apW >= apK) apW = 0;
        oL = 0.9f * (s0 + 0.55f * s1 + 0.2f * s2);
        oR = 0.9f * (s2 + 0.55f * s1 + 0.2f * s0);
    }

    // --------------------------------------------------------------- options
    static inline float sat (float x, float d) { const float k = 1.0f + 3.0f * d; return std::tanh (x * k) / k; }

    inline void reverseRun (float& L, float& R)
    {   // the tail played backwards: read heads move back through the last window, two overlapped
        rev[0].push (L); rev[1].push (R);
        revPh += 1.0f / revW; if (revPh >= 1.0f) revPh -= 1.0f;
        float yl = 0.0f, yr = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            float p = revPh + 0.5f * (float) k; if (p >= 1.0f) p -= 1.0f;
            const float d = 1.0f + 2.0f * p * revW;
            const float w = std::sin (kPi * p);
            yl += w * w * rev[0].frac (std::min (d, (float) rev[0].mask - 4.0f));
            yr += w * w * rev[1].frac (std::min (d, (float) rev[1].mask - 4.0f));
        }
        L = yl; R = yr;
    }
    inline void lofiRun (float& L, float& R)
    {
        const float lf = sp0.lofi;
        const float step = std::clamp ((22000.0f - 17000.0f * lf) / fs, 0.05f, 1.0f);      // 22 k .. 5 k sample rate
        const float q = std::pow (2.0f, 13.0f - 6.0f * lf);                                // 13 .. 7 bits
        lofiPh += step;
        if (lofiPh >= 1.0f)
        {
            lofiPh -= 1.0f;
            lofiHold[0] = std::round (lfLP[0].run (lfHP[0].run (L)) * q) / q;
            lofiHold[1] = std::round (lfLP[1].run (lfHP[1].run (R)) * q) / q;
        }
        L = std::tanh (1.3f * lofiHold[0]) / 1.3f; R = std::tanh (1.3f * lofiHold[1]) / 1.3f;
    }

    float fs = 48000.0f;
    Spec sp0;
    float curSize = 1.0f, rtNow = 1.5f;
    Rand rnd { 0xA5A5F00Du };
    Line pre, preR;
    static constexpr int kEr = 18;
    Line erLine[2]; int erT[2][kEr] {}; float erG[2][kEr] {}; OnePole erLP[2];
    float preD = 1.0f;
    // network
    Line dif[4][16]; int difD[4][16] {}; float difF[4][16] {};
    int difP[4][16] { {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}, {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15},
                      {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}, {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15} };
    Line fdn[16]; float lineD[16] {}, modDepth[16] {}; Lfo lfo[16]; Decay3 dec[16];
    float outSL[16] {}, outSR[16] {}, fdnOut[16] {};
    // plate
    Allpass pIn[4], pAp1[2], pAp2[2]; Line pD1[2], pD2[2]; int pD1L[2] {}, pD2L[2] {}; Decay3 pDec[2]; float pG[2] {}, pFb[2] {};
    Lfo pLfo[2]; float pModD = 0.0f; int pTL[7] {}, pTR[7] {}; OnePole pBw;
    // options
    PitchShift shim[2]; Biquad shimHP[2], shimLP[2]; float shimFb[2] {};
    Line rev[2]; float revPh = 0.0f, revW = 1.0f;
    Biquad lfHP[2], lfLP[2]; float lofiHold[2] {}, lofiPh = 0.0f;
    float gateEnv = 0.0f, gateG = 0.0f, gateRel = 0.999f, gateAtk = 0.01f, gateRelG = 0.001f; int gateHold = 0, gateHoldN = 0;
    Biquad outHP[2], outLP[2];
};
} // namespace kcr
