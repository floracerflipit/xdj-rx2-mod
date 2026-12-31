/* key_shift.c: KEY SHIFT: the SEARCH keys move a deck's key along the Camelot wheel, the tempo stays
 * (rbp v1.43, RAM only).
 *
 * SPDX-License-Identifier: CC-BY-NC-SA-4.0
 *
 * Keys (UTILITY switch "KEY SHIFT" ON): SEARCH >> / << = one step up / down on the Camelot wheel
 * per press, up to 2 either way (5A: 3A 4A 5A 6A 7A); both together = back to the original key.
 * A step is a fifth, so the pitch moves by the nearest semitones that give that key: +1 = 5 down,
 * +2 = 2 up, -1 = 5 up, -2 = 2 down. A press switches MASTER TEMPO on (the
 * shift needs it); switching MASTER TEMPO off, or loading another track, goes back to the
 * original key. Stock: SHIFT + SEARCH, SEARCH in loop adjust, decks in PC control, switch OFF.
 *
 * Sound: p = 2^(semitones/12), s = the deck's speed. rbp's own time stretcher
 * (dsp::TimeStretchFGPR) runs at s/p; each block pulls n*p frames from it and resamples them to
 * n (24-tap sinc). p is a fixed fraction a/b per step, so the filter needs exactly b phases and no
 * interpolation between them. The pitch is then x p, and the position still advances by
 * n*p * s/p = n*s. Voices move with the key, as on a CDJ. Three words of the FGPR vtable (object
 * vptr = 0x3fa238) are replaced:
 *   0x3fa244  operate(long pos, Float2 *out, long n)   stock 0x9f104
 *   0x3fa248  changeTrack                              stock 0x9fac0
 *   0x3fa254  setRate(float speed, bool now)           stock 0x9b050
 * Unshifted decks go straight to the stock functions.
 * FGPR fields: +84 last wanted speed, +96 its TimeStretchManager (= Player + 0xc0), +224 speed,
 * +0x1998bc frames its per-call arrays hold (one call must not ask for more), +0x1a1c20 "restart
 * at the next operate() position". Player+20 = deck (0 or 1).
 *
 * Keys: ui::PlayerInnards::onKey_SearchFwd/Rev are detoured. PlayerInnards: +38 deck (1 or 2),
 * +48 DjEngineIF, +52 SHIFT held; IKeyInput+11 low nibble: 0 press, 1 hold, 2/3 release.
 * DjEngineIF::setMasterTempo is detoured to notice MASTER TEMPO going off.
 *
 * Display: the deck panel of the waveform screen prints the UTF-16 text at 0x1e62ee8 + 548*deck
 * + 34 (+32 = its length). ConvertPlayTitle2Gui(deck) copies it there when rbp's UI task finds
 * Ui_MemoryCueCommentUpdate[deck] (0x1e67a40) set. The hook behind that copy writes the shifted
 * key, in the notation it came in, and a key press sets the flag once, so nothing polls. The shift
 * itself follows in green, in steps ("7A +2", hook_drawtext). Without
 * a key from the stick's rekordbox data the field stays empty as in stock. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <arm_neon.h>

#define VT_OPERATE  0x003fa244u
#define VT_CHTRACK  0x003fa248u
#define VT_SETRATE  0x003fa254u
#define FN_OPERATE  0x0009f104u
#define FN_CHTRACK  0x0009fac0u
#define FN_SETRATE  0x0009b050u
#define FN_SRCHFWD  0x0029d150u
#define FN_SRCHREV  0x0029d3b0u
#define FN_SETMT    0x0004848cu         /* DjEngineIF::setMasterTempo(ch, on) */
#define FN_ISMT     0x00048544u
#define FN_LOOPADJ  0x0004b754u         /* DjEngineIF::isLoopAdjustMode(ch) */
#define FN_TITLE    0x00234850u         /* ConvertPlayTitle2Gui(deck) */
#define FN_PCCTRL   0x000f70fcu         /* getPcControlOn(deck) */
#define KEYTEXT     0x01e62ee8u
#define KEYTEXT_SZ  548
#define TITLE_DIRTY 0x01e67a40u         /* int[2] */
#define VT_DRAWTEXT 0x00417318u         /* NS_PALRender method table, +44 = DrawText(render, glyph) */
#define FN_DRAWTEXT 0x00196460u
#define FN_TEXTW    0x00156ac8u         /* ui_com_draw_GetStrWidthHelper(font, text, length) */
#define FN_SORTKEY  0x0013da38u         /* ListStructSortKeySet(sort flags, sort item, dir) */
#define FN_INTEND   0x00143250u         /* ListBuf_InsertEnd(listbuf) - sorts with ListBuf_CmpRec2 */
#define FN_PREFIX   0x001416e0u         /* ListBuf_GetPreFix(listbuf, idx, which, u16 *out) */
#define KS_MAX      2                   /* Camelot steps either way */
#define TAPS        24
#define MAXN        512                 /* Player::update never asks for more */
#define INCAP       (TAPS * 2 + MAXN + MAXN / 2)

