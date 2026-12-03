#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Reads Native Instruments' DSQ-32.ens (Reaktor 3/4 era, uncompressed) and writes dsq32_presets.h:
# the snapshots of its three instruments (DSQ32, 7Drum, Delay), matched by name, as uint8 step
# indexes of params.py.  The snapshots are NI's (sequences and sounds by Rob Acid): the header
# this writes is for your own use, keep it out of a published repository.
#
#   python3 -I modules/dsq32/tools/ens2presets.py DSQ-32.ens modules/dsq32/dsq32_presets.h
import difflib, os, re, struct, sys
sys.path.insert(0, os.path.dirname(__file__))
from params import V, index_of

ID = {s[0]: s for s in V}


def lpstr(b, q):
    if q + 4 > len(b):
        return None
    n = struct.unpack_from('<I', b, q)[0]
    if 1 <= n < 300 and all(32 <= c < 256 or c in (9, 10, 13) for c in b[q + 4:q + 4 + n]):
        return b[q + 4:q + 4 + n].decode('latin1')
    return None


def controls(d):
    """Every panel knob (type 0x14) and button (0x16): label, range, normalized snapshot values."""
    starts = [m.start() for m in re.finditer(b'KSModul', d)] + [len(d)]
    out = []
    for k in range(len(starts) - 1):
        rec = d[starts[k]:starts[k + 1]]
        t = struct.unpack_from('<I', rec, 15)[0]
        if t not in (0x14, 0x16):
            continue
        j = rec.find(b'\x10\x00\x00\x00\x01\x00\x00\x00\x80\x00\x00\x00', 20, 200)
        assert j > 0
        p = j + 12
        vals = []
        for _ in range(128):
            f = struct.unpack_from('<I', rec, p)[0]
            p += 4
            if f == 0:
                vals.append(struct.unpack_from('<f', rec, p)[0])
                p += 4
            elif f != 1:
                break
        ff = rec.find(b'\xff\xff\xff\xff\xe8\x03', p)
        lo = struct.unpack_from('<f', rec, ff - 36)[0]
        hi = struct.unpack_from('<f', rec, ff - 32)[0]
        label = desc = ''
        for q in range(ff + 6, len(rec) - 8):
            a = lpstr(rec, q)
            if a is not None and len(a) <= 12:
                q2 = q + 4 + len(a)
                b = lpstr(rec, q2)
                if b is not None or struct.unpack_from('<I', rec, q2)[0] == 0:
                    label, desc = a, b or ''
                    break
        out.append(dict(type=t, lo=lo, hi=hi, norm=vals, label=label, desc=desc))
    return out


def name_lists(d):
    """The snapshot name lists: runs of 'init' followed by 29 'RobAcid...' names."""
    strs = [s.decode('latin1') for s in re.findall(rb'[\x20-\x7e]{3,}', d)]
    lists = []
    for k, s in enumerate(strs):
        if s == 'init' and k + 29 < len(strs) and all(x.startswith('RobAcid') for x in strs[k + 1:k + 30]):
            lists.append(strs[k:k + 30])
    return lists


def norm(n):
    n = n.lower().replace('robacid', '').replace('detriot', 'detroit').replace('detrio', 'detroit')
    return re.sub(r'[^a-z0-9&]', '', n)


# the knobs in file order, after the 32 'Instruments morph' values (checked against their labels)
ORDER = [
    ('S_LO', 'Lo'), ('S_HI', 'Hi'), ('S_ST', 'St'), ('S_END', 'End'), ('S_SHFL', 'Shfl'), ('S_MRPH', 'Mrph'),
    ('CR_D', 'D'), ('CR_INV', 'Inv'), ('CR_FINE', 'Fine'), ('CR_CUT', 'Cut'), ('CR_RES', 'Res'), ('CR_FMR', 'FMR'),
    ('CR_FMD', 'FMD'), ('CR_P0', 'P0'), ('CR_NOISE', 'Noise'), ('CR_ON', 'O/N'), ('CR_CUTN', 'CutN'),
    ('CR_RESN', 'ResN'), ('CR_A', 'A'), ('CR_DN', 'Dn'), ('CR_AN', 'An'), ('CR_DA', 'Da'), ('CR_AA', 'Aa'),
    ('CR_P1', 'P1'), ('CR_AM', 'AM')]
