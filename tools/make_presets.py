"""Knightcat factory presets v2 -> Source/Presets.h
300 presets in three columns: TAPE FX (the whole signal through tape), DELAY (classic machine echo)
and COMBO (tape character + echo). Names, groups and tape speeds come from make_menu_presets.py;
each group has a recipe, and seeded variation keeps every preset different."""
import json, random, re, runpy
random.seed(1960)          # the year the first Copicat appeared
CATS = runpy.run_path('tools/make_menu_presets.py')['CATS']

# reverbs: the thinned, clearly-different list (ReverbList.h); families are the list's own styles
_RL = re.findall(r'\{ "([^"]+)", (\d+), \{', open('Source/ReverbList.h').read())
REV = [n for n, _ in _RL]
STY = ["ROOM", "CHAMBER", "HALL", "PLATE", "SPRING", "CATHEDRAL", "SHIMMER", "REVERSE", "GATED", "LO-FI", "TEXTURE"]
FAMS = {'room': 'ROOM', 'chamber': 'CHAMBER', 'hall': 'HALL', 'plate': 'PLATE', 'spring': 'SPRING', 'big': 'CATHEDRAL',
        'cathedral': 'CATHEDRAL', 'shimmer': 'SHIMMER', 'reverse': 'REVERSE', 'gate': 'GATED', 'lofi': 'LO-FI', 'grain': 'TEXTURE', 'texture': 'TEXTURE'}
fam_list = {f: [i for i, (_, st) in enumerate(_RL) if STY[int(st)] == FAMS[f]] for f in FAMS}
REMAP = {i: i for i in range(len(REV))}
used_rev = {}
def pick_rev(fams):
    cands = [i for f in fams for i in fam_list[f]]
    random.shuffle(cands)
    cands.sort(key=lambda i: used_rev.get(i, 0))
    used_rev[cands[0]] = used_rev.get(cands[0], 0) + 1
    return cands[0]

