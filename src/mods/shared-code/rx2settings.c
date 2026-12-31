/* rx2settings.c — the switches of the mods, remembered in RX2_MODS.txt on the stick.
 *
 * SPDX-License-Identifier: CC-BY-NC-SA-4.0
 *
 * Included by rx2reg.c when RX2MM_SETTINGS is defined (only flac_hook.c: it is the first mod in rbp, so
 * its watcher thread is the one that runs). The file lies in the top folder of the stick that installed
 * the mods, one line per switch: `KEY SHIFT = ON`. It can be edited on a computer.
 *
 * Reading: every mod loads with its switch at stock. When the loader is done (/dev/shm/rx2mods.ready) the
 * watcher reads the file and sets the switches the way UTILITY does. A switch somebody has already turned
 * by then keeps its new value. A line that is missing or not understood leaves its switch at stock.
 * Writing: when a switch has changed since the last look (every 2 s), or if the file or a line is missing.
 * The stick also carries the music, and it is pulled without a warning. So the file is written in place and
 * never shortened, renamed or deleted: it has a fixed size and every line has 64 bytes, so a change only
 * rewrites a few bytes inside sectors the file already owns, and the FAT and the folder keep saying the
 * same. (A new file that takes the old one's name does not do: this kernel writes the folder entry back up to
 * 30 s later, and a stick pulled before that had an entry pointing at freed clusters.) A stick pulled in
 * the middle of a write has the old or the new line for each switch. Only creating the file, or a file somebody
 * made shorter, touches the FAT; then the whole stick is flushed at once.
 * KEEP MODS is a live UTILITY switch only: it is not written to the file and not read from it
 * (changing it back to OFF while the stick is gone can unload the mods without a file to write to).
 * All of it happens in the watcher: a stick that hangs while writing holds up only that thread, and the
 * unload never has to stop it.
 * Nothing is written unless the folder is really the mounted stick (its device differs from its parent's). */

#define RS_FILE   "RX2_MODS.txt"
#define RS_MAX    4096
#define RS_LINE   64
#define RS_HEAD   6                            /* lines above the switches */
#define RS_SIZE   (RS_LINE * 24)               /* 3 sectors, room for all RX2MM_SLOTS switches */
#define RS_SYNCFS 373                          /* ARM syscall syncfs (kernel 2.6.39 and later) */

static int     rs_loaded = 0;                 /* the file of the present stick has been read */
static int32_t rs_last[RX2MM_SLOTS];          /* the switches as the file has them */

