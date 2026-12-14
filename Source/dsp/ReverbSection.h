#pragma once
// ============================================================================
//  Knightcat — reverb section
//  The list of reverbs (ReverbList.h) runs on Knightcat's own engine (KcReverb.h).
//  Every entry keeps its own voicing; the panel's three knobs act on top of it:
//    TIME    0..1  (0.5 = the entry's own decay)   reverb time x0.25 .. x4 (continuous)
//    SIZE    0..1  (0.5 = the entry's own space)   geometry / pre-delay x0.5 .. x2
//    DRY/WET 0..1  equal-power blend
//  Changing reverb cross-fades between two engines (the old tail rings out);
//  moving SIZE re-shapes the space under a short dip once the knob settles.
// ============================================================================
#include <cmath>
#include <vector>
#include <algorithm>
#include "KcReverb.h"
#include "../ReverbList.h"
#include "../ReverbTrims.h"

class ReverbSection
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        fs = (float) sampleRate;
        for (auto& e : eng) e.prepare (fs);
        for (auto* v : { &inL, &inR, &wL, &wR, &oL, &oR, &zero })
            v->assign ((size_t) std::max (1, maxBlock), 0.0f);
        fadeLen = (int) (0.025f * fs);
        xfadeLen = (int) (0.35f * fs);
        slot[0] = slot[1] = Slot {};
        active = 0; xfadePos = -1;
        configured = false;
        mixDry = 1.0f; mixWet = 0.0f;
    }

    void reset()
    {
        for (auto& e : eng) e.clear();
        configured = false;
    }

    void setTarget (int type, float time01, float size01, float mix01)
    {
        tType = std::clamp (type, 0, kNumReverbs - 1);
        tTime = std::clamp (time01, 0.0f, 1.0f);
        tSize = std::clamp (size01, 0.0f, 1.0f);
        tMix = std::clamp (mix01, 0.0f, 1.0f);
    }

    void process (float* L, float* R, int n)
    {
        if (n > (int) inL.size()) n = (int) inL.size();

        // reverb switched off and fully faded: the engines rest (no CPU) and the signal passes through.
        // When it is switched on again it starts from silence, like flicking a real unit back in.
        if (tMix <= 0.0f && mixWet < 1.0e-5f && xfadePos < 0 && configured)
        {
            const float c = 1.0f - std::exp (-1.0f / (0.02f * fs));
            for (int i = 0; i < n; ++i)
            {
                mixDry += c * (1.0f - mixDry); mixWet += c * (0.0f - mixWet);
                L[i] *= mixDry; R[i] *= mixDry;
            }
            parked = true;
            return;
        }
        if (parked)
        {
            parked = false;
            eng[1 - active].clear();
            startSlot (active, tType, tTime, tSize, true);   // fresh, with the current type, time and size (no crossfade)
        }
        std::copy (L, L + n, inL.begin()); std::copy (R, R + n, inR.begin());

        if (! configured) { startSlot (active, tType, tTime, tSize, true); configured = true; }

        if (tType != slot[active].type)
        {   // another reverb: start it in the free engine, the old tail rings out
            const int next = 1 - active;
            startSlot (next, tType, tTime, tSize, true);
            xfadeFrom = active; active = next; xfadePos = 0;
        }
        auto& a = slot[active];
        if (std::abs (tTime - a.time) > 1.0e-4f) { a.time = tTime; eng[active].update (timeMul (a.time)); }
        if (std::abs (tSize - a.size) > 1.0e-4f) { a.size = tSize; a.sizeDirty = true; a.sizeQuiet = 0; }
        if (a.sizeDirty)
        {
            a.sizeQuiet += n;
            if (a.sizeQuiet > (int) (0.12f * fs) && a.dip == 0) a.dip = 1;
        }

        eng[active].process (inL.data(), inR.data(), wL.data(), wR.data(), n);
        for (int i = 0; i < n; ++i)
        {
            float g = 1.0f;
            if (a.dip == 1)
            {
                g = 1.0f - (float) a.dipPos / (float) fadeLen;
                if (++a.dipPos >= fadeLen)
                {
                    eng[active].clear();
                    eng[active].configure (kReverbs[a.type].s, timeMul (a.time), sizeMul (a.size));
                    a.dip = 2; a.dipPos = 0; a.sizeDirty = false;
                }
            }
            else if (a.dip == 2)
            {
                g = (float) a.dipPos / (float) fadeLen;
                if (++a.dipPos >= fadeLen) { a.dip = 0; a.dipPos = 0; }
            }
            wL[(size_t) i] *= g * a.trim; wR[(size_t) i] *= g * a.trim;
        }
        if (xfadePos >= 0)
        {
            eng[xfadeFrom].process (zero.data(), zero.data(), oL.data(), oR.data(), n);
            const float tr = slot[xfadeFrom].trim;
            for (int i = 0; i < n; ++i)
            {
                const float k = xfadePos < xfadeLen ? 1.0f - (float) xfadePos / (float) xfadeLen : 0.0f;
                const float kin = xfadePos < fadeLen ? (float) xfadePos / (float) fadeLen : 1.0f;
                wL[(size_t) i] = wL[(size_t) i] * kin + oL[(size_t) i] * tr * k;
                wR[(size_t) i] = wR[(size_t) i] * kin + oR[(size_t) i] * tr * k;
                if (xfadePos >= 0) ++xfadePos;
            }
            if (xfadePos > xfadeLen) xfadePos = -1;
        }

        const float dTarget = std::cos (tMix * 1.5707963f), wTarget = std::sin (tMix * 1.5707963f);
        const float c = 1.0f - std::exp (-1.0f / (0.02f * fs));
        bool bad = false;
        for (int i = 0; i < n; ++i)
        {
            mixDry += c * (dTarget - mixDry); mixWet += c * (wTarget - mixWet);
            float yl = mixDry * inL[(size_t) i] + mixWet * wL[(size_t) i];
            float yr = mixDry * inR[(size_t) i] + mixWet * wR[(size_t) i];
            if (! std::isfinite (yl) || ! std::isfinite (yr)) { yl = inL[(size_t) i]; yr = inR[(size_t) i]; bad = true; }
            L[i] = yl; R[i] = yr;
        }
        if (bad) { for (auto& e : eng) e.clear(); }
    }

    static float timeMul (float t) { return std::pow (4.0f, 2.0f * t - 1.0f); }
    static float sizeMul (float s) { return std::pow (2.0f, 2.0f * s - 1.0f); }

private:
    struct Slot
    {
        int type = -1;
        float time = 0.5f, size = 0.5f, trim = 1.0f;
        bool sizeDirty = false; int sizeQuiet = 0;
        int dip = 0, dipPos = 0;
    };

    void startSlot (int i, int type, float time, float size, bool clearIt)
    {
        auto& s = slot[i];
        s = Slot {};
        s.type = type; s.time = time; s.size = size;
        s.trim = kReverbTrims[type];
        if (clearIt) eng[i].clear();
        eng[i].configure (kReverbs[type].s, timeMul (time), sizeMul (size));
    }

    float fs = 48000.0f;
    kcr::Engine eng[2];
    Slot slot[2];
    int active = 0, xfadeFrom = 1, xfadePos = -1, fadeLen = 1200, xfadeLen = 16800;
    bool configured = false, parked = false;
    int tType = 0; float tTime = 0.5f, tSize = 0.5f, tMix = 0.0f;
    float mixDry = 1.0f, mixWet = 0.0f;
    std::vector<float> inL, inR, wL, wR, oL, oR, zero;
};
