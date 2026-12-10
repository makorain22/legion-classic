#!/usr/bin/env python3
"""The 9.22 sound pass: recordings for what was still synthesised, and a few new sounds.

Input: a folder (or .zip) gathered in 9.22 with a manifest.json (id, file, user,
title, license, page) and the recordings it names (Ogg or MP3, from Freesound),
plus Kenney's CC0 Interface Sounds pack unpacked under kenney/interface-sounds/.

What it changes (everything else in audio.json is left as it is, so this runs
after tools/audio/recordings.py, whose 9.13 set is kept):
  replaces the synthesised plane_fighter, plane_heavy, bomb_fall, flak_burst,
           naval_gun, flame, hmg_slow, mortar_light, amphibian_water
  remakes  tank_engine, truck_engine (beds), engine_rev, the "battle" ambience
  adds     smg, shell_incoming (a shell's whistle just before it lands),
           bullet_whiz (rounds that miss near the camera), rain, storm
  ui_*     from Kenney's Interface Sounds (CC0)
Each sound is levelled to the one it replaces (levels.json keeps those
loudnesses, so it can be run again). Credits go into the "Added in 9.22"
section of RECORDINGS.md.

    python3 tools/audio/recordings_922.py <folder or zip> [--content content]
"""
import argparse
import json
import os
import shutil
import sys
import tempfile
import zipfile

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import recordings as R  # noqa: E402  (the 9.13 helpers: load, cut, level, loop, write)

RATE = R.RATE
MARK = '## Added in 9.22'

# Events whose 9.13 recordings stay beside the new ones.
KEEP = {'engine_rev': ['rec/tank_short.ogg', 'rec/truck_pullaway.ogg', 'rec/tank_driving.ogg']}