for v in ('CH', 'OH'):
    ORDER += [(v + '_D', 'D'), (v + '_INV', 'Inv'), (v + '_FINE', 'Fine'), (v + '_CUT', 'Cut'), (v + '_RES', 'Res'),
              (v + '_FMR', 'FMR'), (v + '_FMD', 'FMD'), (v + '_P', 'P'), (v + '_NOISE', 'Noise'), (v + '_A', 'A')]
ORDER += [('LV_BD', 'BD'), ('LV_SD', 'SD'), ('LV_CH', 'CH'), ('LV_OH', 'OH'), ('PAN_BD', 'Pan'), ('PAN_SD', 'Pan'),
          ('PAN_CH', 'Pan'), ('PAN_OH', 'Pan'), ('LV_T1', 'T1'), ('LV_T2', 'T2'), ('LV_CR', 'Crsh'),
          ('PAN_T1', 'Pan'), ('PAN_T2', 'Pan'), ('PAN_CR', 'Pan')]
ORDER += [('FX_' + v, 'Fx') for v in ('BD', 'SD', 'CH', 'OH', 'T1', 'T2', 'CR')]
ORDER += [('BD_DEC', 'Dec'), ('BD_SAT', 'Sat'), ('BD_PMD', 'P-Md'), ('BD_FD0', 'FD 0'), ('BD_P0', 'P0'),
          ('BD_WAV', 'Wav'), ('BD_CUT0', 'Cut0'), ('BD_RES', 'Res'), ('BD_FMD', 'F-Md'), ('BD_CLIP', 'Clip'),
          ('BD_P1', 'P1'), ('BD_FD1', 'FD 1'), ('BD_CUT1', 'Cut1')]
ORDER += [('SD_DEC0', 'Dec0'), ('SD_NS', 'Ns'), ('SD_P0', 'P0'), ('SD_CUT0', 'Cut0'), ('SD_RES', 'Res'),
          ('SD_FENV', 'FEnv'), ('SD_PENV', 'PEnv'), ('SD_SAT', 'Sat'), ('SD_CUT1', 'Cut1'), ('SD_P1', 'P1'),
          ('SD_DEC1', 'Dec1'), ('SD_NSBAL', 'NsBal')]
ORDER += [('T1_DEC', 'Dec'), ('T1_P0', 'P0'), ('T1_PENV', 'PEnv'), ('T1_CUT0', 'Cut0'), ('T1_RES', 'Res'),
          ('T1_FENV', 'FEnv'), ('T1_WAV', 'Wav'), ('T1_SAT', 'Sat'), ('T1_P1', 'P1'), ('T1_CUT1', 'Cut1')]
ORDER += [('T2_PW', 'PW'), ('T2_DEC', 'Dec'), ('T2_PENV', 'PEnv'), ('T2_RES', 'Res'), ('T2_FENV', 'FEnv'),
          ('T2_WAV', 'Wav'), ('T2_SAT', 'Sat'), ('T2_CUT0', 'Cut0'), ('T2_CUT1', 'Cut1'), ('T2_P0', 'P0'),
          ('T2_P1', 'P1')]
ORDER += [('MSTR', 'Mstr'), ('TUNE', 'Tune'), ('D_IN', 'In'), ('D_FB', 'FB'), ('D_STEPS', 'Steps'),
          ('D_PAN', 'Pan'), ('D_OUT', 'Out'), ('D_EFF', 'Eff')]
