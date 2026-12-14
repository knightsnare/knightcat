#!/usr/bin/env python3
# Knightcat reverb list for the KcReverb engine (our own engine). Writes Source/ReverbList.h.
STY = ["ROOM", "CHAMBER", "HALL", "PLATE", "SPRING", "CATHEDRAL", "SHIMMER", "REVERSE", "GATED", "LO-FI", "TEXTURE"]
FIELDS = ["algo","rt","size","pre","lowMul","highMul","xLow","xHigh","diff","er","erSize","late","mod","modRate",
          "lowCut","highCut","width","shimmer","shimPitch","gate","reverse","lofi","drive"]
DEF = dict(algo=0, rt=1.5, size=1.0, pre=10, lowMul=1.0, highMul=0.5, xLow=350, xHigh=4500, diff=0.8, er=0.5, erSize=30,
           late=1.0, mod=0.25, modRate=0.6, lowCut=60, highCut=16000, width=1.0, shimmer=0, shimPitch=12, gate=0, reverse=0, lofi=0, drive=0)
P = 1; S = 2
L = [
 # ROOM
 ("DRUM ROOM",     "ROOM", dict(rt=0.55, size=0.45, pre=2, er=0.9, erSize=14, highMul=0.6, diff=0.7, highCut=12000)),
 ("LIVE ROOM",     "ROOM", dict(rt=0.9, size=0.6, pre=5, er=0.75, erSize=22, highMul=0.55)),
 ("WOOD ROOM",     "ROOM", dict(rt=0.75, size=0.55, pre=4, er=0.7, erSize=20, highMul=0.4, xHigh=3500, highCut=9000)),
 ("VOCAL BOOTH",   "ROOM", dict(rt=0.32, size=0.3, pre=1, er=1.0, erSize=8, late=0.6, highMul=0.5)),
 ("BRIGHT ROOM",   "ROOM", dict(rt=1.0, size=0.7, pre=6, er=0.7, erSize=26, highMul=0.85, xHigh=6000)),
 ("BIG STUDIO",    "ROOM", dict(rt=1.4, size=0.9, pre=10, er=0.6, erSize=35, highMul=0.6)),
 # CHAMBER
 ("ECHO CHAMBER",  "CHAMBER", dict(rt=1.8, size=0.8, pre=12, er=0.5, erSize=30, lowMul=0.9, highMul=0.6, diff=0.9, lowCut=120)),
 ("STONE CHAMBER", "CHAMBER", dict(rt=2.4, size=1.0, pre=15, er=0.45, erSize=40, highMul=0.75, xHigh=5000)),
 ("STAIRWELL",     "CHAMBER", dict(rt=2.8, size=0.7, pre=6, er=0.55, erSize=45, highMul=0.65, diff=0.55, mod=0.1)),
 ("TILE CHAMBER",  "CHAMBER", dict(rt=1.5, size=0.6, pre=8, er=0.6, erSize=25, highMul=0.9, xHigh=7000, highCut=15000)),
 ("DARK CHAMBER",  "CHAMBER", dict(rt=2.0, size=0.85, pre=14, er=0.45, highMul=0.3, xHigh=2500, highCut=7000)),
 # HALL
 ("SMALL HALL",    "HALL", dict(rt=1.6, size=1.0, pre=14, er=0.5, erSize=35, highMul=0.55)),
 ("CONCERT HALL",  "HALL", dict(rt=2.4, size=1.35, pre=22, er=0.45, erSize=50, lowMul=1.25, highMul=0.5)),
 ("LARGE HALL",    "HALL", dict(rt=3.4, size=1.7, pre=30, er=0.35, erSize=65, lowMul=1.2, highMul=0.45, mod=0.35)),
 ("BRIGHT HALL",   "HALL", dict(rt=2.6, size=1.4, pre=20, er=0.4, highMul=0.8, xHigh=6500, highCut=17000)),
 ("DARK HALL",     "HALL", dict(rt=3.0, size=1.5, pre=25, er=0.35, highMul=0.3, xHigh=2800, highCut=8000)),
 ("VOCAL HALL",    "HALL", dict(rt=2.2, size=1.2, pre=45, er=0.3, lowCut=180, highMul=0.6)),
 ("STRINGS HALL",  "HALL", dict(rt=3.8, size=1.6, pre=28, er=0.3, lowMul=1.3, highMul=0.5, mod=0.45, modRate=0.35)),
 # PLATE
 ("VOCAL PLATE",   "PLATE", dict(algo=P, rt=1.9, pre=10, lowMul=0.7, highMul=0.75, xHigh=6000, lowCut=150, mod=0.3, er=0)),
 ("BRIGHT PLATE",  "PLATE", dict(algo=P, rt=2.3, pre=4, lowMul=0.7, highMul=0.95, xHigh=8000, highCut=18000, er=0)),
 ("DARK PLATE",    "PLATE", dict(algo=P, rt=2.6, size=1.1, highMul=0.4, xHigh=3000, highCut=7500, er=0)),
 ("DRUM PLATE",    "PLATE", dict(algo=P, rt=1.1, size=0.8, pre=0, lowMul=0.6, highMul=0.7, lowCut=200, er=0)),
 ("GOLD PLATE",    "PLATE", dict(algo=P, rt=3.0, size=1.2, pre=15, lowMul=0.8, highMul=0.7, mod=0.6, modRate=0.8, er=0)),
 ("SHORT PLATE",   "PLATE", dict(algo=P, rt=0.7, size=0.6, pre=2, highMul=0.6, er=0)),
 ("HUGE PLATE",    "PLATE", dict(algo=P, rt=5.5, size=1.6, pre=20, highMul=0.6, mod=0.5, er=0)),
 # SPRING
 ("SURF SPRING",   "SPRING", dict(algo=S, rt=2.8, size=1.0, pre=0, lowCut=150, highCut=4500, er=0)),
 ("TWIN SPRING",   "SPRING", dict(algo=S, rt=2.0, size=0.9, pre=0, lowCut=110, highCut=5000, er=0)),
 ("SHORT SPRING",  "SPRING", dict(algo=S, rt=1.1, size=0.75, pre=0, lowCut=130, highCut=5000, er=0)),
 ("DUB SPRING",    "SPRING", dict(algo=S, rt=3.5, size=1.15, pre=0, lowCut=90, highCut=3500, er=0, diff=1.0)),
 ("BRIGHT SPRING", "SPRING", dict(algo=S, rt=1.8, size=0.85, pre=0, lowCut=250, highCut=6500, er=0, diff=0.3)),
 # CATHEDRAL
 ("CATHEDRAL",     "CATHEDRAL", dict(rt=7.0, size=2.3, pre=45, er=0.25, erSize=110, lowMul=1.3, highMul=0.45, mod=0.45, modRate=0.25)),
 ("STONE CHURCH",  "CATHEDRAL", dict(rt=5.0, size=2.0, pre=35, er=0.35, erSize=90, highMul=0.55)),
 ("CRYPT",         "CATHEDRAL", dict(rt=4.0, size=1.6, pre=20, er=0.4, highMul=0.3, xHigh=2200, highCut=6000)),
 ("INFINITE",      "CATHEDRAL", dict(rt=25.0, size=2.4, pre=30, er=0.1, mod=0.7, modRate=0.2, highMul=0.6, lowMul=0.9)),
 # SHIMMER
 ("SHIMMER OCT",   "SHIMMER", dict(rt=7.0, size=1.8, pre=30, er=0.1, shimmer=0.45, shimPitch=12, mod=0.5)),
 ("SHIMMER FIFTH", "SHIMMER", dict(rt=6.0, size=1.7, pre=25, er=0.1, shimmer=0.4, shimPitch=7, mod=0.5)),
 ("HEAVEN",        "SHIMMER", dict(rt=12.0, size=2.2, pre=35, er=0.05, shimmer=0.5, shimPitch=12, highMul=0.7, mod=0.6)),
 ("SUB SHIMMER",   "SHIMMER", dict(rt=6.0, size=1.6, pre=20, er=0.1, shimmer=0.4, shimPitch=-12, lowCut=40)),
 ("CRYSTAL",       "SHIMMER", dict(rt=4.0, size=1.2, pre=15, er=0.15, shimmer=0.35, shimPitch=19, highMul=0.8)),
 # REVERSE
 ("REVERSE ROOM",  "REVERSE", dict(rt=1.2, size=0.7, pre=0, er=0.4, reverse=0.35)),
 ("REVERSE HALL",  "REVERSE", dict(rt=2.5, size=1.4, pre=0, er=0.2, reverse=0.7)),
 ("BACKWARD PLATE","REVERSE", dict(algo=P, rt=2.0, pre=0, er=0, reverse=0.5, highMul=0.8)),
 ("REVERSE SWELL", "REVERSE", dict(rt=4.0, size=1.8, pre=0, er=0.1, reverse=0.95)),
 # GATED
 ("GATED 80S",     "GATED", dict(rt=2.5, size=0.8, pre=2, gate=0.28, er=0.7, diff=1.0, highMul=0.8)),
 ("GATED SNARE",   "GATED", dict(rt=2.0, size=0.6, pre=1, gate=0.18, er=0.8, diff=1.0)),
 ("NONLINEAR",     "GATED", dict(rt=3.0, size=1.0, pre=4, gate=0.4, er=0.9, erSize=60, diff=1.0)),
 ("GATED PLATE",   "GATED", dict(algo=P, rt=3.0, pre=0, gate=0.25, er=0, highMul=0.8)),
 # LO-FI
 ("LO-FI ROOM",    "LO-FI", dict(rt=1.0, size=0.6, pre=4, er=0.6, lofi=0.5)),
 ("AM RADIO",      "LO-FI", dict(rt=1.5, size=0.8, pre=8, er=0.5, lofi=0.85, lowCut=400)),
 ("BROKEN PLATE",  "LO-FI", dict(algo=P, rt=2.0, pre=5, er=0, lofi=0.6, drive=0.5)),
 ("8-BIT HALL",    "LO-FI", dict(rt=2.6, size=1.3, pre=15, er=0.3, lofi=1.0)),
 ("TAPE CHAMBER",  "LO-FI", dict(rt=1.8, size=0.85, pre=10, er=0.4, lofi=0.3, drive=0.6, highCut=7000)),
 # TEXTURE
 ("WASH",          "TEXTURE", dict(rt=9.0, size=2.0, pre=10, diff=1.0, mod=0.9, modRate=0.5, er=0.0, highMul=0.5)),
 ("DRONE",         "TEXTURE", dict(rt=18.0, size=2.5, pre=0, mod=1.0, modRate=0.15, highMul=0.35, lowMul=1.2, er=0.0)),
 ("SATURATED",     "TEXTURE", dict(rt=3.0, size=1.3, pre=8, drive=0.8, er=0.3)),
 ("CLOUDS",        "TEXTURE", dict(rt=6.0, size=1.6, pre=5, diff=1.0, mod=1.4, modRate=1.2, er=0.05)),
 ("SPACE",         "TEXTURE", dict(rt=10.0, size=2.6, pre=60, er=0.2, erSize=150, mod=0.6, highMul=0.55, width=1.3)),
]
if __name__ == "__main__":
    import os
    out = ["// Generated by tools/make_reverb_list2.py — Knightcat's own reverb engine (dsp/KcReverb.h).",
           "#pragma once", '#include "dsp/KcReverb.h"', "",
           "struct ReverbEntry { const char* name; int style; kcr::Spec s; };",
           f"static constexpr int kNumReverbStyles = {len(STY)};",
           "static const char* const kReverbStyles[kNumReverbStyles] = { " + ", ".join(f'"{s}"' for s in STY) + " };",
           f"static constexpr int kNumReverbs = {len(L)};",
           "static const ReverbEntry kReverbs[kNumReverbs] = {"]
    for name, sty, d in L:
        v = dict(DEF); v.update(d)
        def fl(x):
            t = f"{float(x):g}"
            return (t if ("." in t or "e" in t) else t + ".0") + "f"
        vals = ", ".join((str(int(v[k])) if k == "algo" else fl(v[k])) for k in FIELDS)
        out.append(f'    {{ "{name}", {STY.index(sty)}, {{ {vals} }} }},')
    out.append("};")
    open(os.path.join(os.path.dirname(__file__), "..", "Source", "ReverbList.h"), "w").write("\n".join(out) + "\n")
    print(len(L), "reverbs")
