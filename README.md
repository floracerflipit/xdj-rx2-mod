# XDJ-RX2 Firmware Mods

**Reversible, RAM-only firmware mods** for the **Pioneer DJ XDJ-RX2**, all on one USB stick:

| Mod | What you get | Switch in UTILITY |
|---|---|---|
| **FLAC + 32-bit WAV** | plays `.flac` up to 192 kHz, and the WAV files the stock firmware rejects with `E-8395` | none, always there |
| **BEAT FX BASS DRY** | echo, delay, spiral, reverb and flanger leave the bass clean | OFF / ON |
| **TEMPO BPM SNAP** | the tempo fader lands on whole BPM: 128 → 129 → 130 | OFF / ON |
| **ARTIST IN TITLE** | `Title - Artist` in the browser and on the decks | OFF / ON |
| **MASTER REC** | record to USB2, USB1 or both sticks at once | USB2 (stock) / USB1 / USB1+2 |
| **BEAT JUMP** | the beat jump pads jump 4, 8, 16 and 32 beats | 1-8 (stock) / 4-32 |
| **3BAND waveform** | a third waveform colour beside BLUE and RGB: low, mid, high | none, choose it in SHORTCUT |
| **KEY SHIFT** | change the key with the SEARCH keys, in Camelot steps, tempo unchanged | OFF / ON |
| **GATE CUE** | a hot cue plays only while you hold its pad | OFF / ON |
| **BITCRUSH** | hold DUB ECHO for a bitcrusher on the COLOR knobs | OFF / ON |
| **AUX EQ** | the MIC section's HI and LOW knobs work on the AUX input | OFF / ON |
| **WHITE MODE** | light screen colours: white background, black text | OFF / ON |
| **UI FPS BOOST** | smoother screen: raises the 20 fps limit to 30, 40, 50 or 60 (about 30 fps reached in use) | OFF / 30 / 40 / 50 / 60 |
| **DEV DASHBOARD** | live overlay with CPU, RAM, temperature and the state of every mod | OFF / ON |
| **MOD LOGS** | not a mod: writes a log to the stick when you need to find a problem | OFF / ON |
| **KEEP MODS** | pulling the stick leaves the mods running until you set it back to OFF (live only, not remembered on the stick) | OFF / ON |

**Every switch starts OFF, and the stick remembers what you switch on.** On a new stick the player behaves as before
until you switch a mod on in UTILITY. Next time you insert that stick, your switches are back. Only FLAC / 32-bit
WAV playback is there right away. While the mods are loaded, a deck without a track shows `mods by floracerflipit` in
its title bar, so everybody can see that the player is modded.

> 💡 **Recommendation: switch on only the mods you really use.** The player's processor was not designed to run this
> many extras at once. On our XDJ-RX2 everything worked with all mods on at the same time, but constant extra load
> and heat are unlikely to do the processor's lifespan any good.

Everything happens **in RAM only**. Nothing is ever written to the device's flash.
**Pull the stick and the player is stock again within about 3 seconds. A reboot without the stick does the
same.** Only the switch KEEP MODS changes that: with it ON the mods stay until you set it to OFF or reboot.

> ⚠️ **Use at your own risk. No warranty and no liability of any kind**, including for overheating, hardware
> damage, data loss or a failed gig. The mods put extra load on the player's processor and can freeze the player
> (power-cycle to recover). Unofficial, not affiliated with Pioneer DJ / AlphaTheta.
> **Please read [DISCLAIMER.md](DISCLAIMER.md) before using this.**

---

## Before and after

| | Stock | With mods |
|---|---|---|
| **Track list** | ![Stock track list: titles only](img/stock-track-list.png) | ![Track list with title and artist](img/track-list.png) |
| **Decks** | ![Stock deck screen with RGB waveforms](img/stock-deck.png) | ![Deck screen with 3BAND waveforms and the artist in the title](img/deck-3band.png) |
| **SHORTCUT** | ![Stock SHORTCUT screen: BLUE and RGB](img/stock-shortcut.png) | ![SHORTCUT screen with the third waveform colour 3BAND](img/shortcut.png) |
| **WHITE MODE** | ![Stock deck screen with RGB waveforms](img/stock-deck.png) | ![Deck screen in light colours](img/white-mode.png) |
| **UTILITY** | ![End of the stock UTILITY list](img/stock-utility.png) | ![End of the UTILITY list with the switches of the mods](img/utility.png) |

