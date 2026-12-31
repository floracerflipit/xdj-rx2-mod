# v2.3: KEEP MODS

14 mods in one `autoexec.bin` for the Pioneer DJ **XDJ-RX2**. **RAM only**, nothing is written to the player's flash. **Pull the stick and the player is stock again within about 3 seconds**, unless you switch on the new KEEP MODS.

> **Firmware v1.43 only.** Tested in the emulator and on a real XDJ-RX2. So far that is one player only, so try this version at home before you take it to a gig.
>
> **Use at your own risk:** no warranty and no liability, including for overheating or hardware damage.

### New
- **KEEP MODS:** a new switch at the end of UTILITY. Set it to ON and the mods stay when you pull the stick, until you set it back to OFF or switch the player off. It always starts OFF and is not remembered. Thanks to @ethernet8023!
- **Empty decks show `mods by floracerflipit`** in the title bar, so everybody can see that the player is modded. It is gone as soon as you load a track, and after the mods are unloaded.

### Good to know
- **Handing over the player? Set KEEP MODS to OFF first**, or reboot without the stick. Otherwise your mods keep running for the next DJ.
- After you have pulled the stick with KEEP MODS on, switch changes are not saved until the mods are loaded again. Other sticks are not touched.
- On a new stick everything starts OFF. Only FLAC / 32-bit WAV playback has no switch and is there right away.
- **Switch on only the mods you really use.** Constant extra load and heat are unlikely to do the player's processor any good.

### Install
1. Copy **`autoexec.bin`** to the root of your **FAT32** stick, not into a folder. We recommend the stick your music is on.
2. Insert it while the player is **running** and wait 30 to 60 seconds.
3. Hold **MENU** and switch on the mods you really use, at the end of the list.

**Coming from an older version:** replace the file on the stick, then restart the player once. Your switches from v2.1 and v2.2 are kept.

### Found a problem?
Set **MOD LOGS** to ON, pull the stick and insert it again, and let the problem happen. If the player freezes, wait 10 seconds before you switch it off. Then open an issue with `RX2_LOGS/RX2_LOG.txt` and write what you did last. The file contains the titles of the tracks you loaded.

### Contributors
@floracerflipit, @ethernet8023 (KEEP MODS, idea and original code of the bitcrush), @dgarlans (idea for the remembered switches) and [Claude](https://claude.com/claude-code) by Anthropic (code, reverse engineering, emulator tests, documentation).

### Checksum (SHA-256)
```
bd87b77617d4205a60facce7f325ce90fe32c53b19e5e51f6fc76aff041e0dc9  autoexec.bin
```

**Use at your own risk. No warranty and no liability of any kind**, including for overheating, hardware damage or data loss. The mods put extra load on the player's processor and can freeze the player (power-cycle to recover). Unofficial, not affiliated with Pioneer DJ / AlphaTheta. See DISCLAIMER.md.