S, M, L = 1, 2, 4
# recipe: thru, heads, feedback (knob), swell, input, instability, reverb families, rev mix, rev time, rev size
R = lambda **k: k
RECIPE = {
 # ---------------- DELAY: the classic machine (clean dry); "sw" is the SWELL dry/wet dial (0 dry .. 10 echo only)
 ('DELAY', 'CLASSIC'):        R(thru=(0, 0), heads=[S, M, L], fb=(2.2, 3.4), sw=(3.0, 3.6), inp=(5.0, 5.6), ins=(0, 0), rev=['spring', 'room'], mix=(0.0, 0.0)),
 ('DELAY', 'SLAPBACK'):       R(thru=(0, 0), heads=[S], fb=(0, 1.4), sw=(3.0, 4.2), inp=(4.8, 6.0), ins=(0, 0), rev=['room', 'plate', 'spring'], mix=(0.05, 0.14)),
 ('DELAY', 'ECHO'):           R(thru=(0, 0), heads=[M, L, S|M, M|L, M], fb=(2.4, 4.4), sw=(2.6, 3.6), inp=(4.8, 5.8), ins=(0, 0.05), rev=['plate', 'spring', 'hall'], mix=(0.08, 0.20)),
 ('DELAY', 'MULTI-HEAD'):     R(thru=(0, 0), heads=[S|M, M|L, S|M|L, S|L], fb=(2.6, 4.4), sw=(2.8, 3.8), inp=(4.8, 5.8), ins=(0, 0), rev=['plate', 'room', 'hall'], mix=(0.08, 0.18)),
 ('DELAY', 'RHYTHMIC'):       R(thru=(0, 0), heads=[S|M, S|L, M|L, S|M|L, M], fb=(2.0, 4.4), sw=(2.8, 3.8), inp=(4.8, 6.0), ins=(0, 0), rev=['plate', 'room', 'gate'], mix=(0.06, 0.16)),
 ('DELAY', 'DUB'):            R(thru=(0, 0), heads=[M, L, M|L], fb=(5.2, 6.6), sw=(3.4, 4.6), inp=(5.4, 7.0), ins=(0, 0.08), rev=['spring', 'plate', 'room'], mix=(0.15, 0.30)),
 ('DELAY', 'DARK & BRIGHT'):  R(thru=(0, 0), heads=[M, S|M, L, S], fb=(2.6, 5.0), sw=(2.6, 3.6), inp=(4.8, 6.6), ins=(0, 0.05), rev=['room', 'plate', 'hall'], mix=(0.08, 0.20)),
 ('DELAY', 'AMBIENT & LONG'): R(thru=(0, 0), heads=[M|L, S|M|L, L, M], fb=(4.0, 5.4), sw=(2.2, 3.0), inp=(4.6, 5.4), ins=(0, 0.08), rev=['hall', 'cathedral', 'shimmer', 'plate'], mix=(0.25, 0.40), time=(0.45, 0.70), size=(0.5, 0.75)),
 ('DELAY', 'RUNAWAY'):        R(thru=(0, 0), heads=[S|M, M|L, L, S|M|L, M], fb=(8.6, 9.6), sw=(3.0, 4.0), inp=(4.6, 5.8), ins=(0, 0.1), rev=['hall', 'cathedral', 'room'], mix=(0.15, 0.30)),
 # ---------------- TAPE FX: the whole signal through the tape, made obvious; echoes kept low
 ('TAPE FX', 'WOW & WARBLE'): R(thru=(1, 1), heads=[S, M], fb=(0, 1.5), sw=(0.0, 1.4), inp=(5.4, 6.6), ins=(0.10, 0.35), rev=['room', 'plate', 'texture'], mix=(0.04, 0.14)),
 ('TAPE FX', 'FLUTTER'):      R(thru=(1, 1), heads=[S], fb=(0, 1.0), sw=(0.0, 1.0), inp=(5.4, 6.4), ins=(0.10, 0.30), rev=['room', 'chamber'], mix=(0.03, 0.10)),
 ('TAPE FX', 'CASSETTE'):     R(thru=(1, 1), heads=[S, M], fb=(0, 1.2), sw=(0.0, 1.0), inp=(7.2, 8.6), ins=(0.20, 0.45), rev=['room', 'lofi'], mix=(0.03, 0.12)),
 ('TAPE FX', 'VHS'):          R(thru=(1, 1), heads=[S, M, L], fb=(0.5, 2.0), sw=(0.4, 1.6), inp=(6.8, 8.2), ins=(0.25, 0.55), rev=['lofi', 'room', 'hall', 'texture'], mix=(0.08, 0.22)),
 ('TAPE FX', 'SATURATION'):   R(thru=(1, 1), heads=[S], fb=(0, 0.6), sw=(0.0, 0.6), inp=(8.0, 9.8), ins=(0.0, 0.08), rev=['room', 'plate'], mix=(0.0, 0.06)),
 ('TAPE FX', 'AGED & WORN'):  R(thru=(1, 1), heads=[S, M], fb=(0.5, 2.2), sw=(0.6, 1.8), inp=(6.6, 8.6), ins=(0.30, 0.70), rev=['lofi', 'room', 'chamber'], mix=(0.05, 0.16)),
 ('TAPE FX', 'LO-FI'):        R(thru=(1, 1), heads=[S, M], fb=(0.5, 2.0), sw=(0.6, 1.8), inp=(7.2, 8.8), ins=(0.25, 0.50), rev=['lofi', 'room', 'texture'], mix=(0.06, 0.18)),
 ('TAPE FX', 'STUDIO DECK'):  R(thru=(1, 1), heads=[S], fb=(0, 0), sw=(0, 0), inp=(6.0, 7.6), ins=(0.0, 0.03), rev=['room', 'plate'], mix=(0.0, 0.05)),
 ('TAPE FX', 'DOUBLING'):     R(thru=(0.42, 0.55), heads=[S], fb=(0, 0), sw=(0, 0), inp=(5.2, 6.2), ins=(0.05, 0.20), rev=['room', 'plate'], mix=(0.03, 0.10)),
 # ---------------- COMBO: tape character + echo + reverb, voiced for a source; clearly audible but usable
 ('COMBO', 'VOCALS'):          R(thru=(0.7, 0.95), heads=[M, L, M|L, S|M], fb=(2.5, 4.0), sw=(2.6, 3.4), inp=(5.0, 6.0), ins=(0.15, 0.40), rev=['plate', 'hall', 'chamber'], mix=(0.18, 0.32)),
 ('COMBO', 'GUITAR'):          R(thru=(0.8, 1.0), heads=[S, M, S|M, M|L], fb=(2.0, 4.2), sw=(3.0, 3.8), inp=(5.2, 6.6), ins=(0.15, 0.45), rev=['spring', 'plate', 'room', 'hall'], mix=(0.15, 0.30)),
 ('COMBO', 'KEYS & SYNTH'):    R(thru=(0.85, 1.0), heads=[M, L, M|L, S|M|L], fb=(3.0, 4.6), sw=(2.8, 3.6), inp=(5.0, 6.2), ins=(0.25, 0.60), rev=['hall', 'plate', 'chamber', 'shimmer'], mix=(0.20, 0.35)),
 ('COMBO', 'DRUMS & BEATS'):   R(thru=(0.85, 1.0), heads=[S, S|M, M], fb=(1.5, 3.5), sw=(2.6, 3.6), inp=(5.6, 7.4), ins=(0.15, 0.45), rev=['room', 'gate', 'lofi', 'chamber'], mix=(0.12, 0.28)),
 ('COMBO', 'DREAM & AMBIENT'): R(thru=(0.85, 1.0), heads=[M|L, L, S|M|L], fb=(3.5, 5.0), sw=(3.0, 3.8), inp=(4.8, 5.8), ins=(0.30, 0.60), rev=['cathedral', 'shimmer', 'hall', 'texture'], mix=(0.30, 0.45), time=(0.55, 0.8), size=(0.55, 0.8)),
 ('COMBO', 'DUB SPACE'):       R(thru=(0.8, 1.0), heads=[M, L, M|L], fb=(5.0, 6.4), sw=(3.4, 4.2), inp=(5.6, 7.0), ins=(0.15, 0.40), rev=['spring', 'plate', 'chamber'], mix=(0.18, 0.32)),
 ('COMBO', 'CINEMATIC'):       R(thru=(0.8, 1.0), heads=[M, L, M|L], fb=(3.5, 5.2), sw=(3.0, 3.8), inp=(5.0, 6.2), ins=(0.20, 0.50), rev=['hall', 'cathedral', 'reverse', 'spring'], mix=(0.25, 0.40), time=(0.5, 0.75), size=(0.5, 0.75)),
 ('COMBO', 'PSYCH & WARP'):    R(thru=(0.9, 1.0), heads=[S|M, M|L, S|L], fb=(3.5, 5.2), sw=(3.4, 4.2), inp=(5.4, 6.8), ins=(0.25, 0.50), rev=['reverse', 'shimmer', 'spring', 'lofi', 'texture'], mix=(0.20, 0.35)),
 ('COMBO', 'EXPERIMENTAL'):    R(thru=(0.9, 1.0), heads=[S|M, M|L, S|M|L, S, L], fb=(5.0, 8.4), sw=(3.4, 4.6), inp=(6.0, 8.0), ins=(0.40, 0.80), rev=['texture', 'reverse', 'gate', 'lofi'], mix=(0.20, 0.35)),
}
# tape character per group: wow, flutter, hiss, age, dropouts, tone (1 = the Copicat's own bandwidth)
TC = {
 'DELAY':           dict(wow=(0, 0.05), flut=(0.05, 0.15), hiss=(0.05, 0.15), age=(0.05, 0.22), drop=(0, 0), tone=(1, 1)),
 ('DELAY', 'DARK & BRIGHT'):  dict(wow=(0, 0.05), flut=(0.05, 0.12), hiss=(0.05, 0.12), age=(0.0, 0.1), drop=(0, 0), tone=(1, 1)),
 ('DELAY', 'AMBIENT & LONG'): dict(wow=(0.06, 0.14), flut=(0.08, 0.18), hiss=(0.05, 0.12), age=(0.1, 0.25), drop=(0, 0), tone=(1, 1)),
 ('DELAY', 'DUB'):            dict(wow=(0.02, 0.08), flut=(0.08, 0.18), hiss=(0.1, 0.2), age=(0.2, 0.4), drop=(0, 0.05), tone=(0.75, 0.95)),
 ('DELAY', 'RUNAWAY'):        dict(wow=(0.03, 0.1), flut=(0.1, 0.2), hiss=(0.08, 0.15), age=(0.15, 0.35), drop=(0, 0.05), tone=(0.85, 1)),
 ('TAPE FX', 'WOW & WARBLE'): dict(wow=(0.35, 0.95), flut=(0.15, 0.35), hiss=(0.2, 0.35), age=(0.25, 0.45), drop=(0.05, 0.15), tone=(0.6, 0.85)),
 ('TAPE FX', 'FLUTTER'):      dict(wow=(0.05, 0.15), flut=(0.55, 1.0), hiss=(0.2, 0.35), age=(0.2, 0.4), drop=(0.03, 0.1), tone=(0.65, 0.9)),
 ('TAPE FX', 'CASSETTE'):     dict(wow=(0.15, 0.35), flut=(0.4, 0.7), hiss=(0.45, 0.65), age=(0.35, 0.6), drop=(0.12, 0.35), tone=(0.3, 0.5)),
 ('TAPE FX', 'VHS'):          dict(wow=(0.2, 0.45), flut=(0.3, 0.55), hiss=(0.5, 0.7), age=(0.4, 0.7), drop=(0.3, 0.7), tone=(0.2, 0.45)),
 ('TAPE FX', 'SATURATION'):   dict(wow=(0.03, 0.1), flut=(0.1, 0.25), hiss=(0.12, 0.25), age=(0.15, 0.35), drop=(0, 0.05), tone=(0.75, 0.92)),
 ('TAPE FX', 'AGED & WORN'):  dict(wow=(0.25, 0.5), flut=(0.3, 0.6), hiss=(0.45, 0.7), age=(0.7, 0.95), drop=(0.55, 0.95), tone=(0.4, 0.7)),
 ('TAPE FX', 'LO-FI'):        dict(wow=(0.2, 0.4), flut=(0.25, 0.5), hiss=(0.5, 0.75), age=(0.45, 0.75), drop=(0.25, 0.5), tone=(0.2, 0.42)),
 ('TAPE FX', 'STUDIO DECK'):  dict(wow=(0.01, 0.05), flut=(0.04, 0.1), hiss=(0.05, 0.12), age=(0.03, 0.12), drop=(0, 0), tone=(1, 1)),
 ('TAPE FX', 'DOUBLING'):     dict(wow=(0.15, 0.35), flut=(0.08, 0.2), hiss=(0.06, 0.14), age=(0.05, 0.18), drop=(0, 0), tone=(0.85, 1)),
 'COMBO':           dict(wow=(0.1, 0.3), flut=(0.15, 0.35), hiss=(0.15, 0.35), age=(0.15, 0.4), drop=(0, 0.15), tone=(0.65, 0.95)),
 ('COMBO', 'VOCALS'):          dict(wow=(0.06, 0.16), flut=(0.1, 0.25), hiss=(0.1, 0.25), age=(0.1, 0.3), drop=(0, 0.05), tone=(0.75, 1)),
 ('COMBO', 'DRUMS & BEATS'):   dict(wow=(0.05, 0.15), flut=(0.15, 0.35), hiss=(0.25, 0.45), age=(0.3, 0.6), drop=(0.1, 0.3), tone=(0.5, 0.8)),
 ('COMBO', 'DREAM & AMBIENT'): dict(wow=(0.18, 0.35), flut=(0.1, 0.25), hiss=(0.15, 0.3), age=(0.2, 0.4), drop=(0, 0.1), tone=(0.65, 0.9)),
 ('COMBO', 'DUB SPACE'):       dict(wow=(0.08, 0.2), flut=(0.15, 0.3), hiss=(0.2, 0.35), age=(0.3, 0.5), drop=(0.05, 0.15), tone=(0.5, 0.75)),
 ('COMBO', 'PSYCH & WARP'):    dict(wow=(0.35, 0.6), flut=(0.2, 0.4), hiss=(0.2, 0.35), age=(0.2, 0.45), drop=(0.05, 0.2), tone=(0.65, 0.9)),
 ('COMBO', 'EXPERIMENTAL'):    dict(wow=(0.3, 0.7), flut=(0.3, 0.7), hiss=(0.3, 0.6), age=(0.4, 0.8), drop=(0.4, 0.85), tone=(0.4, 0.8)),
 ('COMBO', 'CINEMATIC'):       dict(wow=(0.12, 0.3), flut=(0.15, 0.3), hiss=(0.2, 0.35), age=(0.3, 0.5), drop=(0.05, 0.2), tone=(0.6, 0.85)),
}
# named presets that need a particular tape
TC_NAME = {
 'SEASICK': dict(wow=1.0), 'MELTING': dict(wow=1.0, age=0.5), 'GENTLE WOW': dict(wow=0.3), 'LAZY WOW': dict(wow=0.4), 'DRUNK DECK': dict(wow=0.85, flut=0.4),
 'WARP DRIVE': dict(wow=0.7, flut=0.5), 'CAPSTAN BUZZ': dict(flut=1.0), 'JITTERBUG': dict(flut=1.0, wow=0.15), 'MOTH WING': dict(flut=0.6),
 'CHROME CASS': dict(tone=0.55, hiss=0.4, drop=0.1, flut=0.45, wow=0.15), 'FERRIC TYPE I': dict(tone=0.38, hiss=0.62), 'HI-SPEED DUB': dict(tone=0.5, wow=0.12),
 'C-90 WALKMAN': dict(wow=0.38, flut=0.6, tone=0.4), 'MIXTAPE 87': dict(hiss=0.6, age=0.55, tone=0.36, drop=0.3),
 'DICTAPHONE': dict(tone=0.2, hiss=0.75, age=0.6, wow=0.3), 'ANSWERPHONE': dict(tone=0.12, hiss=0.7, age=0.8, drop=0.3),
 'VHS HIFI': dict(tone=0.55, hiss=0.45, drop=0.25, wow=0.18), 'VHS LP MODE': dict(tone=0.15, hiss=0.7, wow=0.45), 'REWIND HISS': dict(hiss=0.85), 'TRACKING ERR': dict(drop=1.0, wow=0.45),
 'WORN VHS': dict(drop=0.9, age=0.8, tone=0.2), 'BLANK TAPE': dict(hiss=0.95, tone=0.3),
 'AM RADIO': dict(tone=0.12, hiss=0.6, age=0.7), 'PHONE LINE': dict(tone=0.05, hiss=0.5, age=1.0), 'TRANSISTOR': dict(tone=0.22, age=0.6),
 'SHEDDING': dict(drop=1.0, age=0.8), 'BROKEN LEADER': dict(drop=0.95), 'STRETCHED': dict(wow=0.6, age=0.7), 'FORGOTTEN': dict(age=1.0, hiss=0.7),
 '30 IPS': dict(wow=0.0, flut=0.02, hiss=0.02, age=0.0), '15 IPS': dict(wow=0.0, flut=0.03, hiss=0.04, age=0.0), '7.5 IPS': dict(age=0.12, hiss=0.12, flut=0.08),
 'FLANGE HINT': dict(wow=0.5, flut=0.05), 'TAPE CHORUS': dict(wow=0.4, flut=0.15), 'STEREO SMEAR': dict(wow=0.45),
 'LO-FI VOX': dict(tone=0.4, hiss=0.4, age=0.45), 'RADIO VOX': dict(tone=0.25, age=0.55), 'BROKEN TAPE': dict(drop=1.0, wow=0.5),
 'DEGRADE': dict(age=0.95, drop=0.7, hiss=0.7, tone=0.35), 'GLITCH REEL': dict(drop=1.0, flut=0.8), 'MELTING CLOCK': dict(wow=0.8),
 'UNDERWATER': dict(age=0.8, wow=0.15), 'MUFFLED': dict(age=0.7), 'DARK ECHO': dict(age=0.55), 'BASEMENT': dict(age=0.5, hiss=0.2),
 'MIDNIGHT': dict(age=0.45), 'SMOKE ROOM': dict(age=0.4, hiss=0.2),
}
TC_MAX = dict(wow=1.0, flut=1.0, hiss=1.0, age=1.0, drop=1.0, tone=1.0)