The pictures come from an emulator that runs the real 1.43 firmware. Titles, artists and playlists are made up.
The WHITE MODE picture was taken with 3BAND waveforms switched on as well.

---

## Compatibility

| | |
|---|---|
| Device | Pioneer DJ **XDJ-RX2** |
| Firmware | **v1.43** only: the image patches functions at addresses specific to this version |
| Other firmware | ❌ **Not supported.** Do not use the prebuilt image on any other firmware. |

**What was tested where:** version 2.2 was tested in an emulator that runs the real 1.43 firmware, and on a real
XDJ-RX2 without problems. So far it is one player only, so try it at home before you take it to a gig.

---

## Quick start

1. Download **`autoexec.bin`** from the [Releases](../../releases) page (or
   [`autoexec.bin`](autoexec.bin) from this page).
2. Copy it to the **root of your FAT32 USB stick**, not into a folder. The name must stay exactly `autoexec.bin`.
   **Recommendation: use the stick your music is on.** This one file next to your music and the rekordbox folders is
   all you need, no second stick. That is how we use it, and everything worked great.
3. With the **player already powered on and running**, insert the stick into **either USB
   slot**. Wait about 30–60 seconds.
4. **Hold MENU** to open **UTILITY** and switch on what you really use. The mods are at the end of the list. OFF is
   stock (for `MASTER REC` that is `USB2`, for `BEAT JUMP` it is `1-8`). The stick remembers your choice.

**To undo:** pull the stick, or reboot without it. The mods run as long as the stick with `autoexec.bin` stays in.
If you want to pull the stick but keep the mods running, set **KEEP MODS** to ON first (see below).

**Updating from an older version:** put the new `autoexec.bin` on the stick and restart the player once.

Notes:
- If a deck still holds a FLAC or 32-bit WAV track when you pull the stick, the player shows its usual "Cannot
  play track".
- If you pull the stick in the first seconds, while the player is still reading it, the next insert can take about a
  minute longer until the mods are there.
- The folder `RX2_RUNTIME` of older versions is not used any more. You can delete it.

### Your switches: `RX2_MODS.txt`

The first insert creates the file `RX2_MODS.txt` in the top folder of the stick. When you turn a switch in UTILITY, the
player saves it there within about 2 seconds. When you insert the stick again, also after a reboot, it sets the
switches from the file a few seconds after the mods have loaded. Every stick has its own file.

You can also edit it on a computer: change the word after the `=` sign. The possible values are at the end of each
line. (`KEEP MODS` is the one UTILITY switch not stored here: it is live only, see below.)

```
KEY SHIFT = ON              # OFF / ON
MASTER REC = USB1+2         # USB2 / USB1 / USB1+2
UI FPS BOOST = 40           # OFF / 30 / 40 / 50 / 60
```

**To start with everything OFF again, delete the file.**

