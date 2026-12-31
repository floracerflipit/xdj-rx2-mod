# ui-fps-boost — higher screen frame rate for the XDJ-RX2 (RAM-only)

The RX2 (firmware 1.43) draws its whole screen in one task, `gui_task` (rbp `0xc2218`,
pinned to CPU core 0): draw a frame (`ui_com_draw`), measure how long it took, sleep the
rest of **50 ms**. The screen is therefore capped at **20 fps**; a frame that takes longer
than 50 ms is followed at once.

```
c2240  get_tim(&t0)
c2248  ui_com_draw()
c2250  get_tim(&t1)
c225c  cmp  r4, #49        ; elapsed ms
c2260  bls  c2288          ; <= 49 -> sleep
c2288  rsb  r0, r4, #50    ; 50 - elapsed
c228c  bl   dly_tsk
```

The mod rewrites the two immediates (`49` / `50`) in the running rbp for a shorter period.
UTILITY `UI FPS BOOST` has five steps:

| Step | period | limit |
|---|---|---|
| `OFF` (default after inserting the stick) | 50 ms, the stock words | 20 fps |
| `30` | 33 ms | 30 fps |
| `40` | 25 ms | 40 fps |
| `50` | 20 ms | 50 fps |
| `60` | 17 ms | 59 fps |

**Each step is an upper limit, not a guaranteed frame rate.** The player draws as many frames as its processor
can manage: a frame that takes longer than the period is simply followed at once. On a real XDJ-RX2 with tracks
playing we have seen about 30 fps at most, also with the limit at 40, 50 or 60. The higher steps mainly remove
the cap; the hardware decides what is reached. No file
on the device changes; a reboot is stock again.

> With `WHITE MODE` ON this switch stays at OFF and its row is grey (see `../white-mode/README.md`).

> A higher step means more load on the processor and more heat. Use at your own risk: no liability for
> overheating or hardware damage, see `DISCLAIMER.md`.

## Use

Stick root: `autoexec.bin` (from `dist/`). Insert the stick while the player runs, then choose a step in
**UTILITY > UI FPS BOOST**.

**Which step fits?** `gui_task` runs at real-time priority 24 on core 0, below the panel, the browser and
track loading (27 to 39); the audio engine is on core 1. Open the dev dashboard
(`../dev-dashboard`) with two tracks playing and stay on each step for about 30 s and
watch the real screen updates and the load it shows. A step is too high once the updates no longer follow it or CPU 1 stays
near 100 %: then nothing is left for the kernel's own work on that core. Measured on a real RX2 at 30 fps
with an earlier version and two decks playing: CPU 1 about 80 %, peak 90 %.

The entry `UI FPS BOOST` sits at the end of **UTILITY** (hold MENU). If another mod drew the
menu before, the entry joins it; the state is in RAM (`/dev/shm/rx2mods.reg`) and is
remembered in `RX2_MODS.txt` on the stick. This .so loads last, so it also registers the two
non-mod switches at the end of UTILITY: `KEEP MODS` (live only, OFF/ON, not in
`RX2_MODS.txt`) and `MOD LOGS` (OFF/ON, remembered). The all-mods stick (`../all-mods-stick`) contains this mod. The entry is a small injected library (`uifps_menu.so`, via `inject.bin`; source
`uifps_menu.c` + `../shared-code/rx2modmenu.c`); the frame-rate patch itself stays the plain
`/proc/<pid>/mem` write.

Safety: the script checks the 60 bytes around both instructions against firmware 1.43
(immediates masked) and changes nothing on any other firmware; it reads both words back
after writing.

## Tested

In the emulator (the real 1.43 kernel, rootfs and rbp under QEMU), through the real
path: stick → udev → `decrypt_autoexec.sh` → `autoexec.sh`. Every step writes its two words, `OFF` the stock
ones. With two 12-minute FLAC tracks playing:

| Step | updates/s | CPU 1 (screen, browser) | CPU 2 (audio) |
|---|---|---|---|
| `OFF` | 19 | 35–45 % | 78–86 % |
| `30` | 28 | 45–54 % | 87–92 % |
| `40` | 36 | 52–61 % | 86–96 % |
| `50` | 41 | 65–82 % | 100 % |
| `60` | 47 | 67–79 % | 100 % |

The emulated CPU weighs the two cores differently from the real one (the device showed CPU 1 ~80 % and CPU 2
35–40 % at 30 fps), so the table shows that each step takes effect and costs more, not which one suits the device.

Build: `../build-mods.sh` (builds `uifps_menu.so`, sets its offset in `autoexec.sh`, then
`dist/autoexec.bin`). SHA-256 of the current `dist/autoexec.bin`: see `../build-mods.sh` output.
