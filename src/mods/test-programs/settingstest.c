/* settingstest.c — checks ../shared-code/rx2settings.c (RX2_MODS.txt) without a player. Run: settingstest.sh
 * SPDX-License-Identifier: CC-BY-NC-SA-4.0 */
#define _GNU_SOURCE
#include <stdio.h>
#define RX2MM_SETTINGS
#include "../shared-code/rx2reg.c"

static Rx2ModReg R;
static int bad, checks;
#define CK(c) do { checks++; if (!(c)){ bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static const uint16_t u2[] = {'U','S','B','2',0}, u1[] = {'U','S','B','1',0}, u12[] = {'U','S','B','1','+','2',0},
    j1[] = {'1','-','8',0}, j4[] = {'4','-','3','2',0}, of[] = {'O','F','F',0}, f3[] = {'3','0',0}, f4[] = {'4','0',0},
    f5[] = {'5','0',0}, f6[] = {'6','0',0};
static const uint16_t *oR[] = {u2,u1,u12}, *oJ[] = {j1,j4}, *oF[] = {of,f3,f4,f5,f6};
static const char *N[] = {"BEAT FX BASS DRY","DEV DASHBOARD","TEMPO BPM SNAP","KEY SHIFT","ARTIST IN TITLE","MASTER REC",
                          "GATE CUE","BEAT JUMP","AUX EQ","BITCRUSH","WHITE MODE","UI FPS BOOST","MOD LOGS"};
enum { BASS, DEV, TEMPO, KEY, ART, REC, GATE, JUMP, AUX, CRUSH, WHITE, FPS, LOGS, CNT };
static uint32_t page[2048] __attribute__((aligned(8192)));   /* holds a code word one switch patches (its page ends up read-only) */
#define word page[0]
static void fresh(void){                            /* as after an insert: every switch at stock */
    memset(&R, 0, sizeof R); g_reg = &R; R.n = CNT; rs_loaded = 0; mprotect(page, sizeof page, PROT_READ | PROT_WRITE); word = 0x111;
    for (int i = 0; i < CNT; i++) strcpy(R.s[i].name, N[i]);
    R.opts[REC] = (uint32_t)oR; R.nopts[REC] = 3; R.opts[JUMP] = (uint32_t)oJ; R.nopts[JUMP] = 2;
    R.opts[FPS] = (uint32_t)oF; R.nopts[FPS] = 5;
    R.s[FPS].paddr[0] = (uint32_t)&word; R.s[FPS].pon[0] = 0x222; R.s[FPS].poff[0] = 0x111;
}
static char buf[8192];
static int rd(const char *p){ int f = open(p, O_RDONLY); if (f < 0) return -1; int n = read(f, buf, 8191); close(f); buf[n] = 0; return n; }
static void wr(const char *p, const char *t, int n){ int f = open(p, O_WRONLY|O_CREAT|O_TRUNC, 0644); (void)!write(f, t, n); close(f); }
#define T "/stick/RX2_MODS.txt"
static int sum(void){ int s = 0; for (int i = 0; i < CNT; i++) s += R.s[i].enabled; return s; }
static void put(const char *t){ wr(T, t, strlen(t)); fresh(); rs_poll("/stick"); }

