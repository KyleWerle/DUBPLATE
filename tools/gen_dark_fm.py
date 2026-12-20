#!/usr/bin/env python3
# DARK-1: generates firmware/src/resources/fm6_dark.h: forty-eight original six-operator FM voices as 128-byte packed DX7 records.
# Written for DARK-1 (no third-party patch data).  Operators are given as op1..op6; the record stores op6 first.
import sys, os
ENV = {  # (rates R1-R4, levels L1-L4)
 'perc':  ((99, 62, 35, 50), (99, 70, 0, 0)),
 'pluck': ((99, 78, 45, 60), (99, 55, 0, 0)),
 'tail':  ((99, 40, 22, 38), (99, 75, 35, 0)),
 'sus':   ((70, 40, 50, 42), (99, 96, 90, 0)),
 'swell': ((32, 36, 50, 36), (99, 99, 94, 0)),
 'organ': ((99, 99, 99, 72), (99, 99, 99, 0)),
 'brass': ((46, 60, 50, 55), (99, 92, 80, 0)),
 'bell':  ((99, 38, 20, 36), (99, 72, 30, 0)),
 'bow':   ((50, 45, 50, 40), (99, 94, 85, 0)),
 'mod_dec': ((99, 50, 30, 50), (99, 45, 12, 0)),
 'mod_hold': ((75, 60, 50, 50), (99, 90, 85, 0)),
 'mod_fall': ((99, 35, 28, 45), (99, 40, 0, 0)),
 # the block plucks: a click (a fall of 12-16 dB in about 5 ms) over a quiet body that is gone by about 100 ms
 'click':   ((99, 80, 58, 60), (99, 76, 0, 0)),
 'mod_click': ((99, 85, 55, 60), (99, 70, 0, 0)),
 'tick':    ((99, 84, 60, 60), (99, 0, 0, 0)),        # the knock on top of the click: gone in 4-5 ms
 'slap':    ((99, 80, 57, 60), (99, 80, 0, 0)),        # a click with more body
 'hollow':  ((99, 80, 50, 60), (99, 88, 0, 0)),        # a soft click over a longer ring
 # the melodic voices: a body that falls to silence at its own rate, the top (the modulators) faster
 'string':  ((99, 44, 40, 60), (99, 0, 0, 0)),        # FILAMENT: 1/e about 180 ms
 'mod_string': ((99, 54, 40, 60), (99, 0, 0, 0)),     # its top, about three times faster
 'pizz':    ((99, 50, 40, 60), (99, 0, 0, 0)),        # a short string: 1/e about 90 ms
 'mod_pizz': ((99, 60, 40, 60), (99, 0, 0, 0)),
 'koto':    ((99, 41, 40, 60), (99, 0, 0, 0)),        # a long string: 1/e about 240 ms
 'felt':    ((74, 46, 40, 60), (99, 0, 0, 0)),        # MOSS: a soft onset (5-9 ms), 1/e about 130 ms
 'mod_felt': ((70, 52, 40, 60), (99, 0, 0, 0)),
 'hum':     ((72, 44, 40, 60), (99, 0, 0, 0)),
 'mkey':    ((99, 75, 47, 60), (99, 91, 0, 0)),       # a muted key: a thump 6 dB over a 1/e of about 110 ms
 'neon':    ((99, 48, 40, 60), (99, 0, 0, 0)),
 'mod_neon': ((99, 56, 40, 60), (99, 40, 0, 0)),
 'skank':   ((99, 54, 50, 60), (99, 0, 0, 0)),        # a dub chop: 1/e about 65 ms
 'phantom': ((68, 46, 40, 60), (99, 0, 0, 0)),        # PHANTOM: a slower onset (8-12 ms)
 'mod_bloom': ((52, 42, 40, 60), (99, 0, 0, 0)),      # the index swells after the onset, then falls
 'drop':    ((99, 48, 40, 60), (99, 0, 0, 0)),        # DROPLET: 1/e about 110 ms
 'alloy':   ((99, 56, 40, 60), (99, 0, 0, 0)),        # ALLOY: 1/e about 45 ms
 'flute':   ((70, 40, 40, 60), (99, 0, 0, 0)),        # a breathy onset, 1/e about 270 ms
 # a held flute, worn keys, a siren, a reed, a muted string, a plucked box, a vibraphone (their breath, dust and pick noise: fm6.inc
 # FM_AIR)
 'fl_body': ((45, 50, 30, 50), (99, 93, 90, 0)),      # a held flute: an onset of 10-25 ms, settling 3 dB, held to the key's release
 'mod_fl':  ((58, 45, 30, 50), (99, 84, 80, 0)),      # its top: up with the onset, then settling darker
 'dkey':    ((99, 52, 40, 60), (99, 0, 0, 0)),        # a worn key: 1/e about 65 ms
 'mod_dkey': ((99, 62, 40, 60), (99, 0, 0, 0)),
 'siren':   ((99, 47, 40, 60), (99, 0, 0, 0)),        # a chirp: 1/e about 85 ms (its sweep: the pitch EG)
 'mod_siren': ((99, 55, 40, 60), (99, 0, 0, 0)),
 'reed':    ((88, 58, 45, 60), (99, 86, 0, 0)),       # a reed chop: an onset of 3-5 ms, a short hold falling away
 'mod_reed': ((80, 60, 45, 60), (99, 80, 0, 0)),
 'mute':    ((99, 78, 52, 60), (99, 84, 0, 0)),       # a palm-muted string: the pick, then a damped body
 'box':     ((99, 75, 49, 60), (99, 88, 0, 0)),       # a plucked tongue on a box: the knock, then a woody ring
 'vibe':    ((96, 60, 36, 45), (99, 90, 0, 0)),       # a vibraphone bar: a long ring
 'vibe4':   ((96, 50, 40, 60), (99, 0, 0, 0)),        # its fourth partial, dying first
}
def op(fc, ff=0, ol=99, env='sus', det=7, kvs=2, rs=2, ams=0):
    return dict(fc=fc, ff=ff, ol=ol, env=env, det=det, kvs=kvs, rs=rs, ams=ams)