#include "../shared-code/rx2log.h"
static void rawlog(const char *s){ (void)write(2, s, strlen(s)); }
#include "../shared-code/rx2modmenu.c"
static volatile int32_t *g_on = &g_rx2mm_always_on;
static volatile int32_t *g_sort_on = &g_rx2mm_always_on;   /* KEY SORT NUMERIC, default ON */
static int g_key_sort;                  /* the sort being built is SORT > KEY (item 12) */

typedef long (*operate_fn)(void *, long, float *, long);
typedef void (*setrate_fn)(void *, float, int);

static volatile int32_t g_steps[2];      /* wanted shift per deck, in Camelot steps */

typedef struct {
    void  *obj;
    int    on, shift, have;              /* have = frames in `in` */
    int    k, r;                         /* read position in `in`: k + r/b frames */
    float  v;                            /* the speed rbp asked for */
    int    used;                         /* frames pulled since the stretcher's last restart */
    float  in[INCAP * 2];
} Deck;
static Deck g_d[2];

/* per step -2..+2: the semitones, and a/b ~ 2^(semitones/12), off by at most 0.6 cent */
static const int8_t SEMIS[2 * KS_MAX + 1] = { -2, 5, 0, -5, 2 };
static const struct { int16_t a, b; } RATIO[2 * KS_MAX + 1] = {
    { 49, 55 }, { 227, 170 }, { 1, 1 }, { 170, 227 }, { 55, 49 } };
#define ROWS 502                         /* sum of all b */
static float g_rows[ROWS][TAPS] __attribute__((aligned(32)));
static const float (*g_tab[2 * KS_MAX + 1])[TAPS];                   /* [step + 2][phase] */

/* ======================= windowed-sinc tables (no libm) ======================= */
#define PI 3.14159265358979323846
static double sn(double x){
    while (x > PI) x -= 2 * PI;
    while (x < -PI) x += 2 * PI;
    double t = x, s = x;
    for (int k = 1; k < 14; k++){ t *= -x * x / ((2 * k) * (2 * k + 1)); s += t; }
    return s;
}
static double i0(double x2, const double *inv){ double t = 1, s = 1; for (int k = 1; k < 24; k++){ t *= x2 * inv[k]; s += t; } return s; }
static void mktabs(void){
    const double b2 = 6.0 * 6.0;                                     /* Kaiser window, beta 6 */
    double inv[24]; int row = 0;
    for (int k = 1; k < 24; k++) inv[k] = 1 / (4.0 * k * k);
    for (int j = 0; j <= 2 * KS_MAX; j++){
        int a = RATIO[j].a, b = RATIO[j].b;
        double cut = a > b ? 0.90 * b / a : 0.90;                    /* 1 = Nyquist */
        /* sin(d*x) for evenly spaced x: s[k+1] = 2 cos(d) s[k] - s[k-1] */
        double d = PI * cut, c2 = 2 * sn(d + PI / 2);
        g_tab[j] = (const float (*)[TAPS])g_rows[row];
        for (int ph = 0; ph < b; ph++, row++){
            double x = -(TAPS / 2 - 1) - (double)ph / b, sum = 0, c[TAPS];
            double s0 = sn(d * (x - 1)), s1 = sn(d * x);
            for (int k = 0; k < TAPS; k++, x += 1){
                double r = x / (TAPS / 2), w = r * r < 1 ? i0(b2 * (1 - r * r), inv) : 0;
                c[k] = w * (x * x < 1e-12 ? 1 : s1 / (d * x)); sum += c[k];
                double s2 = c2 * s1 - s0; s0 = s1; s1 = s2;
            }
            for (int k = 0; k < TAPS; k++) g_rows[row][k] = (float)(c[k] / sum);
        }
    }
}

