# Recordings wanted (Milestone 9.19)

**2 Dec:** six lines are in - the Marines' "Corpsman!", "Hit 'em!", "Incoming!"
and "Fire, right side!" (TyrantTim, CC0), the Commonwealth's "Ready for duty!"
(theuncertainman, CC BY 4.0) and the French "Oui !" (Iceofdoom, CC BY 4.0),
added to the recordings pack (`legion-sounds-freesound-9.19.zip`) and credited
in `RECORDINGS.md`. A search of Freesound turned up **no** usable Japanese
military speech (only non-native speakers, a girl's "yatta", Okinawan folk
dance calls) and almost no French; those need recordings made for the game, or
another CC0 / CC BY source. The table below is what is still missing.

The Commonwealth, France, Japan and the US Marines have voice sets of their own
since 9.19 (`en_cw`, `fr`, `ja`, `en_usmc` in `audio.json`), but no recordings
in them yet: the workspace that builds the game can't reach Freesound. Until
they are there each cue falls back - the Commonwealth and (for now) the French
to the British lines, the Marines to the American ones, the Japanese to the
wordless cries every army shares.

To fill them: find a recording for each name below on
[Freesound](https://freesound.org) - **CC0 or CC BY only** (no NC, no
Sampling+) - save it as `<name>.ogg` (or any format ffmpeg reads, renamed
`.ogg`) in the recordings folder, add its entry to that folder's
`manifest.json` (`id`, `file`, `user`, `title`, `license`, `page`, as for the
others), and run

    python3 tools/audio/recordings.py <recordings folder> --content content

It cuts and levels every line, writes `rec/voice/<name>.ogg`, fills the sets,
and credits the recording in `RECORDINGS.md`. Lines that are still missing are
listed at the end and their cues keep falling back. One clean take a line is
enough; a native speaker matters more than studio quality (the radio filter
and the battle cover a lot).

| Name | Set, cue | Line | What to search for |
| --- | --- | --- | --- |
| vo_cw_move_up | Commonwealth, move | "Move up!" | male voice "move up", British / Canadian / Australian accent |
| vo_cw_on_me | Commonwealth, move | "On me, lads!" | "on me", "follow me", British male shout |
| vo_cw_give_em_hell | Commonwealth, attack | "Give 'em hell, boys!" | "give them hell", male shout |
| vo_cw_get_down | Commonwealth, incoming | "Get down!" | "get down" male shout, British |
| vo_cw_stretcher | Commonwealth, man down | "Stretcher bearer!" | "stretcher bearer", "stretcher" shout |
| vo_fr_en_avant | France, move | "En avant !" | "en avant", French male voice |
| vo_fr_allez | France, move | "Allez, allez !" | "allez allez", French male shout |
| vo_fr_feu | France, attack | "Feu !" | "feu" French command, "fire" in French |
| vo_fr_oui_mon_lieutenant | France, ready | "Oui, mon lieutenant !" | "oui", "mon lieutenant", French male |
| vo_fr_a_couvert | France, incoming | "À couvert !" | "à couvert", "attention", French shout |
| vo_fr_infirmier | France, man down | "Infirmier !" | "infirmier", "médecin", French cry |
| vo_ja_susume | Japan, move | "Susume!" (advance) | Japanese male voice "susume" |
| vo_ja_ike | Japan, move | "Ike!" (go) | Japanese male shout "ike", "ikuzo" |
| vo_ja_totsugeki | Japan, attack | "Totsugeki!" (charge) | Japanese "totsugeki", battle cry |
| vo_ja_banzai | Japan, attack | "Banzai!" | "banzai" male shout, several voices are fine |
| vo_ja_hai | Japan, ready | "Hai!" (yes) | Japanese male "hai" |
| vo_ja_fusero | Japan, incoming | "Fusero!" (get down) | Japanese "fusero", "fuse" shout |
| vo_ja_eiseihei | Japan, man down | "Eiseihei!" (medic) | Japanese "eiseihei", a cry for help |
| vo_usmc_lets_go | Marines, move | "Let's go, Marines!" | American male "let's go", shout |
| vo_usmc_move_out | Marines, move | "Move out!" | American male "move out" |
| vo_usmc_open_fire | Marines, attack | "Open fire!" | American male "open fire" |
| vo_usmc_hit_the_deck | Marines, incoming | "Hit the deck!" | American "hit the deck", "get down" |

Free text-to-speech is not used for these on purpose: the other armies speak
with real voices, and synthetic ones would stand out.
