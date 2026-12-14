#pragma once
// Knightcat UI assets: the photographic panel and the moving parts rendered in Blender,
// loaded once and shared by every editor instance.
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"
#include "AssetsMeta.h"
#include <unordered_map>

namespace kcui
{
inline float halfToFloat (uint16_t h)
{
    const uint32_t s = (uint32_t) (h & 0x8000u) << 16;
    uint32_t e = (h >> 10) & 0x1Fu, m = h & 0x3FFu;
    uint32_t f;
    if (e == 0) { if (m == 0) f = s; else { e = 127 - 15 + 1; while ((m & 0x400u) == 0) { m <<= 1; --e; } m &= 0x3FFu; f = s | (e << 23) | (m << 13); } }
    else if (e == 31) f = s | 0x7F800000u | (m << 13);
    else f = s | ((e + 127 - 15) << 23) | (m << 13);
    float out; std::memcpy (&out, &f, 4); return out;
}

static constexpr int kHeadSteps = 9;   // head renders from lifted (0) to dropped (8)

struct TapeLevel
{
    int w = 0, h = 0;
    std::vector<uint32_t> idx;
    std::vector<float> alpha, dl, gl, u;
    std::vector<uint8_t> v, side;
};

struct TapeCombo
{
    TapeLevel lv[3];                         // full, 1/2, 1/4 resolution (picked by the on-screen size)
    std::vector<uint32_t> idx;
    std::vector<float> alpha, dl, gl, u;     // dl/gl: 3 per pixel (premultiplied linear light)
    std::vector<uint8_t> v, side;
    juce::Image shadow;                      // single channel: darkening of the panel under the tape
};

struct Assets
{
    juce::Image base, lampOn, ledGrime[2], heads[3][kHeadSteps], keys[3][2], rot[4], knob[4], cap[4];   // cap: engraved-tick cap frames (atlas, kCapCols x kCapRows)
    TapeCombo tape[8];
    int texSides = 2, texV = 64, texU = 1;
    std::vector<float> texRGB, texSpec;      // [side][v][u](rgb)
    uint8_t lin2srgb[4097] {};
    std::vector<juce::Rectangle<int>> tapeTiles;   // design-px tiles the tape passes through (repaint only these)
    bool ok = false;

    static juce::Image img (const void* d, int n) { return juce::ImageCache::getFromMemory (d, n); }