static int rs_low(int c){ return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int rs_blank(int c){ return c == ' ' || c == '\t'; }
/* the n characters at `a` == the string `b`, whatever the case and the blanks */
static int rs_eq(const char *a, int n, const char *b){
    for (;;){
        while (n && rs_blank(*a)){ a++; n--; }
        while (rs_blank(*b)) b++;
        if (!n || !*b) return !n && !*b;
        if (rs_low(*a) != rs_low(*b)) return 0;
        a++; n--; b++;
    }
}
static int rs_nopts(int i){ return g_reg->opts[i] ? g_reg->nopts[i] : 2; }
/* KEEP MODS is live only: never in RX2_MODS.txt */
static int rs_file(int i){ return strcmp(g_reg->s[i].name, RX2MM_KEEPNAME) != 0; }
/* text of option k of switch i (into b, 16 bytes) */
static const char *rs_opt(int i, int k, char *b){
    const uint32_t *o = (const uint32_t *)(uintptr_t)g_reg->opts[i];
    if (!o) return k ? "ON" : "OFF";
    const uint16_t *w = (const uint16_t *)(uintptr_t)o[k];
    int j = 0;
    while (w[j] && j < 15){ b[j] = (char)w[j]; j++; }
    b[j] = 0;
    return b;
}
/* Value of switch i in the text: 0.., -1 = no line, -2 = a line with a value nobody knows. */
static int rs_find(const char *t, int len, int i){
    int res = -1, p = 0;
    if (len >= 3 && !memcmp(t, "\xef\xbb\xbf", 3)) p = 3;          /* Windows editors */
    while (p < len){
        int a = p, eq = -1, e;
        while (p < len && t[p] != '\n' && t[p] != '\r') p++;
        e = p++;
        for (int k = a; k < e; k++){
            if (t[k] == '#'){ e = k; break; }
            if (eq < 0 && (t[k] == '=' || t[k] == ':')) eq = k;
        }
        if (eq < 0 || !rs_eq(t + a, eq - a, g_reg->s[i].name)) continue;
        const char *v = t + eq + 1;
        int n = e - eq - 1, no = rs_nopts(i);
        char b[16];
        res = -2;
        for (int k = 0; k < no; k++) if (rs_eq(v, n, rs_opt(i, k, b))) res = k;
        if (res < 0 && rs_eq(v, n, "OFF")) res = 0;
        if (res < 0 && no == 2 && rs_eq(v, n, "ON")) res = 1;
    }
    return res;
}
/* One line of the file: the text, blanks, CR LF. */
static void rs_line(char *b, int l, const char *const *t){
    char *p = b + l * RS_LINE;
    int n = 0;
    memset(p, ' ', RS_LINE - 2);
    for (; *t; t++) for (const char *q = *t; *q && n < RS_LINE - 2; q++) p[n++] = *q;
    p[RS_LINE - 2] = '\r'; p[RS_LINE - 1] = '\n';
}
#define RS_PUT(l, ...) do { const char *t_[] = { __VA_ARGS__, 0 }; rs_line(b, l, t_); } while (0)
/* The file for the present switches, `size` bytes (blank lines at the end; RS_SIZE..RS_MAX). */
static void rs_text(char *b, int cnt, int size){
    memset(b, ' ', size);
    for (int l = 0; l < size / RS_LINE; l++) RS_PUT(l, "");
    RS_PUT(0, "# XDJ-RX2 mods: the switches in UTILITY.");
    RS_PUT(1, "# The player reads this file when you insert the stick and");
    RS_PUT(2, "# updates it when you turn a switch. You can also edit it on a");
    RS_PUT(3, "# computer: change the word after the = sign.");
    RS_PUT(4, "# Delete this file to start with every switch OFF again.");
    RS_PUT(5, "# WHITE MODE = ON keeps UI FPS BOOST at OFF.");
    int l = RS_HEAD;
    for (int i = 0; i < cnt; i++){
        if (!rs_file(i)) continue;
        char o[5][16], val[32], pad[RS_LINE];
        int v = g_reg->s[i].enabled, no = rs_nopts(i), n;
        if (v < 0 || v >= no) v = 0;
        strcpy(val, " = "); strcat(val, rs_opt(i, v, o[0]));
        n = 28 - (int)strlen(g_reg->s[i].name) - (int)strlen(val);
        if (n < 1) n = 1;
        memset(pad, ' ', n); strcpy(pad + n, "# ");
        const char *w[5], *sep[5];
        for (int k = 0; k < 5; k++){ w[k] = k < no ? rs_opt(i, k, o[k]) : ""; sep[k] = k && k < no ? " / " : ""; }
        RS_PUT(l++, g_reg->s[i].name, val, pad, w[0], sep[1], w[1], sep[2], w[2], sep[3], w[3], sep[4], w[4]);
    }
}
/* Folder of the stick, or -1 if `src` is not a mounted stick (any more). Everything goes through this
 * descriptor, so a stick pulled in between can never turn into a write to the player itself. */
static int rs_dir(const char *src){
    uint32_t a[40], b[40];           /* struct stat64: the device is its first 8 bytes (glibc 2.13 exports no fstat) */
    int d = open(src, O_RDONLY | O_DIRECTORY);
    if (d < 0) return -1;
    int u = openat(d, "..", O_RDONLY | O_DIRECTORY);
    int ok = u >= 0 && !syscall(SYS_fstat64, d, a) && !syscall(SYS_fstat64, u, b) && (a[0] != b[0] || a[1] != b[1]);
    if (u >= 0) close(u);
    if (!ok){ close(d); return -1; }
    return d;
}
static void rs_save(int d, int cnt){
    char b[RS_MAX];
    int f = openat(d, RS_FILE, O_RDWR | O_CREAT, 0644), ok = 0;
    if (f >= 0){
        off_t have = lseek(f, 0, SEEK_END);
        int size = have <= RS_SIZE ? RS_SIZE : have < RS_MAX ? (int)have : RS_MAX;
        rs_text(b, cnt, size);
        ok = have >= 0 && lseek(f, 0, SEEK_SET) == 0 && write(f, b, size) == size;
        if (fsync(f)) ok = 0;
        if (close(f)) ok = 0;
        if (have < size) syscall(RS_SYNCFS, d);          /* new or grown: FAT and folder entry right now */
    }
    if (!ok) uw_log("settings: " RS_FILE " could not be written (stick full or write-protected?)");
}
/* One look, every 2 s while the stick `src` is in. */
static void rs_poll(const char *src){
    int cnt = g_reg->n, save = 0, d;
    if (cnt > RX2MM_SLOTS) cnt = RX2MM_SLOTS;
    if (!cnt || access(RX2MM_READY, F_OK)) return;
    if (!rs_loaded){
        char t[RS_MAX];
        if ((d = rs_dir(src)) < 0) return;
        int len = 0, k, f = openat(d, RS_FILE, O_RDONLY), err = f < 0 && errno != ENOENT;
        while (f >= 0 && len < RS_MAX && (k = read(f, t + len, RS_MAX - len)) != 0){
            if (k < 0){ err = 1; break; }
            len += k;
        }
        if (f >= 0) close(f);
        close(d);
        rs_loaded = 1;
        if (err) uw_log("settings: " RS_FILE " could not be read, every switch stays as it is");
        for (int i = 0; i < cnt; i++){
            if (!rs_file(i)) continue;
            Rx2ModSlot *s = &g_reg->s[i];
            int v = err ? -2 : rs_find(t, len, i);
            if (v == -1) save = 1;                          /* no file yet, or a mod it does not know */
            if (v == -2 && !err){
                char m[96] = "settings: value not understood, left as it is: ";
                strncat(m, s->name, 27); uw_log(m);
            }
            if (v >= 0 && s->enabled == g_reg->def[i] && v != s->enabled){
                s->enabled = v;
                __sync_synchronize();
                rx2mm_apply_patches(s);
            }
            rs_last[i] = v >= 0 ? v : s->enabled;
        }
        if (rx2mm_rule()) uw_log("settings: UI FPS BOOST stays OFF while WHITE MODE is ON");     /* and is saved so below */
    }
    for (int i = 0; i < cnt; i++){
        if (!rs_file(i)) continue;
        int32_t v = g_reg->s[i].enabled;
        if (v != rs_last[i]){ rs_last[i] = v; save = 1; }
    }
    if (save && (d = rs_dir(src)) >= 0){ rs_save(d, cnt); close(d); }
}