FLAT = ((99, 99, 99, 99), (50, 50, 50, 50))
def rec(name, alg, fb, ops, tr=24, lfo=(35, 0, 0, 0, 0, 0, 3), peg=FLAT):
    assert len(ops) == 6 and 0 <= alg < 32
    b = []
    for n in range(6, 0, -1):               # op6 first
        o = ops[n - 1]
        r, l = ENV[o['env']]
        b += list(r) + list(l)
        b += [39, 0, 0]                      # breakpoint C3, no scaling
        b += [0]                             # curves
        b += [o['rs'] | (o['det'] << 3)]
        b += [o['ams'] | (o['kvs'] << 2)]
        b += [o['ol']]
        b += [(o['fc'] << 1) | 0]            # ratio mode
        b += [o['ff']]
    b += list(peg[0]) + list(peg[1])         # the pitch EG (rates, levels; level 50 is the note, 32 steps an octave)
    b += [alg, fb | 8]                       # algorithm, feedback + osc key sync
    sp, de, pmd, amd, sy, wv, pm = lfo
    b += [sp, de, pmd, amd, (sy | (wv << 1) | (pm << 4))]
    b += [tr]
    nm = (name + ' ' * 10)[:10]
    b += [ord(c) for c in nm]
    assert len(b) == 128, len(b)
    return name, b