static inline void fir(const float *in, const float *c, float *out){
    float32x4x2_t x = vld2q_f32(in);
    float32x4_t h = vld1q_f32(c), l = vmulq_f32(x.val[0], h), r = vmulq_f32(x.val[1], h);
    for (int k = 4; k < TAPS; k += 4){
        x = vld2q_f32(in + 2 * k); h = vld1q_f32(c + k);
        l = vmlaq_f32(l, x.val[0], h); r = vmlaq_f32(r, x.val[1], h);
    }
    float32x2_t lo = vpadd_f32(vget_low_f32(l), vget_high_f32(l)), ro = vpadd_f32(vget_low_f32(r), vget_high_f32(r));
    vst1_f32(out, vpadd_f32(lo, ro));
}

/* ======================= time stretcher ======================= */
static int deck_of(void *obj){
    char *mgr = *(char **)((char *)obj + 96);
    if (!mgr) return -1;
    int d = *(int32_t *)(mgr - 0xc0 + 20);
    return d == 0 || d == 1 ? d : -1;
}
static void apply_rate(Deck *s, void *obj, int now){
    float v = s->v * RATIO[s->shift + KS_MAX].b / RATIO[s->shift + KS_MAX].a;
    ((setrate_fn)FN_SETRATE)(obj, v, now);
    if (now) *(float *)((char *)obj + 84) = v;
}
static void hook_setrate(void *obj, float v, int now){
    int d = deck_of(obj);
    if (d >= 0){
        Deck *s = &g_d[d];
        s->obj = obj; s->v = v;
        if (s->on && *g_on){ apply_rate(s, obj, now); return; }
    }
    ((setrate_fn)FN_SETRATE)(obj, v, now);
}

/* Pull n frames from the stock stretcher. Its worker thread fills a ring in orders of 512 frames.
 * operate() places the next order when the countdown ORDER_LEFT is used up, then sets it to 512
 * instead of adding 512. With stock's 64-frame blocks it always ends on exactly 0. Other sizes end
 * below 0 and that rest was never ordered: the ring ran dry every 0.5 to 6 s and rbp fell back to
 * its crude stretcher for a moment. So count the frames here and set the countdown after each call
 * (the worker also zeroes it once when it restarts). Order k+1 is due 512*(k-1) frames after a
 * restart, as in stock.
 * A restart plays 3584 frames with the crude stretcher and then needs 7 finished orders, in stock
 * the last one is placed about 512 frames before. Shifted up, these pass faster (+6: 8 ms), so
 * place the first 8 orders in the first calls instead. */
