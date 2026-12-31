# key-shift — change a deck's key with the SEARCH keys

Part of the all-mods stick (`../all-mods-stick`). UTILITY `KEY SHIFT`: `OFF` (starts here), `CAMELOT`,
`SEMITONE`, `SHIFT+CAMELOT`, `SHIFT+SEMITONE`. RAM only.

Modelled on KEY SHIFT of the CDJ-3000. Two kinds of steps: on the Camelot wheel (a fifth per step, as
before) or in semitones (one semitone per step).

## Use

| Mode | SEARCH ►► / ◄◄ without SHIFT | SHIFT + SEARCH ►► / ◄◄ |
|---|---|---|
| `OFF` | stock search | stock search |
| `CAMELOT` | key one Camelot step up / down (±2 at most), tempo stays | stock search |
| `SEMITONE` | key one semitone up / down (±2 at most), tempo stays | stock search |
| `SHIFT+CAMELOT` | stock search | key one Camelot step up / down (±2 at most), tempo stays |
| `SHIFT+SEMITONE` | stock search | key one semitone up / down (±2 at most), tempo stays |

The shift is decided on the SEARCH press; hold and release follow that press. In the `SHIFT+` modes the
plain SEARCH keys keep their stock search (press and hold repeat as usual); held SHIFT + SEARCH shifts.
In `CAMELOT` / `SEMITONE`, SHIFT + SEARCH searches as in stock.

| Key | What it does |
|---|---|
| both SEARCH keys together | back to the original key (in either kind of step) |
| MASTER TEMPO off | back to the original key (the shift needs MASTER TEMPO and switches it on itself) |
| another track | original key |
| SEARCH in loop adjust or PC control | stock |

Switch `OFF`: everything is stock, and a shift that is running goes back to zero. Switching to another
mode also clears the shift. An old `RX2_MODS.txt` with `KEY SHIFT = ON` reads as `CAMELOT`, the previous
behaviour.

### Camelot steps
From 5A you reach 3A, 4A, 5A, 6A and 7A; it wraps at 12 (12A → 1A → 2A). A step is a fifth, and the mod
takes the shortest way there:

| Step | Example | Semitones |
|---|---|---|
| +2 | 5A → 7A | +2 |
| +1 | 5A → 6A | −5 |
| −1 | 5A → 4A | +5 |
| −2 | 5A → 3A | −2 |

So the track sounds clearly lower or higher at ±1 than at ±2.

### Semitone steps
Each press moves the pitch by one semitone, up to ±2 semitones. The deck's key name moves by the same
amount, so 5A (C minor) one semitone up becomes 12A (C# minor): the Camelot number changes by 7 per
semitone. The pitch ratios below are off by at most 0.1 cent (±1) and 0.02 cent (±2).

## Display
The ♭♯ line of the deck shows the shifted key **in the notation used on the stick**: `5A` → `6A`,
`Abm` → `Ebm`, `Cm` → `Gm`, `05A` → `06A`, `10m` → `11m`. Behind it is the shift in green, in steps of
the current mode: `7A +2` in Camelot modes, `06A +1` in semitone modes (the green `+1` / `+2` is one or
two Camelot steps in Camelot mode, one or two semitones in semitone mode). If the track has no key (no
rekordbox export), the line stays empty as in stock. The browse list keeps the track's own key.

## How
- rbp does MASTER TEMPO with `dsp::TimeStretchFGPR`. The mod runs it at tempo s/p (p = 2^(semitones/12)),
  takes n·p frames per block and resamples them to n frames with a sinc filter (24 taps, NEON). p is a fixed
  fraction a/b per step, so exactly b phases are enough. Pitch × p, tempo unchanged:
  Camelot steps use `49/55, 227/170, 1/1, 170/227, 55/49`; semitone steps use
  `49/55, 84/89, 1/1, 89/84, 55/49` (steps −2..+2).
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
- Voices move with the key. At ±1 semitone this is easy to hear.
- Scratching and pausing play the unstretched pitch, as in stock.
- CPU share over both cores in the emulator, two decks playing: no shift 38–40 %, 6 semitones up 50–51 %,
  6 down 38 %.