# the first presets in the list are the machine's classic sounds, set by hand
CLASSIC = {   # heads, feedback, swell (dry/wet), input, reverb family, reverb mix
 'SLAPBACK':     (S,     0.8, 3.6, 5.4, 'room',   0.0),
 'S HEAD ECHO':  (S,     2.8, 3.2, 5.2, 'room',   0.0),
 'M HEAD ECHO':  (M,     2.8, 3.2, 5.2, 'room',   0.0),
 'L HEAD ECHO':  (L,     2.6, 3.0, 5.2, 'room',   0.0),
 'HEAD S+M':     (S|M,   2.4, 3.2, 5.2, 'room',   0.0),
 'HEAD M+L':     (M|L,   2.4, 3.0, 5.2, 'room',   0.0),
 'ALL HEADS':    (S|M|L, 1.8, 3.0, 5.2, 'room',   0.0),
 'S+L GALLOP':   (S|L,   2.4, 3.2, 5.2, 'room',   0.0),
 'SIXTIES ECHO': (M,     3.4, 3.4, 5.6, 'spring', 0.12),
 'INSTRO ECHO':  (M,     3.0, 3.6, 5.4, 'spring', 0.15),
 'SURF ECHO':    (S|M,   2.6, 3.4, 5.6, 'spring', 0.22),
 'VOCAL ECHO':   (L,     2.2, 2.6, 5.0, 'plate',  0.15),
}
NAMED_HEADS = {'HEAD S+M': S|M, 'HEAD M+L': M|L, 'ALL HEADS': S|M|L, 'S+L GALLOP': S|L, 'TRIPLET RUN': S|M|L, 'HORSE TROT': S|L}

