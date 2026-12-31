# key-shift — change a deck's key with the SEARCH keys

Part of the all-mods stick (`../all-mods-stick`). UTILITY `KEY SHIFT`, **starts OFF**; UTILITY
`KEY SORT NUMERIC`, **starts ON**. RAM only.

Modelled on KEY SHIFT of the CDJ-3000, but in steps on the Camelot wheel instead of semitones.

## Use

| Key | What it does |
|---|---|
| SEARCH ►► / ◄◄ | key one Camelot step up / down (±2 at most), the tempo stays |
| both SEARCH keys together | back to the original key |
| MASTER TEMPO off | back to the original key (the shift needs MASTER TEMPO and switches it on itself) |
| SHIFT + SEARCH | search as in stock |
| another track | original key |

In loop adjust and in PC control the SEARCH keys work as in stock. Switch OFF: everything stock, a
shift that is running goes back to zero.

From 5A you reach 3A, 4A, 5A, 6A and 7A; it wraps at 12 (12A → 1A → 2A). A step is a fifth, and the mod
takes the shortest way there:

| Step | Example | Semitones |
|---|---|---|
| +2 | 5A → 7A | +2 |
| +1 | 5A → 6A | −5 |
| −1 | 5A → 4A | +5 |
| −2 | 5A → 3A | −2 |

So the track sounds clearly lower or higher at ±1 than at ±2.

## Display
The ♭♯ line of the deck shows the shifted key **in the notation used on the stick**: `5A` → `6A`,
`Abm` → `Ebm`, `Cm` → `Gm`, `05A` → `06A`, `10m` → `11m`. Behind it are the steps in green: `7A +2`. If the
track has no key (no rekordbox export), the line stays empty as in stock. The browse list keeps the
track's own key.

## Numeric key sort (KEY SORT NUMERIC, default ON)
Stock `SORT` › `KEY` sorts key names as strings: `1A`, `1B`, `10A`, `10B`, ..., `2A`, `2B`. With
`KEY SORT NUMERIC` ON, the browse list sorts keys numerically: `1A`, `1B`, `2A`, `2B`, ..., `10A`,
`10B`, `11A`, ..., `12B`. The key text on screen is unchanged. Turn `KEY SORT NUMERIC` OFF in
UTILITY for stock string order; the choice is remembered in `RX2_MODS.txt` like the other switches.
- Patches: `ListStructSortKeySet` (`0x13da38`), `ListBuf_InsertEnd` (`0x143250`),
  `ListBuf_GetPreFix` (`0x1416e0`). While `ListStructSortKeySet` builds sort item 12 (`KEY`), a flag
  is set; `ListBuf_GetPreFix` zero-pads Camelot key prefixes (`1A` → `01A`) so the stock string
  comparator orders them numerically; `ListBuf_InsertEnd` clears the flag after the sort. Display
  strings are untouched.

## How
- rbp does MASTER TEMPO with `dsp::TimeStretchFGPR`. The mod runs it at tempo s/p (p = 2^(semitones/12)),
  takes n·p frames per block and resamples them to n frames with a sinc filter (24 taps, NEON). p is a fixed
  fraction a/b per step (at most 0.6 cent off), so exactly b phases are enough. Pitch × p, tempo unchanged.
- Patched: three words of the FGPR method table (`0x3fa244`, `0x3fa248`, `0x3fa254`) and four function
  starts: `onKey_SearchFwd/Rev` (`0x29d150`, `0x29d3b0`), `setMasterTempo` (`0x4848c`),
  `ConvertPlayTitle2Gui` (`0x234850`, display).
- Supply: a stock thread computes ahead in jobs of 512 frames. `operate` (`0x9f104`) resets the counter
  to the next job (`+0x199794`) to 512 each time and forgets what was used beyond it. With rbp's
  64-frame blocks that is always 0, with the odd amounts of this mod it is not, and the supply would run dry
  every 0.5 to 6 s (a short dropout). The mod counts itself and sets the counter after each call.
- Green number: one word of the draw table (`0x417318`, `NS_PALRender_DrawText`).
- Without a shift the stock function runs after one check per audio block.

## Limits
- Every press restarts the time stretcher. Until it takes over (about 80 ms) rbp uses its simpler
  method, as when MASTER TEMPO is switched on.
- Loading the same track again is an instant double on the RX2, not a new track: the shift stays.
- As with stock MASTER TEMPO, beats move by a few milliseconds (largest offset measured: ±2 ≈ 4 ms,
  −1 ≈ 7 ms, +1 ≈ 13 ms), and pure tones are up to 9 cents off.
- Voices move with the key. At ±1 (5 semitones) this is easy to hear.
- Scratching and pausing play the unstretched pitch, as in stock.
- CPU share over both cores in the emulator, two decks playing: no shift 38–40 %, 6 semitones up 50–51 %,
  6 down 38 %.