    Assets()
    {
        base = img (BinaryData::base_jpg, BinaryData::base_jpgSize);
        lampOn = img (BinaryData::lamp_on_png, BinaryData::lamp_on_pngSize);
        ledGrime[0] = img (BinaryData::led_grime_0_png, BinaryData::led_grime_0_pngSize);
        ledGrime[1] = img (BinaryData::led_grime_1_png, BinaryData::led_grime_1_pngSize);
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < kHeadSteps; ++k)
            {
                int sz = 0;
                const auto name = "phead" + juce::String (j) + "_" + juce::String (k) + "_png";
                const char* d = BinaryData::getNamedResource (name.toRawUTF8(), sz);
                heads[j][k] = d != nullptr ? img (d, sz) : juce::Image();
            }
        keys[0][0] = img (BinaryData::key_S_0_png, BinaryData::key_S_0_pngSize); keys[0][1] = img (BinaryData::key_S_1_png, BinaryData::key_S_1_pngSize);
        keys[1][0] = img (BinaryData::key_M_0_png, BinaryData::key_M_0_pngSize); keys[1][1] = img (BinaryData::key_M_1_png, BinaryData::key_M_1_pngSize);
        keys[2][0] = img (BinaryData::key_L_0_png, BinaryData::key_L_0_pngSize); keys[2][1] = img (BinaryData::key_L_1_png, BinaryData::key_L_1_pngSize);
        rot[0] = img (BinaryData::rot_roller_top_png, BinaryData::rot_roller_top_pngSize);
        rot[1] = img (BinaryData::rot_roller_bot_png, BinaryData::rot_roller_bot_pngSize);
        rot[2] = img (BinaryData::rot_capstan_png, BinaryData::rot_capstan_pngSize);
        rot[3] = img (BinaryData::rot_pinch_png, BinaryData::rot_pinch_pngSize);
        knob[0] = img (BinaryData::knob_main_png, BinaryData::knob_main_pngSize);
        knob[1] = img (BinaryData::knob_speed_png, BinaryData::knob_speed_pngSize);
        knob[2] = img (BinaryData::knob_rev_png, BinaryData::knob_rev_pngSize);
        knob[3] = img (BinaryData::knob_pitch_png, BinaryData::knob_pitch_pngSize);
        cap[0] = img (BinaryData::cap_main_png, BinaryData::cap_main_pngSize);
        cap[1] = img (BinaryData::cap_speed_png, BinaryData::cap_speed_pngSize);
        cap[2] = img (BinaryData::cap_rev_png, BinaryData::cap_rev_pngSize);
        cap[3] = img (BinaryData::cap_pitch_png, BinaryData::cap_pitch_pngSize);
        const void* sh[8] = { BinaryData::tape_shadow_000_png, BinaryData::tape_shadow_001_png, BinaryData::tape_shadow_010_png, BinaryData::tape_shadow_011_png,
                              BinaryData::tape_shadow_100_png, BinaryData::tape_shadow_101_png, BinaryData::tape_shadow_110_png, BinaryData::tape_shadow_111_png };
        const int shn[8] = { BinaryData::tape_shadow_000_pngSize, BinaryData::tape_shadow_001_pngSize, BinaryData::tape_shadow_010_pngSize, BinaryData::tape_shadow_011_pngSize,
                             BinaryData::tape_shadow_100_pngSize, BinaryData::tape_shadow_101_pngSize, BinaryData::tape_shadow_110_pngSize, BinaryData::tape_shadow_111_pngSize };
        for (int i = 0; i < 8; ++i)
        {
            auto g = img (sh[i], shn[i]);
            juce::Image a (juce::Image::SingleChannel, g.getWidth(), g.getHeight(), true);
            {
                juce::Image::BitmapData src (g, juce::Image::BitmapData::readOnly);
                juce::Image::BitmapData dst (a, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < g.getHeight(); ++y)
                    for (int x = 0; x < g.getWidth(); ++x)
                        *dst.getPixelPointer (x, y) = src.getPixelColour (x, y).getRed();
            }
            tape[i].shadow = a;
        }
        for (int i = 0; i <= 4096; ++i)
        {
            const double x = i / 4096.0;
            const double s = x <= 0.0031308 ? 12.92 * x : 1.055 * std::pow (x, 1.0 / 2.4) - 0.055;
            lin2srgb[i] = (uint8_t) juce::jlimit (0, 255, (int) std::lround (s * 255.0));
        }
        ok = loadTape();
    }

    static juce::MemoryBlock inflate (const void* d, int n)
    {
        juce::MemoryInputStream mi (d, (size_t) n, false);
        juce::GZIPDecompressorInputStream gz (&mi, false, juce::GZIPDecompressorInputStream::zlibFormat);
        juce::MemoryBlock mb;
        juce::MemoryOutputStream mo (mb, false);
        mo.writeFromInputStream (gz, -1);
        mo.flush();
        return mb;
    }