#define ORDER_LEFT 0x199794
#define ORDER_NO   0x199788              /* number of the next order, 1 after a restart */
#define FIRST      8
static long pull(Deck *s, void *obj, long pos, float *out, long n){
    volatile int32_t *left = (int32_t *)((char *)obj + ORDER_LEFT), *no = (int32_t *)((char *)obj + ORDER_NO);
    int32_t no0 = *no;
    pos = ((operate_fn)FN_OPERATE)(obj, pos, out, n);
    int32_t placed = *no - 1;
    s->used = no0 <= 1 || placed + 1 < no0 ? n : s->used + n;
    *left = placed < FIRST ? 0 : 512 * (placed - 1) - s->used;
    return pos;
}
static long hook_operate(void *obj, long pos, float *out, long n){
    operate_fn stock = (operate_fn)FN_OPERATE;
    int d = deck_of(obj);
    if (d < 0) return stock(obj, pos, out, n);
    Deck *s = &g_d[d];
    int want = *g_on ? g_steps[d] : 0;
    if (!(want | s->on) || n <= 0 || n > MAXN) return stock(obj, pos, out, n);
    if (!s->on){
        if (s->obj != obj){ s->obj = obj; s->v = *(float *)((char *)obj + 224); }
        memset(s->in, 0, TAPS * 2 * sizeof(float));
        s->have = TAPS; s->k = TAPS / 2 - 1; s->shift = 0; s->on = 1;
    }
    if (want != s->shift){
        s->shift = want; s->r = 0;
        apply_rate(s, obj, 1);
        /* operate() restarts the stretcher at this exact position. Without it the frames already
         * stretched at the old rate leave the audio several ms off the position for good. */
        *((uint8_t *)obj + 0x1a1c20) = 1;
        if (!want){ s->on = 0; return stock(obj, pos, out, n); }
    }
    /* output i reads in[k-TAPS/2+1 .. k+TAPS/2], k = floor(position + i*a/b) */
    int a = RATIO[s->shift + KS_MAX].a, b = RATIO[s->shift + KS_MAX].b;
    int need = s->k + (s->r + (int)(n - 1) * a) / b + TAPS / 2 + 1 - s->have;
    int maxc = *(int32_t *)((char *)obj + 0x1998bc);
    if (maxc < 1 || maxc > MAXN) maxc = 64;
    if (s->have + need > INCAP) need = INCAP - s->have;
    while (need > 0){
        int c = need > maxc ? maxc : need;
        float *dst = s->in + 2 * s->have;
        memset(dst, 0, c * 2 * sizeof(float));
        pos = pull(s, obj, pos, dst, c);
        s->have += c; need -= c;
    }
    const float (*tab)[TAPS] = g_tab[s->shift + KS_MAX];
    int k = s->k, r = s->r, dk = a / b, dr = a % b;
    for (long i = 0; i < n; i++){
        fir(s->in + 2 * (k - (TAPS / 2 - 1)), tab[r], out + 2 * i);
        k += dk; r += dr;
        if (r >= b){ r -= b; k++; }
    }
    int drop = k - (TAPS / 2 - 1);
    if (drop > s->have) drop = s->have;
    if (drop > 0){
        memmove(s->in, s->in + 2 * drop, (s->have - drop) * 2 * sizeof(float));
        s->have -= drop; k -= drop;
    }
    s->k = k; s->r = r;
    return pos;
}

static void set_steps(int d, int v){
    if (g_steps[d] == v) return;
    g_steps[d] = v;
    ((volatile int32_t *)TITLE_DIRTY)[d] = 1;                        /* redraw this deck's key */
}
static long hook_chtrack(void *obj, long a, long b, long c){
    int d = deck_of(obj);
    if (d >= 0) set_steps(d, 0);
    return ((long (*)(void *, long, long, long))FN_CHTRACK)(obj, a, b, c);
}

/* ======================= keys ======================= */
static uint32_t *g_tramp;                /* per function: its first two instructions, then a jump behind them */
enum { TR_FWD = 0, TR_REV = 4, TR_MT = 8, TR_TITLE = 12,
       TR_SORTKEY = 16, TR_INTEND = 20, TR_PREFIX = 24 };
static uint8_t g_held[2][2], g_stock[2][2];
static int search_key(char *pi, const uint8_t *key, int up){
    int (*stock)(void *, const void *) = (int (*)(void *, const void *))(g_tramp + (up ? TR_FWD : TR_REV));
    int d = pi[38] == 2, st = key[11] & 15;
    void *eng = *(void **)(pi + 48);
    if (st == 0){                        /* the press decides; hold and release follow it */
        g_held[d][up] = 1;
        g_stock[d][up] = !*g_on || pi[52] || ((int (*)(int))FN_PCCTRL)(d)
                         || ((int (*)(void *, int))FN_LOOPADJ)(eng, d);
    }
    if (st == 2 || st == 3) g_held[d][up] = 0;
    if (g_stock[d][up]) return stock(pi, key);
    if (st == 0){
        int v = g_steps[d] + (up ? 1 : -1);
        if (g_held[d][!up] && !g_stock[d][!up]) v = 0;
        if (v > KS_MAX) v = KS_MAX;
        if (v < -KS_MAX) v = -KS_MAX;
        if (v && !((int (*)(void *, int))FN_ISMT)(eng, d)) ((void (*)(void *, int, int))FN_SETMT)(eng, d, 1);
        set_steps(d, v);
    }
    return 1;
}
static int hook_fwd(void *pi, const void *key){ return search_key(pi, key, 1); }
static int hook_rev(void *pi, const void *key){ return search_key(pi, key, 0); }
static void hook_setmt(void *eng, int ch, int on){
    if (!(on & 255) && (ch == 0 || ch == 1)) set_steps(ch, 0);
    ((void (*)(void *, int, int))(g_tramp + TR_MT))(eng, ch, on);
}

