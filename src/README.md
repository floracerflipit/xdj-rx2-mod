# Source code

How to build: see "Building from source" in the [main README](../README.md).

| Folder | What is in it |
|---|---|
| `firmware-setup/` | script that unpacks the libraries from your own firmware |
| `packaging-tools/` | `mkautoexec.py` packs and encrypts `autoexec.bin`, `abipatch.py` makes a program run on the player's old kernel, `cramfs_extract.py` unpacks the firmware's file system |
| `mods/all-mods-stick/` | the start script of the released `autoexec.bin`, and a list of all patched addresses |
| `mods/injector/` | `inject.c` loads a mod into the running player; `probe.c` and its script are a harmless first test |
| `mods/shared-code/` | UTILITY switches, list of changed code and unload, used by every mod; `rx2settings.c` remembers the switches in `RX2_MODS.txt`, `rx2log.h` and `rx2diag.c` write the log |
| `mods/flac-playback/` | FLAC and 32-bit WAV playback |
| `mods/beat-fx-bass-dry/` | BEAT FX BASS DRY (`old-loaders/`: start scripts of earlier versions, not used any more) |
| `mods/tempo-bpm-snap/` | TEMPO BPM SNAP |
| `mods/artist-in-title/` | ARTIST IN TITLE |
| `mods/master-rec/` | MASTER REC to USB1, USB2 or both |
| `mods/beat-jump/` | BEAT JUMP 4-32 |
| `mods/3band-waveform/` | 3BAND waveform |
| `mods/key-shift/` | KEY SHIFT + numeric key sort (`KEY SORT NUMERIC`) |
| `mods/gate-cue/` | GATE CUE |
| `mods/bitcrush/` | BITCRUSH |
| `mods/aux-eq/` | AUX EQ |
| `mods/white-mode/` | WHITE MODE |
| `mods/ui-fps-boost/` | UI FPS BOOST |
| `mods/dev-dashboard/` | DEV DASHBOARD |
| `mods/test-programs/` | tests (`settingstest.sh`, `diagtest.sh`, `whitetest.sh`, `crushtest.sh`, `auxbench.sh`) and small measuring programs used while developing, not on the stick |
| `mods/example-mod/` | minimal example to start your own mod |