int main(void){
    struct stat a, b;
    unlink(RX2MM_READY); fresh();
    rs_poll("/stick"); CK(rd(T) < 0);                             /* loader not done: nothing happens */
    wr(RX2MM_READY, "", 0);
    rs_poll("/stick"); CK(rd(T) > 0); CK(sum() == 0);             /* no file: written, everything stays stock */
    puts(buf);
    CK(strstr(buf, "MASTER REC = USB2") && strstr(buf, "BEAT JUMP = 1-8") && strstr(buf, "# OFF / 30 / 40 / 50 / 60"));
    CK(strlen(buf) == RS_SIZE); for (int l = 0; l < 24; l++) CK(!memcmp(buf + l * 64 + 62, "\r\n", 2));
    stat(T, &a); usleep(20000); rs_poll("/stick"); stat(T, &b);   /* nothing changed: not written again */
    CK(a.st_ino == b.st_ino && a.st_mtim.tv_nsec == b.st_mtim.tv_nsec);
    /* every value of every switch: turn it, save, insert again */
    for (int i = 0; i < CNT; i++) for (int v = 0; v < rs_nopts(i); v++){
        R.s[i].enabled = v; rs_poll("/stick");
        fresh(); rs_poll("/stick"); CK(R.s[i].enabled == v); if (i == FPS) CK(word == (v ? 0x222 : 0x111));
        CK(sum() == v); if (v == rs_nopts(i) - 1){ R.s[i].enabled = 0; rs_poll("/stick"); }
    }
    /* edited by hand */
    put("key shift=on\nMaster Rec : usb1 + 2\n  UI FPS BOOST=40 # nice\nBEAT JUMP = 4-32");
    CK(R.s[KEY].enabled == 1 && R.s[REC].enabled == 2 && R.s[FPS].enabled == 2 && R.s[JUMP].enabled == 1 && sum() == 6);
    rd(T); CK(strstr(buf, "KEY SHIFT = ON") && strstr(buf, "GATE CUE = OFF"));       /* missing lines added */
    put("\xef\xbb\xbfKEY SHIFT = ON\r\nBEAT JUMP = on\r\nMASTER REC = off\r\n"); CK(R.s[KEY].enabled && R.s[JUMP].enabled && sum() == 2);
    put("KEY SHIFT = ON\rGATE CUE = ON\r"); CK(R.s[KEY].enabled && R.s[GATE].enabled);            /* old Mac line ends */
    put("#KEY SHIFT = ON\nKEY SHIFTS = ON\nKEY = ON\nSHIFT\n= ON\n===\n"); CK(sum() == 0);
    put("AUX EQ = ON\nAUX EQ = OFF\n"); CK(sum() == 0);                                             /* the last one counts */
    /* a value nobody knows: that switch stays at stock and the file is left alone */
    fresh(); { int n = RS_SIZE; rs_text(buf, CNT, n); buf[n] = 0; char *p = strstr(buf, "UI FPS BOOST = OFF"); memcpy(p + 15, "99 ", 3); wr(T, buf, n); }
    rs_poll("/stick"); CK(sum() == 0); rd(T); CK(strstr(buf, "UI FPS BOOST = 99") != 0);
    R.s[KEY].enabled = 1; rs_poll("/stick"); rd(T); CK(strstr(buf, "KEY SHIFT = ON") && strstr(buf, "UI FPS BOOST = OFF"));
    /* turned in UTILITY before the file was read: the turn wins and is saved */
    put("KEY SHIFT = OFF\n"); fresh(); R.s[KEY].enabled = 1; rs_poll("/stick"); CK(R.s[KEY].enabled == 1); rd(T); CK(strstr(buf, "KEY SHIFT = ON") != 0);
    /* WHITE MODE holds UI FPS BOOST at OFF: the code word is stock again and the file says so */
    put("WHITE MODE = ON\nUI FPS BOOST = 50\n"); CK(R.s[WHITE].enabled == 1 && R.s[FPS].enabled == 0 && word == 0x111 && sum() == 1);
    CK(rx2mm_locked(FPS) && !rx2mm_locked(WHITE) && !rx2mm_locked(KEY) && !rx2mm_locked(-1));
    rd(T); CK(strstr(buf, "WHITE MODE = ON") && strstr(buf, "UI FPS BOOST = OFF"));
    fresh(); rs_poll("/stick"); CK(R.s[WHITE].enabled == 1 && R.s[FPS].enabled == 0);
    put("UI FPS BOOST = 50\nWHITE MODE = ON\n"); CK(R.s[WHITE].enabled == 1 && R.s[FPS].enabled == 0 && word == 0x111);
    put("WHITE MODE = OFF\nUI FPS BOOST = 50\n"); CK(R.s[FPS].enabled == 3 && word == 0x222 && !rx2mm_locked(FPS) && !rx2mm_rule());
    R.s[WHITE].enabled = 1; CK(rx2mm_rule() == 1 && R.s[FPS].enabled == 0 && word == 0x111 && !rx2mm_rule());          /* turned in UTILITY */
    rs_poll("/stick"); rd(T); CK(strstr(buf, "WHITE MODE = ON") && strstr(buf, "UI FPS BOOST = OFF"));
    fresh(); R.n = FPS; R.s[WHITE].enabled = 1; CK(!rx2mm_locked(FPS) && !rx2mm_rule());                                 /* no such switch */
    /* junk */
    unsigned seed = 1; for (int k = 0; k < 20000; k++){ int n = (seed = seed * 1103515245u + 12345u) >> 16 & 4095;
        for (int j = 0; j < n; j++){ seed = seed * 1103515245u + 12345u; buf[j] = "KEY SHIFT=ON#\n\r :\xff\0USB1+2-8430"[(seed >> 16) % 33]; }
        fresh(); for (int i = 0; i < CNT; i++){ int v = rs_find(buf, n, i); if (v < -2 || v >= rs_nopts(i)) bad++; } }
    memset(buf, 'A', 8000); wr(T, buf, 8000); fresh(); rs_poll("/stick"); CK(sum() == 0);          /* much too long */
    /* never written: a folder that is not a mounted stick, a full stick */
    mkdir("/nostick", 0755); fresh(); R.s[KEY].enabled = 1; rs_poll("/nostick"); CK(rd("/nostick/RX2_MODS.txt") < 0 && !rs_loaded);
    fresh(); rs_poll("/gone"); CK(!rs_loaded);
    put("KEY SHIFT = ON\n"); { int n = rd(T); char keep[4096]; memcpy(keep, buf, n + 1);
        int f = open("/stick/fill", O_WRONLY|O_CREAT, 0644); memset(buf, 1, 4096); while (write(f, buf, 4096) > 0) {} close(f);
        R.s[GATE].enabled = 1; rs_poll("/stick"); rd(T); CK(strcmp(buf, keep) && strstr(buf, "GATE CUE = ON"));   /* in place: works on a full stick */
        fresh(); rs_poll("/stick"); CK(R.s[GATE].enabled && R.s[KEY].enabled);
        unlink(T); fresh(); rs_poll("/stick"); CK(sum() == 0); R.s[AUX].enabled = 1; rs_poll("/stick"); CK(R.s[AUX].enabled == 1);  /* no room at all */
        unlink("/stick/fill"); }
    /* in place: same file, same size, only the bytes of the value differ */
    unlink(T); fresh(); rs_poll("/stick"); stat(T, &a); { char o[4096]; int n = rd(T), diff = 0; memcpy(o, buf, n);
        R.s[REC].enabled = 2; rs_poll("/stick"); stat(T, &b); CK(rd(T) == n && a.st_ino == b.st_ino);
        for (int i = 0; i < n; i++) if (o[i] != buf[i]){ diff++; CK(i / 64 == RS_HEAD + REC); } CK(diff > 0 && diff < 8); }
    /* pulled in the middle of a write: any mix of old and new sectors is a file with old or new values */
    { char o[4096], w[4096], x[4096]; fresh(); rs_text(o, CNT, RS_SIZE); for (int i = 0; i < CNT; i++) R.s[i].enabled = rs_nopts(i) - 1;
      rs_text(w, CNT, RS_SIZE); for (int m = 0; m < 8; m++){ for (int k = 0; k < 3; k++) memcpy(x + k * 512, (m >> k & 1 ? w : o) + k * 512, 512);
        for (int i = 0; i < CNT; i++){ int v = rs_find(x, RS_SIZE, i); CK(v == 0 || v == rs_nopts(i) - 1); } } }
    /* a longer file by hand keeps its length, stale lines behind the switches are gone */
    { memset(buf, '\n', 3000); memcpy(buf + 2900, "KEY SHIFT = ON\n", 15); wr(T, buf, 3000); fresh(); rs_poll("/stick"); CK(R.s[KEY].enabled);
      R.s[KEY].enabled = 0; rs_poll("/stick"); stat(T, &b); CK(b.st_size == 3000); fresh(); rs_poll("/stick"); CK(sum() == 0); }
    /* MOD LOGS: autoexec.sh finds the switch in the file before rbp does, both must read it alike */
    static const char *L[] = {"MOD LOGS = ON\n","mod logs=on","MOD LOGS = OFF\n","MOD LOGS : ON # yes\r\n","KEY SHIFT = ON\rMOD LOGS = ON\r",
        "#MOD LOGS = ON\n","MOD LOGS = ON\nMOD LOGS = OFF\n","MOD LOGS = OFF\nMOD LOGS = ON\n","\xef\xbb\xbfMOD LOGS = ON\r\n","MOD LOGS = ONE\n",
        "  MOD LOGS =ON  \n","MOD LOGS\n","KEY SHIFT = ON\n","","MOD LOGS = \n"};
    int on = 0;
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++){
        wr(T, L[i], strlen(L[i])); int sh = system("USB=/stick sh /tmp/logs_on.sh") == 0;
        fresh(); rs_poll("/stick"); if (sh != R.s[LOGS].enabled) printf("case %u\n", i); CK(sh == R.s[LOGS].enabled); on += sh;
        if (i != 9 && i != 14){ rd(T); CK((system("USB=/stick sh /tmp/logs_on.sh") == 0) == sh); }
    }
    CK(on == 7);
    unlink(T); CK(system("USB=/stick sh /tmp/logs_on.sh") != 0);
    /* the flag follows the switch, and without it nothing is logged */