/* ======================= display ======================= */
/* Shift a key name in place, keeping its notation: "5A", "05A", "10m"/"3d" (Open Key), or note
 * names: Abm B Ebm F# Bbm Db Fm Ab Cm Eb Gm Bb Dm F Am C Em G Bm D F#m A C#m E (1A, 1B, 2A, ...
 * 12B). A name written the other way round (G#m, D#, ... or Gbm, Cb) keeps sharps or flats
 * throughout. `cap` = room in characters. Anything else stays as it is. Returns the new length. */
static int shift_name(uint16_t *s, int cap, int semis){
    static const char fl[] = "C DbD EbE F GbG AbA BbB ", sh[] = "C C#D D#E F F#G G#A A#B ";
    static const int8_t base[7] = { 9, 11, 0, 2, 4, 5, 7 };          /* A..G */
    int n = 0; while (n < cap && s[n]) n++;
    if (!n) return 0;                                                /* no key known */
    if (s[0] >= '0' && s[0] <= '9'){
        int i = 0, num = 0, two = s[0] == '0';
        while (i < n && i < 2 && s[i] >= '0' && s[i] <= '9') num = num * 10 + (s[i++] - '0');
        uint16_t c = i < n ? s[i] : 0;
        if (n != i + 1 || num < 1 || num > 12 || !(c == 'A' || c == 'B' || c == 'a' || c == 'b' || c == 'm' || c == 'd')) return n;
        num = (num - 1 + 7 * (semis + 12)) % 12 + 1;                 /* a semitone up = 7 steps on */
        i = 0;
        if (num > 9 || two) s[i++] = '0' + num / 10;
        s[i++] = '0' + num % 10; s[i++] = c; s[i] = 0;
        return i;
    }
    if (s[0] < 'A' || s[0] > 'G') return n;
    int k = base[s[0] - 'A'], i = 1, acc = 0;
    if (i < n && (s[i] == '#' || s[i] == 0x266f)){ k++; i++; acc = 1; }
    else if (i < n && (s[i] == 'b' || s[i] == 0x266d)){ k--; i++; acc = -1; }
    uint16_t tail[8]; int nt = n - i;
    if (nt > 7 || (nt && s[i] != 'm' && s[i] != 'M' && s[i] != ' ')) return n;
    memcpy(tail, s + i, nt * 2);
    int minor = nt && (tail[0] == 'm' ? nt < 2 || tail[1] != 'a' : tail[0] == ' ' && nt > 2 && tail[1] == 'm' && tail[2] == 'i');
    int all_sharp = acc > 0 && k != 6 && !(k == 1 && minor);         /* not F#, F#m, C#m: usual names */
    int all_flat = acc < 0 && (k == 6 || s[0] == 'C' || s[0] == 'F');   /* Gb, Cb, Fb */
    k = (k + semis + 24) % 12;
    int sharp = all_sharp || (!all_flat && (k == 6 || (k == 1 && minor)));
    const char *nm = (sharp ? sh : fl) + 2 * k;
    i = 0; s[i++] = nm[0];
    if (nm[1] != ' ') s[i++] = nm[1];
    memcpy(s + i, tail, nt * 2); i += nt; s[i] = 0;
    return i;
}
/* The shift in steps behind the key: "7A +2" in green. NS_PALRender_DrawText draws a text glyph in one colour,
 * so the hook lets it draw the key and then draws the same glyph once more with another text,
 * colour and left edge. Glyph: +24 x1 (i16), +28 x2, +40 colour, +52 text, +56 length, +72 font.
 * The colour is (row << 8) of the text colour table at 0x416410; row 8 = 00E300 on black. */
