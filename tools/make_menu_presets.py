# Preset menu layout: 3 columns x 100 presets, grouped by style, each with a tape speed.
# Writes Source/MenuPresets.h (names / groups / speeds; the sound settings are added in a later step).
CATS = {
 'COMBO': [
  # tape character + echo + reverb, sorted by what you'd use them on
  ('VOCALS', [('DREAM VOX',.8),('RADIO VOX',1.1),('THROW VOX',1),('HAZY HOOK',.9),('CHOIR ECHO',.7),('WHISPER TAPE',.8),
              ('OLD SOUL',1),('LO-FI VOX',1.2),('BALLAD TAPE',.8),('ADLIB ECHO',1.1),('DOUBLE VOX',1.6),('VELVET VOX',.9)]),
  ('GUITAR', [('SURF SPACE',1.1),('INDIE JANGLE',1.3),('SHOEGAZE GTR',.7),('DESERT TWANG',.8),('PSYCH LEAD',1),('SOLO TAPE',1),
              ('SKANK DUB',1.2),('CLEAN SHIMMER',.9),('SLIDE ECHO',.8),('BLUES ROOM',1),('ARP WASH',.9),('FUZZ ECHO',1.2)]),
  ('KEYS & SYNTH', [('RHODES HAZE',.8),('PIANO TAPE',.9),('PAD WASH',.6),('SYNTH DRIFT',.7),('ORGAN ECHO',1),('MELLO TAPE',.8),
                    ('ARP SPACE',1.2),('SYNTH LEAD',1.1),('WURLI WOBBLE',.9),('CHORD MELT',.6),('BELL TRAILS',1.3),('POLY HAZE',.7)]),
  ('DRUMS & BEATS', [('BOOM BAP ECHO',1),('SNARE SPACE',1.2),('DUSTY LOOP',.9),('MPC DUB',1.1),('BREAK TAPE',1),('HATS ECHO',1.6),
                     ('CRATE DIGGER',.8),('TAPE STACK',1),('LOFI KIT',.9),('ROOM KIT',1.2),('DUB DRUMS',.8),('PERC TRAIL',1.4)]),
  ('DREAM & AMBIENT', [('DREAM POP',.7),('SLOW BLOOM',.6),('FOG BANK',.5),('AURORA',.6),('OCEAN TAPE',.6),('NEBULA',.5),
                       ('LULLABY',.8),('FROZEN LAKE',.5),('SOFT FOCUS',.9),('GLIDE',.7),('EMBERS',.7),('FOREST FLOOR',.8)]),
  ('DUB SPACE', [('SPACE DUB',.7),('ROOTS RADIO',1),('SOUND SYSTEM',1),('ECHO CHAMBER',.9),('DUBPLATE',1.1),('VERSION',.8),
                 ('SIREN SPACE',.6),('ARK ECHO',.8),('LION DUB',1),('STAR DUB',.6)]),
  ('CINEMATIC', [('NOIR',.7),('WESTERN DUSK',.6),('SPY THEME',1.1),('SCI-FI 70S',1.2),('HAUNTED',.5),('GHOST TOWN',.6),
                 ('MOTEL NEON',.8),('END CREDITS',.6),('FLASHBACK',.7),('SLOW MOTION',.5)]),
  ('PSYCH & WARP', [('PSYCH OUT',1),('ACID TAPE',.9),('KALEIDOSCOPE',.8),('MELTING CLOCK',.6),('WARP ECHO',1.1),('TIME SLIP',1.2),
                    ('LAVA LAMP',.6),('ORBIT',1),('PAISLEY',1.1),('MIRAGE',.7)]),
  ('EXPERIMENTAL', [('BROKEN TAPE',1),('GLITCH REEL',1.5),('TAPE CHAOS',1.2),('STUTTER',2),('MACHINE GHOST',.6),('CIRCUIT BENT',1.6),
                    ('DEGRADE',.7),('ERROR LOOP',1.3),('ROBOT TAPE',2),('KNIGHTCAT',1)]),
 ],
 'DELAY': [
  # classic Copicat sounds first: the three heads (halo / echo / repeat), slapback and the head combinations
  ('CLASSIC', [('SLAPBACK',1),('S HEAD ECHO',1),('M HEAD ECHO',1),('L HEAD ECHO',1),('HEAD S+M',1),('HEAD M+L',1),
               ('ALL HEADS',1),('S+L GALLOP',1),('SIXTIES ECHO',1),('INSTRO ECHO',1),('SURF ECHO',1.1),('VOCAL ECHO',1)]),
  ('SLAPBACK', [('SUN SLAP',1.1),('ROCKABILLY',1.2),('MEMPHIS',1),('TIGHT SLAP',1.6),('HONKY TONK',1),('CHICKEN PICK',1.4),
                ('TWANG SLAP',1.3),('VOX SLAP',1.5),('SNARE SLAP',1.8),('DOUBLE SLAP',1.2)]),
  ('ECHO', [('BEAT GROUP',1.2),('MERSEY',1),('CLUB ECHO',.9),('BALLAD',.8),('CROONER',.9),('WESTERN',.8),
            ('LONELY RIDER',.7),('LEAD LINE',1.1),('DINER JUKE',.9),('QUARTER ECHO',.9),('DOTTED EIGHT',1),('SHUFFLE',1)]),
  ('MULTI-HEAD', [('TRIPLET RUN',1.1),('HEAD SHUFFLE',.9),('CASCADE',.8),('STAIRCASE',1.3),('HORSE TROT',1.5),('CLOCKWORK',1.4),
                  ('TRAIN TRACKS',1.6),('POLY TAP',.7),('GALLOP',1.2),('STRUT',1)]),
  ('RHYTHMIC', [('PULSE',1.5),('HEARTBEAT',.8),('MOTORIK',1.4),('SYNCOPATE',1.1),('STOMP',1.6),('RICOCHET',1.7),
                ('BOUNCE',1.6),('CHATTER',2)]),
  ('DUB', [('DUB SIREN',.7),('KINGSTON',1),('ROCKERS',.9),('STEPPERS',1.1),('SKANK ECHO',1.2),('BASS CULTURE',.6),
           ('YARD TAPE',.8),('MELODICA DUB',1),('ONE DROP',.9),('DUB WISE',.7),('RUBADUB',1.3),('HEAVY HEAVY',.5)]),
  ('DARK & BRIGHT', [('DARK ECHO',.7),('UNDERWATER',.5),('MUFFLED',.6),('BASEMENT',.8),('MIDNIGHT',.7),('SMOKE ROOM',.9),
                     ('SPARKLE',2),('CRISP ECHO',1.8),('PING',2),('GLASS TAPS',1.9),('SHORT BURST',2),('SNAP',2)]),
  ('AMBIENT & LONG', [('LONG HALL',.8),('DRIFT ECHO',.7),('ENDLESS',.6),('SKY TAPE',.7),('SLOW RAIN',.6),('DEEP SPACE',.6),
                      ('NIGHT FALL',.8),('FAR AWAY',.7),('CLOUD ECHO',.8),('VAPOR TRAIL',.6),('MEMORY LANE',.9),('HORIZON',.7)]),
  ('RUNAWAY', [('RUNAWAY',1),('SELF OSC',.8),('SPIRAL',1.2),('MELTDOWN',.6),('WALL OF ECHO',.9),('FEEDBACK LOOP',1),
               ('ON THE EDGE',1.1),('TAPE STORM',.7),('SCREAMER',1.5),('BLACK HOLE',.5),('FLICKER ECHO',1.8),('COAL MINE',.5)]),
 ],
 'TAPE FX': [
  ('WOW & WARBLE', [('SEASICK',.6),('GENTLE WOW',1),('WARPED REEL',.7),('MELTING',.5),('WOBBLE BOARD',1.2),('SLOW SWAY',.8),
                    ('DRUNK DECK',.9),('TIDE POOL',.6),('LAZY WOW',1),('WARBLE PAD',.7),('ROLLING DECK',1.4),('WARP DRIVE',2)]),
  ('FLUTTER', [('FLUTTER ONE',1),('FAST FLUTTER',1.6),('NERVOUS REEL',1.3),('CAPSTAN BUZZ',1.8),('SHIVER',1.5),('JITTERBUG',2),
               ('MOTH WING',.9),('HUMMINGBIRD',1.7)]),
  ('CASSETTE', [('C-90 WALKMAN',1),('CHROME CASS',1.2),('FERRIC TYPE I',1),('BEDROOM 4TRK',.8),('MIXTAPE 87',1),('CAR STEREO',1.1),
                ('BOOMBOX',1.3),('HI-SPEED DUB',2),('DICTAPHONE',.6),('ANSWERPHONE',.5)]),
  ('VHS', [('VHS HIFI',1),('VHS LP MODE',.5),('TRACKING ERR',.7),('PAUSE BUTTON',.9),('LATE NIGHT TV',.8),('RENTAL COPY',1),
           ('CAMCORDER 89',1.2),('AEROBICS TAPE',1.5),('WORN VHS',.6),('CRT GLOW',1),('BLANK TAPE',.7),('REWIND HISS',1.8)]),
  ('SATURATION', [('WARM GLUE',1),('HOT TO TAPE',1.2),('PRINT HOT +6',1),('CRUSHED IRON',.8),('SOFT CLIP',1.5),('BUS BAKE',1),
                  ('GOLDEN DRIVE',1.3),('OXIDE HEAT',.9),('THICK TAPE',.7),('FAT BOTTOM',.5),('SMOOTH ROUND',2),('RED LINE',1.6)]),
  ('AGED & WORN', [('DUSTY REEL',.8),('ATTIC FIND',.7),('STRETCHED',.6),('SHEDDING',1),('BAKED TAPE',.9),('OLD SPLICE',1.1),
                   ('MOULDY LOOP',.6),('SUNBURNT',1.2),('FADING PRINT',.8),('FORGOTTEN',.5),('BROKEN LEADER',1),('LAST PLAY',.7)]),
  ('LO-FI', [('LO-FI BEATS',.8),('DUSTY SAMPLER',.9),('BEDROOM POP',1),('CHILLHOP',.7),('MPC TAPE',1.1),('TAPE BUS',.9),
             ('LOOP DIGGER',.8),('SUNDAY TAPES',.6),('RADIO DREAMS',1),('TRANSISTOR',1.3),('AM RADIO',1.5),('PHONE LINE',2)]),
  ('STUDIO DECK', [('MASTER TAPE',1),('HALF INCH',1),('15 IPS',1),('30 IPS',2),('7.5 IPS',.5),('STUDIO DECK',1.2),
                   ('MIX GLUE',1),('PRINT MASTER',1.1),('VELVET',.8),('AIR & SILK',1.4)]),
  ('DOUBLING', [('ADT DOUBLE',2),('WIDE DOUBLE',2),('THICKENER',1.8),('TAPE CHORUS',1.6),('FLANGE HINT',2),('VOX DOUBLER',2),
                ('TWIN TRACK',1.9),('GHOST TWIN',1.7),('CHORUSED',1.5),('STEREO SMEAR',2),('BUTTER',1.8),('AUTO DOUBLE',2)]),
 ]
}
if __name__ != '__main__':
    pass