Z = lambda: op(1, 0, 0)                      # a silent operator
V = []
# algorithm numbers below are 0-based (alg 5 = 4)
V.append(rec('TINE EP', 4, 4, [op(1,0,92,'tail'), op(1,0,70,'mod_dec'), op(1,0,90,'tail'), op(14,0,62,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('GLS TOLL', 4, 0, [op(1,0,92,'bell'), op(35,40,72,'mod_fall'), op(2,0,70,'bell'), op(7,70,66,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('SUB PULSE', 21, 5, [op(1,0,99,'sus'), op(1,0,88,'mod_hold'), op(1,0,70,'mod_hold'), op(1,0,0), op(1,0,0), op(2,0,60,'mod_dec')], tr=12))
V.append(rec('DREAD GUT', 4, 3, [op(1,0,94,'string'), op(1,0,80,'mod_string'), op(1,0,82,'string',det=9), op(3,0,66,'mod_click'), op(5,0,70,'tick'), op(9,0,76,'tick')], tr=12))
V.append(rec('DEWDROP', 4, 0, [op(1,0,94,'drop'), op(1,0,62,'tick'), op(2,0,70,'pizz'), op(1,0,50,'tick'), op(1,0,0), op(1,0,0)]))
V.append(rec('LOG SKIN', 4, 6, [op(0,50,96,'perc'), op(0,40,78,'mod_fall'), op(1,0,70,'perc'), op(3,50,58,'mod_fall'), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('MELODICA', 4, 0, [op(1,0,92,'reed'), op(1,0,88,'mod_reed'), op(2,0,70,'reed',det=9), op(1,0,80,'mod_reed'), op(1,0,0), op(1,0,0)]))
V.append(rec('BONE PICK', 4, 5, [op(1,0,92,'slap'), op(3,0,74,'mod_click'), op(1,0,86,'click'), op(5,0,66,'mod_click'), op(5,0,84,'tick'), op(9,0,88,'tick')]))
V.append(rec('FELT KEY', 4, 0, [op(1,0,94,'felt'), op(1,0,72,'mod_felt'), op(2,0,76,'felt'), op(1,0,60,'mod_felt'), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('IRON BASS', 21, 7, [op(1,0,99,'sus'), op(1,0,84,'mod_hold'), op(1,0,0), op(1,0,0), op(1,0,0), op(1,0,82,'mod_dec')], tr=12))
V.append(rec('DUB VIBES', 4, 0, [op(1,0,92,'vibe',ams=3), op(1,0,60,'mod_felt'), op(4,0,62,'vibe4',ams=3), op(1,0,0), op(10,0,46,'tick'), op(1,0,0)], lfo=(20, 0, 0, 45, 0, 4, 0)))
V.append(rec('HOLLOW WD', 4, 2, [op(1,0,94,'hollow'), op(2,0,74,'mod_fall'), op(1,0,82,'click'), op(5,0,60,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('CLAV BITE', 4, 7, [op(1,0,92,'pluck'), op(2,0,80,'mod_fall'), op(1,0,86,'pluck'), op(5,0,72,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('FUNRL STR', 31, 4, [op(1,0,74,'bow',det=5), op(1,0,70,'bow',det=9), op(1,0,66,'bow',det=7), op(2,0,48,'bow'), op(1,0,64,'bow',det=10), op(1,0,56,'bow',det=4)]))
V.append(rec('SHARD BAR', 4, 6, [op(1,0,92,'alloy'), op(2,38,78,'alloy'), op(5,8,80,'mod_pizz'), op(3,0,60,'mod_pizz'), op(7,0,70,'tick'), op(11,0,80,'tick')]))
V.append(rec('WRAITH', 4, 0, [op(1,0,92,'phantom'), op(2,1,74,'mod_bloom'), op(1,0,82,'phantom',det=10), op(1,0,64,'mod_bloom'), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('DIRGE HRP', 4, 1, [op(1,0,94,'pluck'), op(2,0,70,'mod_fall'), op(1,0,86,'tail'), op(3,0,58,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('DEAD KAL', 4, 6, [op(1,0,94,'click'), op(5,40,76,'mod_click'), op(1,0,0), op(1,0,0), op(3,0,88,'tick'), op(7,0,80,'tick')]))
V.append(rec('AIR FLUTE', 4, 0, [op(1,0,92,'fl_body'), op(1,0,64,'mod_fl'), op(2,0,66,'fl_body',det=9), op(1,0,0), op(3,0,56,'fl_body',det=5), op(1,0,0)], lfo=(30, 45, 9, 0, 0, 4, 3)))
V.append(rec('RUST PANS', 4, 3, [op(1,0,92,'tail'), op(3,40,76,'mod_fall'), op(2,0,80,'tail'), op(5,20,60,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('DUB GTR', 4, 0, [op(1,0,92,'mute'), op(1,0,84,'mod_pizz'), op(2,0,74,'mute',det=9), op(3,0,72,'mod_click'), op(1,0,0), op(1,0,0)]))
V.append(rec('DOOM TUB', 4, 2, [op(1,0,92,'bell'), op(35,0,76,'mod_fall'), op(1,0,84,'bell'), op(14,50,66,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('SLD MOAN', 22, 6, [op(1,0,96,'swell'), op(1,0,0), op(1,0,0), op(1,0,0), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('WIRE GTR', 4, 5, [op(1,0,92,'pluck'), op(2,0,76,'mod_fall'), op(1,0,84,'tail'), op(4,0,64,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('DEAD MUTE', 4, 4, [op(1,0,92,'perc'), op(1,0,70,'mod_fall'), op(1,0,0), op(1,0,0), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('DRIVE GTR', 4, 7, [op(1,0,92,'string'), op(1,0,86,'mod_string'), op(1,0,88,'string',det=9), op(2,0,78,'mod_string'), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('ROT SLAP', 21, 7, [op(1,0,99,'slap'), op(2,0,86,'slap'), op(7,0,84,'tick'), op(1,0,0), op(1,0,0), op(5,0,88,'tick')], tr=12))
V.append(rec('DUB SIREN', 4, 0, [op(1,0,92,'siren'), op(2,0,84,'mod_siren'), op(1,0,76,'siren',det=9), op(2,0,72,'mod_siren'), op(1,0,0), op(1,0,0)], peg=((97, 80, 99, 70), (50, 50, 50, 32))))
V.append(rec('SQR PLUCK', 4, 0, [op(1,0,92,'neon'), op(2,0,82,'mod_neon'), op(1,0,0), op(1,0,0), op(1,0,0), op(1,0,0)]))
V.append(rec('MUTE KEYS', 4, 4, [op(1,0,92,'mkey'), op(1,0,74,'mod_click'), op(1,0,86,'mkey',det=9), op(14,0,58,'tick'), op(1,0,0), op(1,0,0)]))
V.append(rec('ASH PIANO', 4, 5, [op(1,0,94,'tail'), op(1,0,66,'mod_fall'), op(1,0,86,'tail'), op(14,0,58,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('VOID BELL', 4, 0, [op(1,0,90,'bell'), op(7,0,70,'mod_fall'), op(2,0,76,'bell'), op(11,30,58,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('GRAVE HUM', 4, 0, [op(1,0,94,'hum'), op(1,0,70,'mod_felt'), op(3,0,70,'hum'), op(1,0,56,'mod_felt'), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('SKANK', 31, 4, [op(1,0,94,'skank'), op(2,0,84,'skank',det=9), op(3,0,74,'skank',det=5), op(4,0,64,'skank'), op(6,0,56,'skank'), op(1,0,66,'tick')]))
V.append(rec('MARIMBULA', 4, 6, [op(1,0,94,'box'), op(3,0,76,'mod_pizz'), op(1,0,80,'hollow',det=9), op(5,0,70,'tick'), op(3,0,84,'tick'), op(7,41,80,'tick')], tr=12))
V.append(rec('MOLD WIND', 4, 3, [op(1,0,88,'bow'), op(2,0,52,'mod_hold'), op(1,0,0), op(1,0,0), op(1,0,0), op(1,0,0)]))
V.append(rec('CRYPT HRP', 4, 2, [op(1,0,94,'pluck'), op(3,0,66,'mod_fall'), op(1,0,84,'tail'), op(2,0,56,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('NEON KNL', 4, 1, [op(1,0,92,'bell'), op(14,0,72,'mod_fall'), op(1,2,80,'bell'), op(9,0,60,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('TOMB GONG', 4, 0, [op(1,0,92,'bell'), op(1,41,72,'mod_fall'), op(2,76,66,'bell'), op(3,0,56,'mod_fall'), op(1,0,0), op(1,0,0)], tr=12))
V.append(rec('CLD HARPS', 4, 4, [op(1,0,94,'pluck'), op(3,0,74,'mod_fall'), op(1,0,86,'pluck'), op(7,0,66,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('DARK PIZZ', 4, 3, [op(1,0,94,'pizz'), op(1,0,82,'mod_pizz'), op(2,0,76,'pizz'), op(3,0,64,'mod_click'), op(5,0,66,'tick'), op(9,0,72,'tick')], tr=12))
V.append(rec('ACID RAIN', 4, 3, [op(1,0,90,'pluck'), op(9,0,70,'mod_fall'), op(2,0,76,'pluck'), op(13,0,62,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('COAL DRUM', 4, 7, [op(0,50,96,'perc'), op(0,30,74,'mod_fall'), op(1,0,66,'perc'), op(2,50,52,'mod_fall'), op(1,0,0), op(1,0,0)], tr=0))
V.append(rec('WIDOW FLT', 4, 7, [op(1,0,92,'flute'), op(1,0,52,'mod_felt'), op(1,0,0), op(1,0,0), op(7,0,66,'tick'), op(11,0,90,'tick')]))
V.append(rec('DUST KEYS', 4, 0, [op(1,0,92,'dkey',det=5), op(1,0,84,'mod_dkey'), op(1,0,86,'dkey',det=10), op(3,0,72,'mod_dkey'), op(1,0,0), op(1,0,0)], lfo=(8, 0, 4, 0, 0, 4, 3)))
V.append(rec('HOLLOW BL', 4, 2, [op(1,0,90,'bell'), op(2,76,70,'mod_fall'), op(3,0,74,'bell'), op(5,10,58,'mod_fall'), op(1,0,0), op(1,0,0)]))
V.append(rec('SLAG PICK', 4, 7, [op(1,0,90,'neon'), op(3,0,70,'mod_click'), op(1,0,0), op(1,0,0), op(1,0,90,'neon'), op(1,0,82,'mod_neon')]))
V.append(rec('DUSK KOTO', 4, 2, [op(1,0,94,'koto'), op(3,0,74,'mod_pizz'), op(1,0,84,'koto',det=9), op(5,0,60,'tick'), op(1,0,0), op(1,0,0)]))
assert len(V) == 48
out = ['/* SPDX-License-Identifier: GPL-3.0-only */',
       '/* DARK-1: forty-eight original six-operator FM voices (tools/gen_dark_fm.py): 128-byte packed DX7 records, op6 first. Generated: do not edit. */',
       '#pragma once', '#include <stdint.h>', '#define FM6_NDK 48',
       'static const char *const FM6_DK_NAME[FM6_NDK] = {' + ', '.join('"%s"' % n for n, _ in V) + '};',
       'static const uint8_t FM6_DK[FM6_NDK][128] = {']
for i, (n, b) in enumerate(V):
    out.append('    {/* %d: %s */' % (i, n))
    for k in range(0, 128, 16):
        out.append('      ' + ', '.join('%3d' % x for x in b[k:k + 16]) + ',')
    out.append('    },')
out.append('};')
dst = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', 'firmware', 'src', 'resources', 'fm6_dark.h')
open(dst, 'w', newline='').write('\n'.join(out) + '\n')
print('wrote', dst)