static volatile int32_t g_shown[2];      /* the shift that the key text on the screen contains */
typedef void (*drawtext_fn)(void *, void *, uint32_t, uint32_t);
#define GREEN   0x800
#define DECK_X2 127                      /* right edge of the deck panel's window */
static void hook_drawtext(void *render, char *gl, uint32_t a, uint32_t b){
    drawtext_fn stock = (drawtext_fn)FN_DRAWTEXT;
    stock(render, gl, a, b);
    uint32_t off = *(uint32_t *)(gl + 52) - (KEYTEXT + 34);
    if (off != 0 && off != KEYTEXT_SZ) return;
    int d = off != 0, v = g_shown[d], n = 0;
    const uint16_t *key = *(uint16_t **)(gl + 52);
    while (n < 16 && key[n]) n++;
    if (!v || !n) return;
    int (*width)(int, const uint16_t *, int) = (int (*)(int, const uint16_t *, int))FN_TEXTW;
    int16_t *x1 = (int16_t *)(gl + 24), *x2 = (int16_t *)(gl + 28);
    uint32_t *col = (uint32_t *)(gl + 40), col0 = *col;
    uint8_t *len = (uint8_t *)(gl + 56), len0 = *len;
    int16_t x10 = *x1, x20 = *x2;
    uint16_t t[3] = { v > 0 ? '+' : '-', '0' + (v > 0 ? v : -v), 0 };
    int font = *(int16_t *)(gl + 72), x = x10 + width(font, key, n) + 6, most = DECK_X2 - width(font, t, 2);
    *x1 = x < most ? x : most; *x2 = DECK_X2;
    *col = GREEN; *len = 2; *(uint16_t **)(gl + 52) = t;             /* DS_GR_DrawWString copies the text */
    stock(render, gl, a, b);
    *x1 = x10; *x2 = x20; *col = col0; *len = len0; *(const uint16_t **)(gl + 52) = key;
}
static void hook_title(int d){
    ((void (*)(int))(g_tramp + TR_TITLE))(d);
    if (d != 0 && d != 1) return;
    /* leaving UTILITY runs this too: that is where switching OFF forgets the shift */
    if (!*g_on){ g_steps[0] = g_steps[1] = g_shown[0] = g_shown[1] = 0; return; }
    int v = g_steps[d];
    char *e = (char *)KEYTEXT + KEYTEXT_SZ * d;
    g_shown[d] = v;
    if (v && *(uint16_t *)(e + 8)) *(uint16_t *)(e + 32) = shift_name((uint16_t *)(e + 34), 200, SEMIS[v + KS_MAX]);
}

/* ======================= numeric key sort =============================== */
/* Stock SORT > KEY compares the key name strings ("1A", "10A", "2A"): string order puts 10A
 * before 2A.  The sort list builds sanitized UTF-16 prefixes through ListBuf_GetPreFix and
 * compares those; while the sort is for sort item 12 (KEY), zero-pad Camelot names to two
 * digits ("1A" -> "01A") in that comparator output only, so string order becomes
 * 1A, 1B, 2A, 2B, ... 10A, 10B, 11A, ... 12B.  Display text is untouched. */
static uint32_t hook_sort_set(uint32_t a, int code, int dir){
    g_key_sort = (code == 12);
    return ((uint32_t (*)(uint32_t, int, int))(g_tramp + TR_SORTKEY))(a, code, dir);
}
static uint32_t hook_intend(void *self){
    uint32_t r = ((uint32_t (*)(void *))(g_tramp + TR_INTEND))(self);
    g_key_sort = 0;
    return r;
}
static int hook_prefix(void *self, int idx, int which, uint16_t *out){
    int r = ((int (*)(void *, int, int, void *))(g_tramp + TR_PREFIX))(self, idx, which, out);
    if (!g_key_sort || !g_sort_on || !*g_sort_on || !out || r < 3) return r;
    int i = 0;
    while (i < 16 && out[i] == ' ') i++;
    int num = 0, dig = 0;
    while (out[i] >= '0' && out[i] <= '9' && dig < 2){ num = num * 10 + (out[i] - '0'); i++; dig++; }
    if (dig < 1 || (out[i] >= '0' && out[i] <= '9')) return r;
    uint16_t c = out[i++];
    int b = (c == 'B' || c == 'b') ? 1 : (c == 'A' || c == 'a') ? 0 : -1;
    if (b < 0) return r;
    while (out[i] == ' ') i++;
    if (out[i] != 0 || num < 1 || num > 12) return r;
    out[0] = '0' + num / 10; out[1] = '0' + num % 10;
    out[2] = b ? 'B' : 'A'; out[3] = 0;
    return 4;                                  /* three characters + NUL, like ListBuf_GetPreFix */
}