Idea by [dgarlans](https://github.com/dgarlans), thank you!

### Keep mods after pulling the stick
**KEEP MODS** (OFF / ON, default **OFF**) is a live switch at the end of UTILITY.
- Set it to **ON** and pulling the stick no longer unloads the mods: they stay in RAM until the player is
  switched off, and the mod menu stays usable.
- Set it back to **OFF** before you have pulled the stick: nothing happens yet; the next pull unloads as usual.
- Set it back to **OFF** after you have pulled the stick: the mods unload within about 2 seconds, even if another
  stick (or the same one again) is in that slot. To load them again, insert the mod stick again.
- This one switch is deliberately **not** written to or read from `RX2_MODS.txt`; it is live only and starts at
  **OFF** on every boot. (If you want the normal unload on every pull, leave it at OFF.)
- After a pull with **KEEP MODS** ON, the watcher treats whatever stick is in that slot from then on as a
  different stick: it will not read or write its `RX2_MODS.txt`, and switch changes are no longer saved to the
  stick until the mods are loaded again (or you switch KEEP MODS OFF to unload).

### Made for gigs with a change of DJs

Unloading on stick removal was designed on purpose for live gigs where an XDJ-RX2 is already in the booth. You
do not change that player for good: take your stick out at the end of your set, and about 3 seconds later all mods
are gone and the player works as it did before. So the next artist who does not want any mods gets a stock player.

**Using KEEP MODS? Set it back to OFF before you hand over the player**, otherwise your mods keep running for the next
DJ. A reboot without the stick also removes them.

**No guarantee here either:** the player can still freeze or crash, while the mods are running and also while they
are being loaded or unloaded. A reboot without the stick always brings back the stock player.

---

## Something does not work?

1. Set **MOD LOGS** to ON in UTILITY.
2. Pull the stick and insert it again, so that the loading is in the log too.
3. Let the problem happen. If the player freezes, wait 10 seconds before you switch it off.
4. Open an [issue](../../issues), attach **`RX2_LOGS/RX2_LOG.txt`** from the stick and write what you did last.
5. Switch MOD LOGS OFF again.

If the mods do not load at all and UTILITY has no new entries, create `RX2_MODS.txt` on a computer with the line
`MOD LOGS = ON`, insert the stick again and also attach `RX2_LOGS/LOAD_FAILED.txt` if it is there.

The log shows crashes, freezes, audio dropouts, loading and stick errors, the switches, CPU load and temperature.
**It also contains the titles of the tracks you loaded**, so look at it before you post it in public. It always has 64 KB;
the oldest entries go first. With MOD LOGS OFF nothing is logged.

---

## The mods in detail

**FLAC and 32-bit WAV.** `.flac` files show up in the USB folder browser and in rekordbox exports, with
rekordbox's waveform, cues and key. 44.1 / 48 kHz (16/24-bit) is bit-exact; 88.2 / 96 / 176.4 / 192 kHz are
downsampled on the fly, because the RX2 engine runs at most 48 kHz. 16/24-bit WAV, MP3, AAC and AIFF stay on
the stock path. Decoded with dr_flac and dr_wav.
→ [`flac-playback`](src/mods/flac-playback/README.md)

**BEAT FX BASS DRY.** A 4th-order crossover at 284 Hz keeps the bass out of ECHO, DELAY, SPIRAL, REVERB and
FLANGER. TRANS, ROLL and PITCH stay stock. TAP keeps its stock function.
→ [`beat-fx-bass-dry`](src/mods/beat-fx-bass-dry/README.md)

**TEMPO BPM SNAP.** Works at ±6, ±10 and ±16 %. WIDE and tracks without a BPM stay stepless.
→ [`tempo-bpm-snap`](src/mods/tempo-bpm-snap/README.md)

**ARTIST IN TITLE.** Browse lists, playlist preview, TAG LIST and the deck title. In FOLDER the list keeps the
file names; the deck reads the tags. → [`artist-in-title`](src/mods/artist-in-title/README.md)

**MASTER REC.** With `USB1+2` both sticks get the same recording; with only one stick in, that one is used.
→ [`master-rec`](src/mods/master-rec/README.md)

**BEAT JUMP.** 32 beats fit from about 109 BPM, because the player only jumps inside the audio it holds in
memory. Pads that cannot jump stay dark. → [`beat-jump`](src/mods/beat-jump/README.md)

**3BAND waveform.** SHORTCUT → WAVEFORM COLOR → `3BAND`. Needs tracks exported by rekordbox 6 or 7, other
tracks stay RGB. Inspired by [JaNeinHub/XDJ-RX-Mod](https://github.com/JaNeinHub/XDJ-RX-Mod). → [`3band-waveform`](src/mods/3band-waveform/README.md)

**KEY SHIFT.** SEARCH ►► / ◄◄ move the key one step on the Camelot wheel, up to ±2 (5A → 6A → 7A). Both keys
together go back. The deck shows the new key and the steps in green. SHIFT + SEARCH searches as usual.
→ [`key-shift`](src/mods/key-shift/README.md)

<img src="img/key-shift.png" width="560" alt="Deck 1 shifted from 2A to 4A, with +2 in green beside the key">

**GATE CUE.** From a standing deck, a hot cue plays while its pad is held, then the deck returns to it. Press
PLAY while holding to keep it playing. → [`gate-cue`](src/mods/gate-cue/README.md)

**BITCRUSH.** Hold DUB ECHO for half a second. COLOR left = crushed, right = crushed while the bass fades
out, middle = dry; PARAMETER sets how coarse it gets. Idea and original effect by
[ethernet8023](https://github.com/ethernet8023). → [`bitcrush`](src/mods/bitcrush/README.md)

**AUX EQ.** Treble and bass for an instrument or phone on AUX. The microphone keeps the EQ it had when you
switched the mod on. → [`aux-eq`](src/mods/aux-eq/README.md)

**WHITE MODE.** Dark and light change places, the hue stays: red is still red, and pale parts of a waveform turn dark.
Covers are not changed. It works at the stock 20 fps only: while it is ON, **UI FPS BOOST goes to OFF and cannot be switched on**
(its row is grey). Both together kept the processor so busy that sorting a list and loading a track took very long.
→ [`white-mode`](src/mods/white-mode/README.md)

**UI FPS BOOST.** The stock firmware caps the screen at 20 fps. The steps 30 to 60 raise that **upper limit**, they
do not guarantee a frame rate: how many frames are drawn depends on the load and on what the player's
processor can deliver. On a real XDJ-RX2 with tracks playing we have seen about 30 fps at most, also at the
higher steps. The boost costs CPU on the UI core; if browsing feels slow, choose a lower step.
It stays OFF while WHITE MODE is ON.
→ [`ui-fps-boost`](src/mods/ui-fps-boost/README.md)

**DEV DASHBOARD.** Switch it ON, then press **rekordbox** to open or close it, also while tracks play.
→ [`dev-dashboard`](src/mods/dev-dashboard/README.md)

<img src="img/dev-dashboard.png" width="560" alt="Dashboard over the deck screen: CPU, RAM, temperature and the state of every mod">

---

## How it works (short version)

The XDJ-RX2 runs one Linux player process, `rbp`. Restarting it freezes the deck, so the mods
**inject into the already-running `rbp`** and hot-patch it in RAM:

1. On insert, the firmware decrypts `autoexec.bin` and runs its `autoexec.sh` as root.
2. A small ARM **ptrace injector** attaches to `rbp`, makes it `dlopen()` each hook library
   from `/dev/shm`, and detaches. The player never stops. The injector deletes itself from RAM
   when it is done.
3. Each library installs **prologue detours** (8-byte `LDR PC,[PC,#-4]` patches) while every
   `rbp` thread is briefly stopped, so no thread sees a half-written instruction.
4. A shared registry in `/dev/shm` adds one UTILITY entry per switchable mod. OFF writes the
   original code back or passes straight through to it.
5. Every changed word is noted with its original value. When the stick is pulled, a thread in `rbp` writes all
   originals back. The mods are then gone without a reboot.

All 14 mods with their addresses: [`all-mods-stick`](src/mods/all-mods-stick/README.md).

📖 Technical notes (German): [`HANDOFF.md`](HANDOFF.md).

---

## Building from source

> **You must supply the Pioneer firmware and its decryption key yourself.** They are
> third-party proprietary property and are **deliberately not included** (see [NOTICE](NOTICE)
> and [`.gitignore`](.gitignore)). Extract both from the official XDJ-RX2 v1.43 update for your
> own device.

You need Docker. Put your own files next to `src/`:

```
firmware_analysis/
├── aes256.key
└── decrypted_v143/images/
    ├── rootfs.cramfs
    └── pdj.tar.gz
```

Then:

```sh
cd src
docker build -t rx2-mods:latest .
bash firmware-setup/10-build-sysroot.sh   # unpacks the libraries from your firmware
sh mods/build-mods.sh
```

`build-mods.sh` compiles the injector and all hooks against the device glibc 2.13, writes each
exported `*_install()` offset into the loader scripts, and packs
`mods/all-mods-stick/dist/autoexec.bin` (plus FLAC-only and FPS-only images). To build an
image that starts with BASS DRY, TEMPO BPM SNAP, ARTIST IN TITLE, BEAT JUMP `4-32` and MASTER REC `USB1+2`
switched on, run `START_ON=1 sh mods/build-mods.sh`. A rebuilt image
has the same content as the release but a different SHA-256, because the ISO inside carries
timestamps.

---

## Repository layout

```
.
├── autoexec.bin                  ← ready-to-use image (all mods)
├── SHA256SUMS.txt                ← its checksum
├── HANDOFF.md                    ← technical notes (German)
├── RELEASE_NOTES.md
├── img/                          ← the pictures in this README
├── LICENSE  LICENSES/  NOTICE  DISCLAIMER.md
└── src/                          ← source code of all mods and what is needed to build them
    ├── Dockerfile                ← build environment (ARM cross-compiler, ISO tools)
    ├── firmware-setup/           ← unpacks the libraries from your own firmware
    ├── packaging-tools/          ← packs and encrypts autoexec.bin
    └── mods/
        ├── build-mods.sh         ← builds everything
        ├── all-mods-stick/       ← start script that loads all 14 mods, list of all patches
        ├── injector/             ← loads a mod into the running player
        ├── shared-code/          ← UTILITY switches, RX2_MODS.txt, log and unload, used by every mod
        ├── flac-playback/  beat-fx-bass-dry/  tempo-bpm-snap/  artist-in-title/
        ├── master-rec/  beat-jump/  3band-waveform/  key-shift/  gate-cue/
        ├── bitcrush/  aux-eq/  white-mode/  ui-fps-boost/  dev-dashboard/     ← one folder per mod
        ├── test-programs/        ← tests and small measuring programs (not on the stick)
        └── example-mod/          ← minimal example to start your own mod
```

The compiled `.so` hooks, the injector and `dist/` images are build outputs and are not
committed; rebuild from source, or use the prebuilt image.

---

## Contributors

- [floracerflipit](https://github.com/floracerflipit): project, ideas, testing on the real player
- [Claude](https://claude.com/claude-code) (Anthropic): code, reverse engineering, emulator tests, documentation
- [ethernet8023](https://github.com/ethernet8023): idea and original code of the bitcrush mod, KEEP MODS switch
- [dgarlans](https://github.com/dgarlans): idea for the settings file that remembers the switches

---

## License & credits

**No commercial use, no patent rights. Playing gigs is allowed, also paid ones**; selling the mods, or players and
sticks with them, is not. Licensed under
[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/) with an additional
permission for DJ gigs, see [LICENSE](LICENSE). The loaders, the image
packer and the bitcrush mod contain work of others and stay under the
[MPL-2.0](LICENSES/MPL-2.0.txt). Versions up to v2.0 were published under the MPL-2.0. Provided "as is", without
warranty or liability, including for overheating or hardware damage, see [DISCLAIMER.md](DISCLAIMER.md).

- Crypto/delivery logic is derived from the
  [rx3-toolkit](https://github.com/Tratosca/rx3-toolkit) (MPL-2.0).
- The bitcrush mod is based on
  [pull request 3](https://github.com/floracerflipit/xdj-rx2-mod/pull/3) by
  [ethernet8023](https://github.com/ethernet8023).
- The 3BAND waveform was inspired by [JaNeinHub/XDJ-RX-Mod](https://github.com/JaNeinHub/XDJ-RX-Mod), the first
  mod with colour waveforms on the XDJ-RX, and by
  [thomas-alrek/xdj-rx-tools](https://github.com/thomas-alrek/xdj-rx-tools). Its colours also follow
  [beat-link](https://github.com/Deep-Symmetry/beat-link).
- FLAC/WAV decoding uses **dr_flac** and **dr_wav** from
  [mackron/dr_libs](https://github.com/mackron/dr_libs) (public domain / MIT-0).

Full attribution in [NOTICE](NOTICE).

"Pioneer DJ" and "XDJ-RX2" are trademarks of their respective owners. This is an independent,
unofficial project, not affiliated with Pioneer DJ / AlphaTheta.