BANK = {}   # which instrument's snapshot bank a parameter follows
for pid, _ in ORDER:
    BANK[pid] = 'dsq' if pid.startswith('S_') else ('dly' if pid.startswith('D_') else 'drum')
INTEGER = {'S_ST', 'S_END', 'D_STEPS'}   # Reaktor shows these truncated (St 0.73 reads 0)


def main(src, dst):
    d = open(src, 'rb').read()
    ctl = controls(d)
    knobs = [c for c in ctl if c['type'] == 0x14]
    buttons = [c for c in ctl if c['type'] == 0x16]
    morph = [c for c in knobs if c['desc'] == 'Instruments morph']
    rest = [c for c in knobs if c['desc'] != 'Instruments morph']
    assert len(morph) == 32 and len(rest) == len(ORDER), (len(morph), len(rest), len(ORDER))
    for c, (pid, lab) in zip(rest, ORDER):
        assert c['label'] == lab, (pid, c['label'], lab)
    assert len(buttons) == 265
    lists = name_lists(d)
    assert len(lists) >= 4, len(lists)
    names = {'dsq': lists[1], 'drum': lists[2], 'dly': lists[3]}
    ref = names['dsq']                      # the presets, in DSQ32's order (as the panel numbers them)
    idx = {}
    for bank, lst in names.items():
        keys = [norm(n) for n in lst]
        m = []
        for n in ref:
            k = norm(n)
            if k not in keys:
                k = difflib.get_close_matches(k, keys, 1, 0.6)[0]
            m.append(keys.index(k))
        idx[bank] = m
    rows = ['BD', 'SD', 'CH', 'OH', 'T1', 'T2', 'CR', 'ACC']
    presets = []
    for k, name in enumerate(ref):
        val = {}
        for c, (pid, _) in zip(rest, ORDER):
            sn = idx[BANK[pid]][k]
            x = c['lo'] + c['norm'][sn] * (c['hi'] - c['lo'])
            val[pid] = index_of(ID[pid], x, floor=pid in INTEGER)
        sn = idx['dsq'][k]
        grid = []
        for r in range(8):
            bits = 0
            for s in range(32):
                if buttons[r * 32 + s]['norm'][sn] > 0:
                    bits |= 1 << s
            grid.append(bits)
        ons = buttons[256:263]
        for v, b in zip(('BD', 'SD', 'CH', 'OH', 'T1', 'T2', 'CR'), ons):
            val['S_ON_' + v] = 1 if b['norm'][sn] > 0 else 0
        val['S_MAN'] = 1 if buttons[263]['norm'][sn] > 0 else 0
        val['D_43'] = 1 if buttons[264]['norm'][idx['dly'][k]] > 0 else 0
        val['D_ON'] = 1
        mv = [max(0, min(100, round(c['norm'][sn] * 100))) for c in morph]
        presets.append((name.replace('RobAcid--', '').replace('RobAcid-', ''), [val[s[0]] for s in V], grid, mv))
    o = ['/* generated by tools/ens2presets.py from DSQ-32.ens: NI\'s snapshots (sequences and sounds',
         ' * by Rob Acid), committed to this repository at its owner'"'"'s choice. Tempo 0: they keep the one playing. */',
         '#define DSQ_HAVE_FACTORY 1', '#define DSQ_NFACTORY %d' % len(presets),
         'static const dsq_preset_t DSQ_FACTORY[DSQ_NFACTORY] = {']
    for name, p, grid, mv in presets:
        o.append('    {"%s",' % name[:15])
        o.append('     {%s},' % ', '.join(str(x) for x in p))
        o.append('     {%s},' % ', '.join('0x%08Xu' % g for g in grid))
        o.append('     {%s}, 0},' % ', '.join(str(x) for x in mv))
    o.append('};')
    open(dst, 'w').write('\n'.join(o) + '\n')
    print('wrote', dst, len(presets), 'presets:', ', '.join(p[0] for p in presets))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