/* ======================= phase 1 / phase 2 ======================= */
static const struct { uint32_t fn, w0, w1; int tr; void *hook; } DET[] = {
    { FN_SRCHFWD, 0xe92d4070u, 0xe1a04000u, TR_FWD,   (void *)hook_fwd },    /* push; mov r4,r0 */
    { FN_SRCHREV, 0xe92d4070u, 0xe1a04000u, TR_REV,   (void *)hook_rev },
    { FN_SETMT,   0xe92d41f0u, 0xe1a05001u, TR_MT,    (void *)hook_setmt },  /* push; mov r5,r1 */
    { FN_TITLE,   0xe92d47f0u, 0xe1a04000u, TR_TITLE, (void *)hook_title },
    { FN_SORTKEY, 0xe2413002u, 0xe1a01000u, TR_SORTKEY, (void *)hook_sort_set },
    { FN_INTEND,  0xe92d47f0u, 0xe2504000u, TR_INTEND, (void *)hook_intend },
    { FN_PREFIX,  0xe3520000u, 0xe081c101u, TR_PREFIX, (void *)hook_prefix } };
static const struct { uint32_t at, stock; void *hook; } VT[] = {
    { VT_SETRATE, FN_SETRATE, (void *)hook_setrate },
    { VT_OPERATE, FN_OPERATE, (void *)hook_operate },
    { VT_CHTRACK, FN_CHTRACK, (void *)hook_chtrack },
    { VT_DRAWTEXT, FN_DRAWTEXT, (void *)hook_drawtext } };
#define N(a) (sizeof(a) / sizeof((a)[0]))

static int g_ok;
__attribute__((constructor))
static void keyshift_init(void){
    int ok = 1;
    for (unsigned i = 0; i < N(DET); i++){
        volatile uint32_t *f = (volatile uint32_t *)DET[i].fn;
        if (f[0] != DET[i].w0 || f[1] != DET[i].w1) ok = 0;
    }
    for (unsigned i = 0; i < N(VT); i++) if (*(volatile uint32_t *)VT[i].at != VT[i].stock) ok = 0;
    if (!ok){ rtlogf("keyshift: code is not firmware 1.43's, not registering"); return; }
    g_tramp = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (g_tramp == MAP_FAILED){ rtlogf("keyshift: no trampoline page"); return; }
    for (unsigned i = 0; i < N(DET); i++){
        uint32_t *t = g_tramp + DET[i].tr;
        t[0] = DET[i].w0; t[1] = DET[i].w1; t[2] = 0xE51FF004u; t[3] = DET[i].fn + 8;   /* ldr pc,[pc,#-4] */
    }
    __builtin___clear_cache((char *)g_tramp, (char *)(g_tramp + 16));
    mktabs();
    g_ok = 1;
    g_on = rx2mod_register("KEY SHIFT", 0);
    g_sort_on = rx2mod_register("KEY SORT NUMERIC", 1);   /* on by default */
    rx2menu_prepare();
    rx2mm_start_watcher();
}

static int set_words(uint32_t at, int nw, uint32_t w0, uint32_t w1, int prot){
    long pg = sysconf(_SC_PAGESIZE);
    void *base = (void *)(uintptr_t)(at & ~((uint32_t)pg - 1));
    if (mprotect(base, 2 * pg, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) return 1;
    rx2mm_note(at, nw, 0);
    volatile uint32_t *f = (volatile uint32_t *)(uintptr_t)at;
    if (nw > 1) f[1] = w1;
    f[0] = w0;
    __builtin___clear_cache((char *)f, (char *)(f + nw));
    mprotect(base, 2 * pg, prot);
    return 0;
}
__attribute__((visibility("default")))
int keyshift_install(void){
    if (!g_ok){ rawlog("[keyshift] not firmware 1.43\n"); return -1; }
    int bad = 0;
    g_steps[0] = g_steps[1] = 0;
    memset(g_d, 0, sizeof g_d);
    for (unsigned i = 0; i < N(VT); i++)
        bad += set_words(VT[i].at, 1, (uint32_t)(uintptr_t)VT[i].hook, 0, PROT_READ | PROT_EXEC);
    for (unsigned i = 0; i < N(DET); i++)
        bad += set_words(DET[i].fn, 2, 0xE51FF004u, (uint32_t)(uintptr_t)DET[i].hook, PROT_READ | PROT_EXEC);
    if (bad) rawlog("[keyshift] commit FAIL\n");
    if (rx2menu_install() < 0){ rawlog("[keyshift] modmenu commit FAIL\n"); bad++; }
    return bad ? -bad : 0;
}