def loop_gain(k):   # same taper as the engine's FEEDBACK knob
    t = min(max(k, 0.0), 10.0)
    if t <= 5.0: return 0.86 * (t / 5.0) ** 1.1
    if t <= 8.5: return 0.86 + 0.14 * ((t - 5.0) / 3.5) ** 0.9
    return 1.0 + 0.35 * ((t - 8.5) / 1.5) ** 1.2

def rr(a, b, q=0.1):
    return round(random.uniform(a, b) / q) * q

# PITCH dial: harmonised echoes on 60 presets (3rds, 4ths, 5ths, 7ths, 9ths, 11ths)
PITCH = {}   # the PITCH dial now tunes the whole machine: factory presets are all at 0 semitones
# reverb switched off on 25 presets in every section (a quarter), spread through each group
REV_OFF = {('DELAY', 'CLASSIC'): 12, ('DELAY', 'SLAPBACK'): 6, ('DELAY', 'RHYTHMIC'): 4, ('DELAY', 'ECHO'): 3,
           ('TAPE FX', 'SATURATION'): 6, ('TAPE FX', 'STUDIO DECK'): 5, ('TAPE FX', 'DOUBLING'): 4, ('TAPE FX', 'CASSETTE'): 3,
           ('TAPE FX', 'VHS'): 3, ('TAPE FX', 'LO-FI'): 2, ('TAPE FX', 'AGED & WORN'): 2,
           ('COMBO', 'VOCALS'): 4, ('COMBO', 'GUITAR'): 4, ('COMBO', 'KEYS & SYNTH'): 3, ('COMBO', 'DRUMS & BEATS'): 5,
           ('COMBO', 'DUB SPACE'): 2, ('COMBO', 'PSYCH & WARP'): 3, ('COMBO', 'EXPERIMENTAL'): 4}   # value: how many in the group
