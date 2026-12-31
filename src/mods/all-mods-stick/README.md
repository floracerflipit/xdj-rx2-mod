# all-mods-stick — every RX2 mod on one stick

One `autoexec.bin` that live-injects the hooks into the running `rbp` and then sets up the
ui-fps switch (`uifps.sh`, the ui-fps stick's script):

| Mod | what it does | patches (rbp v1.43) | install fn |
|-----|--------------|---------------------|-----------|
| FLAC playback + 32-bit WAV | makes `.flac` visible in the USB folder browser and loadable/playable (WAV reader + dr_flac); also plays WAV bit depths the native reader rejects — e.g. 32-bit int/float — via dr_wav (16/24-bit WAV stays 100% native). In FOLDER the deck shows title and artist from the tags (Vorbis comments, RIFF INFO, ID3), without tags the file name. Always on. | file_type_check `0x23890c`, endswith `0x44098`, tags `0x1dd0ec`, analyze `0x39c28`, fileRead `0x398f0`, dtorD2 `0x39fd8`, dtorD0 `0x3a054` | `flac_install` |
| Beat-FX low-band | beat effect on mid+high only, the low band (below 284 Hz, 4th-order Linkwitz-Riley split) stays dry for REVERB, FLANGER, ECHO, DELAY and SPIRAL; TRANS, ROLL and PITCH stay stock (full band); UTILITY `BEAT FX BASS DRY`, **starts OFF**; TAP keeps its stock function | operateBeatEffect `0x72cc4`, UTILITY table (literal pool `0x11058c`…`0x111284`) | `fx_install` |
| UI FPS boost | screen limit raised from 20 to 30, 40, 50 or 60 fps; UTILITY `UI FPS BOOST`, **starts OFF** (stock 20 fps) | gui_task words `0xc225c`, `0xc2288` (see `../ui-fps-boost/README.md`) | `uifps_install` |
| Dev dashboard | CPU/RAM/temperature and mod check on the player's screen, rekordbox key; UTILITY `DEV DASHBOARD`, **starts OFF** (rekordbox key stock) | UiKey_rekordbox `0xfd9b4`, DS_HW_UpdateScreen `0x16cb28`, DS_HW_Core_Surface_Blit `0x16b14c` (see `../dev-dashboard/README.md`) | `devdash_install` |
| Tempo BPM snap | the tempo fader lands on whole BPM (128 → 129 → 130, the display reads x.0); UTILITY `TEMPO BPM SNAP`, **starts OFF**; ±6/±10/±16 % (WIDE and tracks without BPM stay stock) | PlayEngine::setTempoSlider `0x5f638` (see `../tempo-bpm-snap/README.md`) | `temposnap_install` |
| Key shift | SEARCH ►► / ◄◄ move the deck's key one step up / down on the Camelot wheel (±2: 5A → 6A → 7A), tempo unchanged; the deck panel shows the resulting key in the stick's notation (2A → 3A, Cm → Gm), followed by the steps in green (`3A +1`); UTILITY `KEY SHIFT`, **starts OFF**; SHIFT + SEARCH stays stock | FGPR vtable words `0x3fa244`, `0x3fa248`, `0x3fa254`; onKey_SearchFwd/Rev `0x29d150`/`0x29d3b0`, setMasterTempo `0x4848c`, ConvertPlayTitle2Gui `0x234850` (see `../key-shift/README.md`) | `keyshift_install` |
| Artist in title | browse list, playlist preview, TAG LIST and deck title field show "Title - Artist"; the field cuts it off at its edge, the selected row scrolls as in stock; UTILITY `ARTIST IN TITLE`, **starts OFF**; in FOLDER the list keeps the file names, the deck shows the artist from the tags | DBSMain_ListBufRec2CommCmd `0x1c9b34`, GetOneData_SongInfo `0x2292c8` (see `../artist-in-title/README.md`) | `artistname_install` |
| Master REC stick | UTILITY `MASTER REC`: `USB2` (stock), `USB1` or `USB1+2`, **starts at USB2**: both sticks get the same recording, with one stick plugged that one is used | onEv_Rec `0x2e9a90`, executeSending `0x5d8e0`, eventRecExit `0x5d824`, RecPrepare `0x5d720`, getRecordingStatus `0x51564`, request_play_unload `0x2bb4d0`, notify_rec_complete `0x2bb6a4`, words `0x3f291c`, `0x2b6880` (see `../master-rec/README.md`) | `recboth_install` |
| 3BAND waveform | SHORTCUT > WAVEFORM COLOR gets a third choice `3BAND` beside BLUE and RGB: low, mid and high in three layered colours, for the scrolling waveform and the track overview; needs tracks exported by rekordbox 6/7 (`ANLZ0000.2EX`), others stay RGB; the choice is kept on the stick; no UTILITY row | `0x14e504`, `0xc6164`, `0x221864`, `0x106a5c`, `0x20c49c`, `0x23edd4`, `0x14eaa8`, `0x24cdb0`, `0x270810`, words `0x14e9b4`–`0x14e9bc`, `0x14eb00`, `0x14e91c` (see `../3band-waveform/README.md`) | `wave3band_install` |
| Gate cue | a hot cue plays only while its pad is held, then the deck goes back to it; PLAY while holding keeps it playing; only from a standing deck; UTILITY `GATE CUE`, **starts OFF** | onKey_Pad `0x29d830`, onKey_PlayPause `0x29c3d0`, onKey_Cue `0x29c544` (see `../gate-cue/README.md`) | `gatecue_install` |
| Beat jump 4-32 | the beat jump pads jump 4, 8, 16 and 32 beats; UTILITY `BEAT JUMP`: `1-8` (stock) or `4-32`, **starts at 1-8** | `0x4ba68`, `0x4b988`, `0xe7f30`, word `0x417300` (see `../beat-jump/README.md`) | `beatjump_install` |
| AUX EQ | the MIC section's HI and LOW knobs set treble and bass of the AUX input, the microphone keeps the EQ it had; UTILITY `AUX EQ`, **starts OFF** | vtable words `0x3f54d8`, `0x4020a4` (see `../aux-eq/README.md`) | `auxeq_install` |
| Bitcrush | DUB ECHO held 0.5 s switches a bitcrusher on COLOR: left = sample and hold, right = the same, finer, through a high-pass; UTILITY `BITCRUSH`, **starts OFF**; by ethernet8023 | `0x32028c`, `0x31cdb0`, `0x31c8e4`, `0x269388`, `0x26668c`, `0x7ed50` (see `../bitcrush/README.md`) | `bitcrush_install` |
| White mode | the whole screen in light colours, covers unchanged; keeps UI FPS BOOST at OFF; UTILITY `WHITE MODE`, **starts OFF** | Flip call in DS_HW_UpdateScreen `0x16ceac` (see `../white-mode/README.md`) | `whitemode_install` |
| Mark | `mods by floracerflipit` in the title bar of a deck without a track; no switch, gone while a track loads and after pulling the stick | title call in ui_CTRL_COUNTER_CounterInfoUpdate `0x241494` (see `../shared-code/rx2mark.c`) | with the UTILITY menu |

They patch **disjoint** code, so they coexist. RAM-only, no write to the device, no `rbp`
restart. **Pulling the stick = stock player** (below), and so is a reboot. If
`rbp` crashes, a power-cycle restores stock. No guarantee, see `DISCLAIMER.md`.

## Use
1. Copy `autoexec.bin` (from the release, or your own build in `dist/`) to the **root** of the USB stick your
   music is on.
2. Put `.flac` files in a normal music folder on the same stick (for the FLAC part).
3. RX2 **already running** → insert the stick. The hooks inject (FLAC, FX, dashboard, tempo snap, key shift, artist, recording, waveform, gate cue, beat jump, AUX EQ, bitcrush, white mode), then the
   FPS switch is set up. The injector
   copies in `/dev/shm` are deleted as soon as they are done; only the hook `.so` files stay
   (rbp has them mapped).
4. **UTILITY** (hold MENU) now ends with `BEAT FX BASS DRY  OFF`, `DEV DASHBOARD  OFF`,
   `TEMPO BPM SNAP  OFF`, `KEY SHIFT  OFF`, `ARTIST IN TITLE  OFF`, `MASTER REC  USB2`,
   `GATE CUE  OFF`, `BEAT JUMP  1-8`, `AUX EQ  OFF`, `BITCRUSH  OFF`, `WHITE MODE  OFF`, `KEEP MODS  OFF`, `UI FPS BOOST  OFF` and `MOD LOGS  OFF`. OFF (for `MASTER REC`: `USB2`, for `BEAT JUMP`: `1-8`) means stock: the full-band beat FX; the stock
   rekordbox key; the stock stepless tempo fader; the stock SEARCH keys and the track's own key; the title alone; the stock colours; the stock 20 fps (the original code words are written back). FLAC is always on. The player
   **remembers the switches on the stick**, see "Remembered switches" below.
5. **Pull the stick** and every mod goes again within ~3 s: UTILITY shows the stock list the next
   time it opens, the code is stock (including the 20 fps), the switches are back at their
   defaults. If UTILITY is open at that moment, the mod rows stay in the open list until it
   closes; they show OFF and ignore presses. Insert it again and the mods
   install afresh. If a deck still holds a FLAC or 32-bit WAV track when the stick goes, the RX2
   shows its usual "Cannot play track"; only the reader hooks for that track stay until the deck
   loads something else, then they go too. Only the stick that installed the mods counts: another
   stick in the other slot changes nothing.
   **After putting a new version on the stick, restart the RX2 once.** If an older version ran since
   power-on, its unload thread stays in charge and does not know the markers of mods that are new:
   after pulling the stick they stay, and the next insert skips those mods until a reboot.
   If the stick is pulled in the first seconds, while the player is still reading it, the next insert can take up to
   about a minute longer until the mods are there; the player waits for the old stick first (seen in the emulator,
   also with version 2.0).
6. Something does not work? Set **MOD LOGS** to ON, see "Logs" below.

## Remembered switches: `RX2_MODS.txt`
The first insert creates `RX2_MODS.txt` in the top folder of the stick, with every switch OFF. When you turn a
switch in UTILITY, the player updates the file within about 2 s; at the next insert it sets the switches
from it, a few seconds after the last mod has loaded. Every stick has its own file.

You can also edit it on a computer. Change the word after the `=` sign; the possible values are at the end
of the line. (`KEEP MODS` is live only and is not stored in this file.)

```
KEY SHIFT = ON              # OFF / ON
MASTER REC = USB1+2         # USB2 / USB1 / USB1+2
UI FPS BOOST = 40           # OFF / 30 / 40 / 50 / 60
```

Upper and lower case, blanks and the order do not matter. A missing line or a value the player does not know
leaves that switch at stock. **Delete the file to start with every switch OFF again.**

Pulling the stick is safe for the file and for your music: it has a fixed size, and a change only rewrites a few
bytes in place, never the stick's file table (`../shared-code/rx2settings.c`).

## Logs
**MOD LOGS** in UTILITY starts OFF; then no log is written at all, neither to the stick nor to RAM. Set to ON, the
player writes one text file, `RX2_LOGS/RX2_LOG.txt` on the stick. It is there to find out why something went wrong:

- the loading: mod version, firmware, stick, which mod failed and why
- a crash, with the place in the code; the screen, the keys or the audio standing still, and what they wait for
- audio dropouts and how long the sound was missing
- sticks plugged and pulled, USB and file system errors, a full or write-protected stick
- switches turned, loaded titles, files a deck refused, recordings on USB 1
- every 5 minutes one line with CPU, free memory and temperature

**To report a problem:** set MOD LOGS to ON, pull the stick and insert it again (so that the loading is in the log
too), and let the problem happen. After a freeze wait 10 s before you switch the player off. Then send the whole
`RX2_LOG.txt`. It contains the titles of the tracks you loaded. If the mods do not load at all and there is
no UTILITY entry, create `RX2_MODS.txt` with the line `MOD LOGS = ON` on a computer; if the player software
dies while loading, the log is in `RX2_LOGS/LOAD_FAILED.txt`.

The log grows on the stick while the player runs, so it survives a crash or a power cut. The file always has
64 KB and holds the last sessions, the newest one at the end; the oldest go first. Each line starts with the seconds since
the player was switched on. With MOD LOGS ON a stick gets a few small writes per minute; switch it OFF again
when you are done. The folder `RX2_RUNTIME` of version 2.0 is not used any more, you can delete it.

For developers: `../shared-code/rx2log.h` (one line from any mod: `rtlogf`), `../shared-code/rx2diag.c` (what is watched, the
file on the stick, the crash handler). `HANG` and `CRASH` lines give addresses in `rbp` or `name.so+offset`, the
calls come from the stack and may include old ones.

## Unload on removal
`KEEP MODS` (OFF/ON, registered by `ui-fps-boost/uifps_menu.c`, checked by the watcher in
`../shared-code/rx2reg.c`) can disable the unload below. It is not saved to `RX2_MODS.txt`; default OFF.
While ON, a missing stick is ignored and the mods stay installed. After a pull with KEEP MODS ON, any stick
in that slot, also the same one again, is treated as a different stick: its `RX2_MODS.txt` is not read or
written, and switch changes are not saved until the mods are loaded again. Set to OFF before a pull, the next
removal unloads as usual; set to OFF after a pull, the watcher unloads within ~2 s, whatever stick is in.

`../shared-code/rx2reg.c` (in every hook): before a mod changes a word in rbp it notes the original in
the patch log in `/dev/shm/rx2mods.reg`. The loader writes the mount point of the installing stick
to `/dev/shm/rx2mods.src`. One thread in rbp (started once, sleeps 2 s between looks at
`/proc/mounts`) sees that mount go, sets the menu copy's count back to the 22 stock rows, switches
every mod OFF, then starts a helper that shares rbp's
memory (a fork would have to commit rbp's ~800 MB), ptrace-stops every other rbp thread (it signals all
of them first and then waits, since the audio thread can keep CPU 2 from the threads below it), writes the
original words back and lets the threads go. Then the switches return to their defaults and the
install markers are deleted. The hook `.so` files stay mapped (they cannot be unmapped while a
thread might still return through them, ~400 KB) and are reused on the next insert.

The seven UTILITY literal words are the one exception: they keep pointing at the heap copy of the
table. rbp's UTILITY code never checks the cursor against the table's count: a list that was opened
with the mod rows still counts them, so scrolling there after the table went back to the 22-entry
stock one would call text bytes behind that table as code (rbp crashes, the screen freezes; seen
in the emulator). In the copy every row stays valid; the mod rows only stop being counted, and a
later install reuses the same copy.

## CPU and RAM
- Built for the RX2's CPU (ARMv7-A, VFPv3/NEON, soft-float calls like rbp): float math runs on the
  FPU. Decoding FLAC this way is 2.3–2.6× faster than the old ARMv5 soft-float build (measured in
  the emulator on the same files, identical output).
- With a switch OFF its hook only checks one word and calls the stock code. FLAC copies the decoded
  frames straight through (no per-sample division).
- Both decks loaded and paused, all mods in, BASS DRY, BPM snap, artist, 4-32 and USB1+2 on: CPU core 1 (audio) 38-43 % busy in the emulator, 30-34 %
  stock. Not measured on the device.
- The dashboard's buffer exists only while it is shown; the log takes at most 40 KB of RAM, with MOD LOGS OFF nothing; the
  `.so` files are stripped (~400 KB in `/dev/shm` for all fourteen).

## UTILITY switches
`../shared-code/rx2modmenu.c` (included into each hook) adds one UTILITY entry per switchable mod. The
RX2's UTILITY list is a C table in rbp (`stUtilityObjects` @ `0x4e8348`, count @ `0x4e8344`, 0x38
bytes per entry: name, options, value, edit value, then InitItem/SetLine/StartEdit/SelMenu/
IsModified/EnterMenu/IsGrey/Reset). The first hook that installs copies the 22 stock entries into
a bigger block in the heap, appends the mod entries and points the seven literal-pool words that
reference the table at the copy; stock entries keep their own code. The state of each mod (ON/OFF, or the number of
its option: `rx2mod_register_opts` takes the option texts) is a word in `/dev/shm/rx2mods.reg`, shared by every hook (and by `ui-fps`, which registers its
own entry in the same menu). Each mod sets its switch's start value when it registers.

## Tests
From `mods/`: `sh tools/settingstest.sh` (settings file) and `sh tools/diagtest.sh` (log, crash handler) run the real code on
small file systems in docker: torn writes, full sticks, rubbish in the files, crashes. `sh tools/whitetest.sh` checks the
colours of white mode, `sh tools/crushtest.sh` the sound of the bitcrusher.

## Build
`../build-mods.sh` builds the hooks in docker (`rx2-mods:latest`), writes the
`*_install` offsets into every `autoexec.sh`, and rebuilds all `dist/autoexec.bin`
(the key is read from `build/sysroot/usr/local/pdj/aes256.key`). Every switch starts at stock;
`START_ON=1 sh mods/build-mods.sh` builds an image that starts with BASS DRY, BPM snap, artist, beat jump 4-32
and MASTER REC USB1+2 switched on.