# The Kenney sounds for each interface event: (pack, file without .ogg).
KENNEY = {
    'ui_click': [('interface-sounds', 'select_002')],
    'ui_tab': [('interface-sounds', 'back_004')],
    'ui_ready': [('interface-sounds', 'confirmation_002')],
    'ui_denied': [('interface-sounds', 'error_008')],
    'ui_place': [('interface-sounds', 'drop_002')],
    'ui_sell': [('interface-sounds', 'drop_004')],
    'ui_message': [('interface-sounds', 'glass_002')],
    'ui_objective': [('interface-sounds', 'confirmation_004')],
    'ui_captured': [('interface-sounds', 'maximize_009')],
    'ui_convoy': [('interface-sounds', 'pluck_002')],
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('pack')
    ap.add_argument('--content', default='content')
    args = ap.parse_args()
    tmp = None
    src = args.pack
    if src.endswith('.zip'):
        tmp = tempfile.mkdtemp()
        with zipfile.ZipFile(src) as z:
            z.extractall(tmp)
        src = tmp
    audio = os.path.join(args.content, 'audio')
    manifest = json.load(open(os.path.join(src, 'manifest.json')))
    by_name = {os.path.splitext(m['file'])[0]: m for m in manifest}
    bank = json.load(open(os.path.join(audio, 'audio.json')))
    sounds = bank['sounds']
    levels_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'levels.json')
    levels = json.load(open(levels_path))
    targets = levels['sounds']
    missing, used = [], set()
    made, far = {}, {}

    def path(name):
        for ext in ('.ogg', '.mp3', '.wav', '.flac'):
            p = os.path.join(src, name + ext)
            if os.path.exists(p) and os.path.getsize(p) > 2000:
                return p
        return None

    def get(name, channels=1):
        p = path(name)
        if not p:
            missing.append(name)
            return None
        used.add(name)
        return R.highpass(R.load(p, channels))

    def tgt(event, like=None):
        """The loudness the event had (the synthesised sound it replaces), measured once and kept."""
        if event not in targets:
            files = sounds.get(like or event, {}).get('files', [])
            vals = [R.active_rms(R.load(os.path.join(audio, f))) for f in files[:3] if os.path.exists(os.path.join(audio, f))]
            targets[event] = float(np.median(vals)) if vals else 0.12
        return targets[event]

    def emit(event, name, x, target, kind='files'):
        rel = f'rec/{name}.ogg'
        R.write_ogg(os.path.join(audio, rel), R.level(x, target))
        (far if kind == 'far' else made).setdefault(event, []).append(rel)

    def shots(event, name, max_len, keep=3, min_gap=0.25, p=1.0, lp=None, tail_ms=150, target=None, prefix=None):
        x = get(name)
        if x is None:
            return
        if p != 1.0:
            x = R.pitch(x, p)
        if lp:
            x = R.lowpass(x, lp)
        if keep == 1:
            min_gap = max(min_gap, max_len)
        pieces = R.cut_shots(x, max_len * 2, keep=keep, min_gap=min_gap) or [R.trim(x)]
        pieces = [R.anchor(q)[:int(max_len * RATE)] for q in pieces]
        whole = [q for q in pieces if len(q) >= min(0.35 * max_len, 0.6) * RATE]
        pieces = whole or [max(pieces, key=len)]
        for k, q in enumerate(pieces):
            emit(event, f'{prefix or name}_{k}', R.fade(q, 1, tail_ms), target if target is not None else tgt(event))

    def one(event, name, max_len=6.0, start=0.0, p=1.0, lp=None, out=None, target=None, tail_ms=250, bang=False,
            fade_in_ms=1):
        x = get(name)
        if x is None:
            return
        if start and start * RATE < len(x) - RATE // 2:
            x = x[int(start * RATE):]
        if p != 1.0:
            x = R.pitch(x, p)
        if lp:
            x = R.lowpass(x, lp)
        x = R.trim(x)
        if bang:
            x = R.anchor(x)
        x = x[:int(max_len * RATE)]
        emit(event, out or name, R.fade(x, fade_in_ms, tail_ms), target if target is not None else tgt(event))

    def whistle(event, name, length=1.6, out=None, target=None, whole=False):
        """A falling shell's whistle up to the moment it lands: everything before the take's loudest bang,
        its last `length` seconds, faded in (the game plays it that long before the impact)."""
        x = get(name)
        if x is None:
            return
        if whole:  # a take that is only the whistle: its last stretch, as it is
            body = R.trim(x)[-int(length * RATE):]
            emit(event, out or name, R.fade(body, 300, 60), target if target is not None else tgt(event))
            return
        e = R.envelope(x, 10)
        bang = int(np.argmax(e))
        # step back from the peak to where the burst starts rising
        a = bang
        while a > 0 and e[a] > e[bang] * 0.25:
            a -= 1
        body = x[max(0, a - int(length * RATE)):a] if a > RATE * 0.5 else R.trim(x)[:int(length * RATE)]
        emit(event, out or name, R.fade(body, 300, 30), target if target is not None else tgt(event))

    def bed(event, layers, seconds, out, channels=1, target=None, limit=False):
        parts = []
        for name, g, st in layers:
            x = get(name, channels)
            if x is None:
                continue
            parts.append((R.loop(x, seconds, start=st), g))
        if not parts:
            return
        n = max(len(q) for q, _ in parts)
        y = sum(R.tile(q, n) * g for q, g in parts)
        y = R.loop(y, (len(y) - int(1.0 * RATE)) / RATE, start=0, xfade=1.0)
        rel = f'rec/{out}.ogg'
        tg = target if target is not None else tgt(event)
        y = y * (tg / R.rms(y)) if channels > 1 else R.level(y, tg)
        if limit:  # thunder: the peaks rounded off so the rumble between them is heard
            for _ in range(3):
                y = np.tanh(y * 2.0) / 2.0
                y = y * (tg / R.rms(y))
        pk = np.abs(y).max()
        if pk > 0.89:
            y *= 0.89 / pk
        R.write_ogg(os.path.join(audio, rel), y, quality=4 if channels > 1 else 5)
        made.setdefault(event, []).append(rel)

    # --- Weapons that were synthesised ------------------------------------------------------
    shots('hmg_slow', 'hmg_maxim', 1.5, keep=2, min_gap=0.7)
    shots('hmg_slow', 'hmg_slow_heavy', 1.5, keep=2, min_gap=0.7)
    shots('hmg_slow', 'hmg_yle', 1.5, keep=1)
    shots('smg', 'smg_ppsh', 1.2, keep=2, min_gap=0.6, target=tgt('mg'))
    shots('smg', 'smg_mp40', 1.2, keep=2, min_gap=0.6, target=tgt('mg'))
    shots('smg', 'smg_mp38', 1.2, keep=2, min_gap=0.6, target=tgt('mg'))
    shots('mortar_light', 'mortar_shots', 2.5, keep=3, min_gap=1.0, p=1.08)
    one('mortar_light', 'mortar_120', 2.5, p=1.12, bang=True, out='mortar_light_120')
    shots('flame', 'flame_bursts', 2.5, keep=2, min_gap=1.0, tail_ms=300)
    one('flame', 'flame_short', 2.5, tail_ms=300)
    one('flame', 'flame_long', 2.5, start=0.3, tail_ms=400)
    shots('flame', 'flame_craig', 2.5, keep=1, tail_ms=400)

    # --- Call-ins: planes, bombs, flak, the navy ------------------------------------------------
    for n in ('plane_bf109_flyby', 'plane_p47_flyby', 'plane_fw190_flyby'):
        one('plane_fighter', n, 12.0, tail_ms=1500, fade_in_ms=600)
    for n in ('plane_lancaster_flyover', 'plane_lancaster', 'plane_b24'):
        one('plane_heavy', n, 14.0, tail_ms=2000, fade_in_ms=900)
    one('bomb_fall', 'bomb_fall_craig', 4.0, tail_ms=200, fade_in_ms=200)
    one('bomb_fall', 'bomb_fall_1', 4.0, tail_ms=200, fade_in_ms=200)
    one('bomb_fall', 'bomb_fall_2', 4.0, tail_ms=200, fade_in_ms=200)
    one('flak_burst', 'flak_hit', 2.0, bang=True)
    shots('flak_burst', 'flak_antiair', 1.6, keep=2, min_gap=0.4)
    one('flak_burst', 'flak_shot', 1.0, bang=True, lp=6000)
    shots('naval_gun', 'naval_turret', 5.0, keep=2, min_gap=2.0)
    one('naval_gun', 'naval_big_gun', 6.0, bang=True)
    shots('naval_gun', 'naval_distant_cannon', 5.0, keep=1, min_gap=2.0)

    # --- New: whistles of incoming shells, rounds that pass close ---------------------------------
    whistle('shell_incoming', 'incoming_artillery', target=tgt('bomb_fall') * 0.9)
    for n in ('incoming_mortar_1', 'incoming_mortar_2', 'incoming_mortar_3'):
        whistle('shell_incoming', n, target=tgt('bomb_fall') * 0.9, whole=True)
    shots('bullet_whiz', 'whiz_passbys', 0.6, keep=5, min_gap=0.4, tail_ms=60, target=tgt('ricochet') * 0.7)
    for n in ('whiz_2', 'whiz_3', 'whiz_4'):
        one('bullet_whiz', n, 0.6, tail_ms=60, target=tgt('ricochet') * 0.7)
    one('bullet_whiz', 'crack_1', 0.6, tail_ms=60, bang=True, target=tgt('ricochet') * 0.7)

    # --- Machines ---------------------------------------------------------------------------------
    bed('tank_engine', [('tank_sherman_drive', 1.0, 0.25), ('tank_t26', 0.55, 0.1)], 8.0, 'tank_engine_922')
    bed('truck_engine', [('truck_military', 1.0, 0.3), ('vehicle_hum', 0.4, 0.1)], 8.0, 'truck_engine_922')
    bed('amphibian_water', [('amphib_boat', 1.0, 0.25), ('amphib_landing', 0.6, 0.1)], 8.0, 'amphibian_water',
        target=tgt('truck_engine') * 0.8)
    one('engine_rev', 'tank_sherman_start', 4.0, start=6.0, tail_ms=600, out='engine_rev_sherman')
    one('engine_rev', 'tank_leopard_rev', 4.0, start=2.0, tail_ms=600, out='engine_rev_heavy')
    one('engine_rev', 'truck_old_start', 4.0, start=4.0, tail_ms=600, out='engine_rev_truck')
    one('engine_rev', 'tank_tracked', 4.0, tail_ms=600, out='engine_rev_tracks')

    # --- Weather and the far-off front: stereo beds -------------------------------------------------
    amb_t = levels['ambience']
    bed('rain', [('amb_rain', 1.0, 0.05)], 20.0, 'rain', channels=2, target=amb_t['temperate'] * 0.9)
    bed('storm', [('amb_rain_thunder', 1.0, 0.05)], 34.0, 'storm', channels=2, target=amb_t['temperate'] * 0.7, limit=True)
    bed('battle', [('battle_ww2_kent', 1.0, 0.05), ('battle_soundscape', 0.6, 0.05), ('battle_distant_expl', 0.5, 0.05)],
        40.0, 'ambience_battle', channels=2, target=amb_t['battle'])

    # --- Kenney's interface sounds -------------------------------------------------------------------
    kenney_used = []
    for event, files in KENNEY.items():
        for k, (pk, f) in enumerate(files):
            p = os.path.join(src, 'kenney', pk, f + '.ogg')
            if not os.path.exists(p):
                missing.append(f'kenney/{pk}/{f}')
                continue
            x = R.trim(R.load(p), -55)
            emit(event, f'ui/{event}' + (f'_{k}' if k else ''), R.fade(x, 1, 30), tgt(event))
            kenney_used.append((event, pk, f))

    # --- Write the bank -----------------------------------------------------------------------------
    new_events = {
        'smg': dict(sounds['mg'], volume=0.46, limit=4),
        'shell_incoming': {'bus': 'sfx', 'volume': 0.55, 'range': 14, 'priority': 5, 'reverb': 0.2, 'pitch': 0.06,
                           'perSecond': 2, 'limit': 2},
        'bullet_whiz': {'bus': 'sfx', 'volume': 0.32, 'range': 5, 'priority': 1, 'reverb': 0.05, 'pitch': 0.12,
                        'perSecond': 4, 'limit': 2},
        'rain': {'bus': 'ambience', 'volume': 0.7, 'range': 0, 'priority': 3, 'reverb': 0.0, 'pitch': 0.0, 'loop': True},
        'storm': {'bus': 'ambience', 'volume': 0.6, 'range': 0, 'priority': 3, 'reverb': 0.0, 'pitch': 0.0, 'loop': True},
    }
    for ev, d in new_events.items():
        if ev in made:
            sounds.setdefault(ev, {k: v for k, v in d.items() if k not in ('files', 'far', 'farBelow')})
    sounds.get('smg', {}).pop('far', None)
    sounds.get('smg', {}).pop('farBelow', None)
    for ev, files in made.items():
        if ev == 'battle':
            bank['ambience']['battle'] = files[0]
            continue
        sounds.setdefault(ev, {'bus': 'sfx'})
        if ev in KEEP:  # these join the 9.13 recordings rather than replace them
            files = [f for f in KEEP[ev] if os.path.exists(os.path.join(audio, f))] + files
        sounds[ev]['files'] = files
    with open(levels_path, 'w') as f:
        json.dump(levels, f, indent=1, sort_keys=True)
        f.write('\n')
    with open(os.path.join(audio, 'audio.json'), 'w') as f:
        json.dump(bank, f, indent=1, ensure_ascii=False)
        f.write('\n')
    # The files these sounds had are no longer used.
    still = {x for d in sounds.values() for k in ('files', 'far') for x in d.get(k, [])} | set(bank['ambience'].values())
    for d in (os.path.join(audio, 'sfx'), os.path.join(audio, 'rec')):
        for fn in sorted(os.listdir(d)):
            rel = os.path.relpath(os.path.join(d, fn), audio).replace(os.sep, '/')
            if fn.endswith('.ogg') and rel not in still and os.path.basename(d) == 'sfx':
                os.remove(os.path.join(d, fn))
            elif fn.endswith('.ogg') and rel not in still and fn.endswith('_922.ogg'):
                os.remove(os.path.join(d, fn))

    # --- Credits ----------------------------------------------------------------------------------
    rows = []
    for name in sorted(used):
        m = by_name[name]
        lic = 'CC0 1.0' if 'publicdomain/zero' in m['license'] else ('CC BY ' + m['license'].rstrip('/').split('/')[-1])
        rows.append(f"| {name} | {m['title'].replace('|', '/')} | {m['user']} | [{m['id']}]({m['page']}) | {lic} |")
    rec_md = os.path.join(audio, 'RECORDINGS.md')
    text = open(rec_md).read()
    text = text.split('\n' + MARK)[0].rstrip('\n') + '\n'
    text += (f'\n{MARK}\n\n'
             'Made by `tools/audio/recordings_922.py`: the call-ins\' planes, bombs, flak and naval guns, the\n'
             'flamethrower, the Type 92 machine gun, the knee mortar and the amtrac (synthesised until 9.22),\n'
             'submachine guns, a shell\'s whistle before it lands, rounds passing close, rain and storm beds,\n'
             'new engine beds and the far-off battle.\n\n'
             '| Recording | Title | User | Freesound | Licence |\n| --- | --- | --- | --- | --- |\n')
    text += '\n'.join(rows) + '\n'
    if kenney_used:
        text += ('\nThe interface sounds (`rec/ui/`) are from Kenney\'s **Interface Sounds**\n'
                 '(https://kenney.nl/assets/interface-sounds, **CC0 1.0**): ' +
                 ', '.join(f'`{ev}` ← {pk}/{f}.ogg' for ev, pk, f in kenney_used) + '.\n')
    open(rec_md, 'w').write(text)

    if missing:
        print('not in the pack (kept what was there):', ', '.join(sorted(set(missing))))
    print(f'{sum(len(v) for v in made.values())} sounds from {len(used)} recordings and {len(kenney_used)} Kenney files')
    if tmp:
        shutil.rmtree(tmp)


if __name__ == '__main__':
    main()