def rev_off_idx(n_off, n_items): return {int((i + 0.5) * n_items / n_off) for i in range(n_off)}

presets, groups_out = [], []
for ci, (cat, groups) in enumerate(CATS.items()):
    gnames = []
    for gi, (gname, items) in enumerate(groups):
        gnames.append(gname)
        rc = RECIPE[(cat, gname)]
        rot = random.randrange(len(rc['heads']))
        for k, (name, speed) in enumerate(items):
            ki = k
            h = NAMED_HEADS.get(name, rc['heads'][(rot + k) % len(rc['heads'])])
            p = dict(name=name, cat=ci, grp=gi, speed=float(speed))
            p['input'] = rr(*rc['inp']); p['swell'] = rr(*rc['sw']); p['feedback'] = rr(*rc['fb'])
            p['instab'] = round(random.uniform(*rc['ins']), 2)
            p['thru'] = round(random.uniform(*rc['thru']), 2)
            tc = TC.get((cat, gname), TC.get(cat))
            for k in ('wow', 'flut', 'hiss', 'age', 'drop', 'tone'):
                p[k] = round(random.uniform(*tc[k]), 2)
            for k, v in TC_NAME.get(name, {}).items(): p[k] = v
            if p['speed'] >= 1.9 and cat == 'TAPE FX' and gname not in ('DOUBLING',): p['tone'] = min(1.0, p['tone'] + 0.1)
            p['s'], p['m'], p['l'] = int(bool(h & S)), int(bool(h & M)), int(bool(h & L))
            nh = p['s'] + p['m'] + p['l']
            runaway = gname == 'RUNAWAY' or p['feedback'] >= 8.5
            # slower tape = longer echoes: ease the feedback so the trails stay musical
            if not runaway and speed < 0.75: p['feedback'] = round(max(0.0, p['feedback'] - 0.4), 1)
            # more heads add loop gain: back off unless it is meant to run away
            if not runaway and nh >= 2 and p['feedback'] > 5.0: p['feedback'] = round(p['feedback'] - 0.35 * (nh - 1), 1)
            if runaway and nh >= 2: p['feedback'] = round(max(8.6, p['feedback'] - 0.3 * (nh - 1)), 1)
            if not runaway:
                # heads that are all switched on add up in the loop: keep the total repeat gain below 1 so trails fade
                cap = {'AMBIENT & LONG': 0.80, 'AMBIENT': 0.84, 'DUB': 0.95, 'DUB SPACE': 0.95, 'DREAM & GAZE': 0.88}.get(gname, 0.90)
                while p['feedback'] > 0 and nh * loop_gain(p['feedback']) > cap:
                    p['feedback'] = round(p['feedback'] - 0.1, 1)
            if name in CLASSIC:
                h_, fb_, sw_, in_, fam_, rm_ = CLASSIC[name]
                p['s'], p['m'], p['l'] = int(bool(h_ & S)), int(bool(h_ & M)), int(bool(h_ & L))
                p['feedback'], p['swell'], p['input'] = fb_, sw_, in_
                rc = dict(rc, rev=[fam_], mix=(rm_, rm_))
            p['rev'] = REMAP[pick_rev(rc['rev'])]
            p['rmix'] = round(random.uniform(*rc['mix']), 2)
            rc = RECIPE[(cat, gname)]
            p['rtime'] = round(random.uniform(*rc.get('time', (0.35, 0.65))), 2)
            p['rsize'] = round(random.uniform(*rc.get('size', (0.35, 0.65))), 2)
            p['pitch'] = 0
            if (cat, gname) in PITCH:
                iv, every = PITCH[(cat, gname)]
                if ki % every == 0 and ki // every < len(iv): p['pitch'] = iv[ki // every]
            p['revon'] = 1
            if (cat, gname) in REV_OFF:
                if ki in rev_off_idx(REV_OFF[(cat, gname)], len(items)): p['revon'] = 0
            out = 5.0 - 0.45 * (p['input'] - 5.0) - (0.6 if p['feedback'] > 7.0 else 0.0)
            p['output'] = round(min(6.5, max(2.6, out)), 1)
            presets.append(p)
    groups_out.append(gnames)