names = set(); out = []
for ci, (cat, groups) in enumerate(CATS.items()):
    n = sum(len(v) for _, v in groups)
    assert n == 100, (cat, n)
    for gi, (gname, items) in enumerate(groups):
        assert len(gname) <= 16, gname
        for (nm, sp) in items:
            assert len(nm) <= 13, nm
            assert nm not in names, nm
            names.add(nm)
            out.append((nm, ci, gi, sp))
h = ['#pragma once', '// generated by tools/make_menu_presets.py', '',
     'struct MenuPreset { const char* name; int cat; int group; float speed; };',
     'static constexpr int kNumMenuPresets = %d;' % len(out),
     'static const char* const kMenuCats[3] = { "TAPE FX", "DELAY", "COMBO" };']
for ci, (cat, groups) in enumerate(CATS.items()):
    h.append('static const char* const kMenuGroups%d[%d] = { %s };' % (ci, len(groups), ', '.join('"%s"' % g for g, _ in groups)))
h.append('static const char* const* const kMenuGroups[3] = { kMenuGroups0, kMenuGroups1, kMenuGroups2 };')
h.append('static const MenuPreset kMenuPresets[kNumMenuPresets] = {')
for nm, ci, gi, sp in out:
    h.append('    { "%s", %d, %d, %.2ff },' % (nm, ci, gi, sp))
h.append('};')
pass  # names are written into Presets.h by make_presets.py
print('ok', len(out))