#define RT RX2_RAMLOG
    int off = 0; wr(RX2MM_SRC, "/stick\n", 7); unlink(RT); unlink(RX2_LOGFLAG); fresh(); uw_log("x"); uw_logflag(&off); CK(access(RT, F_OK) && !rx2_logs());
    R.s[LOGS].enabled = 1; uw_logflag(&off); CK(rx2_logs()); uw_log("hello"); CK(rd(RT) > 0 && strstr(buf, "hello"));
    R.s[LOGS].enabled = 0; uw_logflag(&off); CK(off == 1); unlink(RX2_LOGFLAG); { int n = rd(RT); uw_log("late"); CK(rd(RT) == n); }
    wr(RX2_LOGFLAG, "", 0); R.n = LOGS; uw_logflag(&off); CK(rx2_logs()); unlink(RX2_LOGFLAG);       /* no such switch yet: left alone */
    /* KEEP MODS is live only: never written to the file, a line in it is ignored */
    {
        fresh(); strcpy(R.s[CNT].name, RX2MM_KEEPNAME); R.n = CNT + 1;
        R.s[CNT].enabled = 0; rs_poll("/stick"); rd(T); CK(strstr(buf, RX2MM_KEEPNAME) == 0 && strstr(buf, "MOD LOGS = OFF"));
        R.s[CNT].enabled = 1; rs_poll("/stick"); rd(T); CK(R.s[CNT].enabled == 1 && strstr(buf, RX2MM_KEEPNAME) == 0);
        wr(T, RX2MM_KEEPNAME " = ON\n", strlen(RX2MM_KEEPNAME " = ON\n")); fresh(); strcpy(R.s[CNT].name, RX2MM_KEEPNAME);
        R.n = CNT + 1; rs_poll("/stick"); CK(R.s[CNT].enabled == 0);
        CK(!uw_keep_mods()); R.s[CNT].enabled = 1; CK(uw_keep_mods());
    }
    printf("%d checks, %d failed\n", checks, bad);
    return bad != 0;
}