assert len(presets) == 300
# the very first preset: the machine's showpiece - the whole signal through worn tape, two heads echoing
presets[0].update(dict(name='KNIGHT ECHO', input=6.3, swell=4.6, feedback=2.7, speed=1.0, instab=0.22, thru=1.0,
                       s=0, m=1, l=1, rev=22, rtime=0.55, rsize=0.5, rmix=0.2, pitch=0, revon=1,
                       wow=0.22, flut=0.3, hiss=0.22, age=0.3, drop=0.05, tone=0.82))
# output trims measured by the preset scan (tools/output_trim.json): every preset lands near the same loudness
import os
if os.path.exists('tools/output_trim.json'):
    trim = json.load(open('tools/output_trim.json'))
    for p in presets:
        if p['name'] in trim: p['output'] = trim[p['name']]

# every preset must differ from every other in its settings
keys = set()
for p in presets:
    k = (p['input'], p['swell'], p['feedback'], p['speed'], p['instab'], p['thru'], p['s'], p['m'], p['l'], p['rev'], p['rmix'], p['wow'], p['age'])
    assert k not in keys, p['name']
    keys.add(k)

with open('Source/Presets.h', 'w') as f:
    f.write('// Generated by tools/make_presets.py - 300 factory presets (TAPE FX / DELAY / COMBO).\n#pragma once\n\n')
    f.write('struct FactoryPreset\n{\n    const char* name; int category; int group;  // category: 0 combo, 1 delay, 2 tape fx\n'
            '    float input, swell, feedback, output;      // panel knobs 0..10 (swell = dry/wet)\n'
            '    float speed, instability, thru;            // tape speed (x original), motor instability 0..1, through tape 0..1\n'
            '    int s, m, l;                               // head buttons\n    int reverb; float revTime, revSize, revMix;\n'
            '    float wow, flutter, hiss, age, dropouts, tone;   // tape character 0..1 (tone 1 = full bandwidth)\n'
            '    int pitch, revOn;                          // echo pitch (semitones), reverb switched on\n};\n\n')
    f.write('static constexpr int kNumFactoryPresets = 300;\nstatic constexpr int kNumCategories = 3;\n')
    f.write('static const char* const kCategoryNames[kNumCategories] = { %s };\n' % ', '.join('"%s"' % c for c in CATS))
    for ci, g in enumerate(groups_out):
        f.write('static const char* const kGroupNames%d[%d] = { %s };\n' % (ci, len(g), ', '.join('"%s"' % x for x in g)))
    f.write('static const char* const* const kGroupNames[kNumCategories] = { kGroupNames0, kGroupNames1, kGroupNames2 };\n')
    f.write('static const FactoryPreset kFactoryPresets[kNumFactoryPresets] = {\n')
    for p in presets:
        f.write('    {{ "{name}", {cat}, {grp}, {input:.1f}f, {swell:.1f}f, {feedback:.1f}f, {output:.2f}f, {speed:.3f}f, {instab:.2f}f, {thru:.2f}f, {s}, {m}, {l}, {rev}, {rtime:.2f}f, {rsize:.2f}f, {rmix:.2f}f, {wow:.2f}f, {flut:.2f}f, {hiss:.2f}f, {age:.2f}f, {drop:.2f}f, {tone:.2f}f, {pitch}, {revon} }},\n'.format(**p))
    f.write('};\n')
print('pitch', sum(1 for p in presets if p['pitch']), 'reverb off', sum(1 for p in presets if not p['revon']))
print('presets', len(presets), 'reverbs used', len(used_rev), 'of', len(REV))