    bool loadTape()
    {
        auto tx = inflate (BinaryData::tape_tex_bin_gz, BinaryData::tape_tex_bin_gzSize);
        if (tx.getSize() < 12) return false;
        auto* b = static_cast<const uint8_t*> (tx.getData());
        uint32_t d[3]; std::memcpy (d, b, 12);
        texSides = (int) d[0]; texV = (int) d[1]; texU = (int) d[2];
        const size_t n = (size_t) texSides * (size_t) texV * (size_t) texU;
        if (tx.getSize() < 12 + n * 8) return false;
        const uint16_t* h = reinterpret_cast<const uint16_t*> (b + 12);
        texRGB.resize (n * 3); texSpec.resize (n);
        for (size_t i = 0; i < n * 3; ++i) texRGB[i] = halfToFloat (h[i]);
        for (size_t i = 0; i < n; ++i) texSpec[i] = halfToFloat (h[n * 3 + i]);

        auto mb = inflate (BinaryData::tape_maps_bin_gz, BinaryData::tape_maps_bin_gzSize);
        auto* p = static_cast<const uint8_t*> (mb.getData());
        size_t pos = 0, end = mb.getSize();
        for (int c = 0; c < 8 && pos + 8 <= end; ++c)
        {
            char name[4]; std::memcpy (name, p + pos, 4);
            uint32_t cnt; std::memcpy (&cnt, p + pos + 4, 4); pos += 8;
            const int which = (name[0] == '1' ? 4 : 0) + (name[1] == '1' ? 2 : 0) + (name[2] == '1' ? 1 : 0);
            auto& t = tape[which];
            const size_t need = (size_t) cnt * (4 + 2 + 6 + 6 + 4 + 1 + 1);
            if (pos + need > end) return false;
            t.idx.resize (cnt); std::memcpy (t.idx.data(), p + pos, cnt * 4); pos += cnt * 4;
            const uint16_t* a = reinterpret_cast<const uint16_t*> (p + pos); pos += cnt * 2;
            const uint16_t* dl = reinterpret_cast<const uint16_t*> (p + pos); pos += cnt * 6;
            const uint16_t* gl = reinterpret_cast<const uint16_t*> (p + pos); pos += cnt * 6;
            t.u.resize (cnt); std::memcpy (t.u.data(), p + pos, cnt * 4); pos += cnt * 4;
            t.v.assign (p + pos, p + pos + cnt); pos += cnt;
            t.side.assign (p + pos, p + pos + cnt); pos += cnt;
            t.alpha.resize (cnt); t.dl.resize (cnt * 3); t.gl.resize (cnt * 3);
            for (uint32_t i = 0; i < cnt; ++i) t.alpha[i] = a[i] / 65535.0f;
            for (uint32_t i = 0; i < cnt * 3; ++i) { t.dl[i] = dl[i] / 16384.0f; t.gl[i] = gl[i] / 16384.0f; }
        }
        const int tw = kTapeBox[2] - kTapeBox[0], th = kTapeBox[3] - kTapeBox[1];
        for (auto& t : tape)
        {
            auto& L0 = t.lv[0];
            L0.w = tw; L0.h = th; L0.idx = t.idx; L0.alpha = t.alpha; L0.dl = t.dl; L0.gl = t.gl; L0.u = t.u; L0.v = t.v; L0.side = t.side;
            for (int l = 1; l < 3; ++l) downsample (t.lv[l - 1], t.lv[l]);
        }
        const int T = 64, nx = (tw + T - 1) / T, ny = (th + T - 1) / T;
        std::vector<uint8_t> used ((size_t) (nx * ny), 0);
        for (auto& t : tape)
            for (auto pi : t.idx) used[(size_t) ((int) (pi / (uint32_t) tw) / T * nx + (int) (pi % (uint32_t) tw) / T)] = 1;
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x)
                if (used[(size_t) (y * nx + x)])
                    tapeTiles.push_back ({ kTapeBox[0] + x * T - 4, kTapeBox[1] + y * T - 4, T + 8, T + 8 });
        return true;
    }

    // 2x2 box average (premultiplied), the strongest pixel keeps its tape coordinates
    static void downsample (const TapeLevel& a, TapeLevel& b)
    {
        b.w = (a.w + 1) / 2; b.h = (a.h + 1) / 2;
        std::unordered_map<uint32_t, size_t> slot;
        slot.reserve (a.idx.size());
        std::vector<float> best;
        for (size_t i = 0; i < a.idx.size(); ++i)
        {
            const uint32_t x = a.idx[i] % (uint32_t) a.w, y = a.idx[i] / (uint32_t) a.w;
            const uint32_t k = (y / 2) * (uint32_t) b.w + x / 2;
            auto it = slot.find (k);
            size_t j;
            if (it == slot.end())
            {
                j = b.idx.size(); slot[k] = j;
                b.idx.push_back (k); b.alpha.push_back (0); for (int c = 0; c < 3; ++c) { b.dl.push_back (0); b.gl.push_back (0); }
                b.u.push_back (a.u[i]); b.v.push_back (a.v[i]); b.side.push_back (a.side[i]); best.push_back (-1.0f);
            }
            else j = it->second;
            b.alpha[j] += 0.25f * a.alpha[i];
            for (int c = 0; c < 3; ++c) { b.dl[j * 3 + (size_t) c] += 0.25f * a.dl[i * 3 + (size_t) c]; b.gl[j * 3 + (size_t) c] += 0.25f * a.gl[i * 3 + (size_t) c]; }
            if (a.alpha[i] > best[j]) { best[j] = a.alpha[i]; b.u[j] = a.u[i]; b.v[j] = a.v[i]; b.side[j] = a.side[i]; }
        }
    }
};
} // namespace kcui
