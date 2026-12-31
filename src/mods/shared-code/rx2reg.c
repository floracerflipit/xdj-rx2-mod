/* rx2reg.c — the registry every mod in one rbp shares, the patch log, and the unload watcher.
 *
 * SPDX-License-Identifier: CC-BY-NC-SA-4.0
 *
 * #include this file into a hook's translation unit AFTER rtlogf (rx2modmenu.c includes it).
 * RAM only: /dev/shm and rbp's memory, both gone on reboot.
 *
 * Patch log: every code or data word a mod changes in rbp is noted here with its original
 * value (rx2mm_note) right before it is written. Unload writes them all back.
 *
 * Unload: autoexec.sh writes the mount point of the stick that installed the mods to
 * /dev/shm/rx2mods.src. A thread in rbp (one per rbp, started by the first mod's constructor)
 * reads /proc/mounts every 2 s. When that mount is gone (the stick was pulled), it
 *   1. switches every mod OFF (stock paths; the dashboard closes itself, FPS words go stock),
 *   2. forks a child that ptrace-stops every other rbp thread, so no thread runs a half
 *      restored prologue, restores the logged words, and lets the threads go again,
 *   3. resets the switches to their defaults and deletes the install markers, so the next
 *      insert installs again from scratch.
 * The same thread keeps the switches in a file on the stick (rx2settings.c).
 * While it works, /dev/shm/rx2mods.unloading exists (autoexec.sh waits for it to go).
 * FLAC/WAV reader detours (group 1) are restored only once no deck holds a FLAC/WAV reader
 * of ours; until then those keep serving the tracks already loaded. If the mods are installed
 * again before that (FLAC install counter moved), those detours simply stay.
 * UTILITY menu (group 2): its seven literal words stay on our copy of the table, only the copy's
 * count goes back to the 22 stock entries. rbp's UTILITY code indexes the table with the
 * remembered cursor and never checks it against the count (UiBrowse_SetDispUtilityList), so
 * pointing it back at the 22-entry stock table while a cursor sits on a mod row (UTILITY open,
 * being opened, or last left on a mod) makes it call text bytes behind that table as code. Our
 * copy keeps every row valid; the rows stay hidden and do nothing until the next install. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <sched.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/ptrace.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include "rx2log.h"

#define RX2MM_MAGIC   0x364d5852u          /* "RXM6" */
#define RX2MM_SLOTS   16
#define RX2MM_PATH    "/dev/shm/rx2mods.reg"
#define RX2MM_KEEPNAME "KEEP MODS"   /* UTILITY switch OFF/ON, live only (not in RX2_MODS.txt) */
#define RX2MM_PATCHES 2
#define RX2MM_LOG     96                    /* the 14 mods and rx2mark.c use 70 */
#define RX2MM_SRC     "/dev/shm/rx2mods.src"
#define RX2MM_BUSY    "/dev/shm/rx2mods.unloading"
#define RX2MM_READY   "/dev/shm/rx2mods.ready"      /* the loader is done, every switch is registered */
#define RX2MM_UTIL_STOCK 22                /* stock UTILITY rows (rbp v1.43) */

typedef struct {
    char             name[28];
    volatile int32_t enabled;              /* 1 = mod active, 0 = stock behaviour (a switch with more
                                              than two options: 0 = stock, 1.. = the option) */
    /* optional code patch the menu owner writes on a switch (mods that only change
     * instruction words, e.g. ui-fps): addr 0 = unused */
    uint32_t         paddr[RX2MM_PATCHES], pon[RX2MM_PATCHES], poff[RX2MM_PATCHES];
    uint16_t         wname[28];            /* name as the UTILITY list shows it (UTF-16) */
} Rx2ModSlot;                              /* 112 bytes */
typedef struct {
    uint32_t addr;                         /* 0 = free */
    uint16_t nw;                           /* 1 or 2 words */
    uint16_t group;                        /* 0 = any time, 1 = FLAC/WAV reader (needs 0 readers),
                                              2 = UTILITY literals (never restored, see above) */
    uint32_t orig[2];
} Rx2Patch;
typedef struct {
    uint32_t          magic;
    volatile int32_t  menu_pid;            /* rbp pid whose .so drew the menu (0 = none) */
    volatile uint32_t n;
    volatile uint32_t table;               /* {count, entries} block the UTILITY literals point at
                                              (rbp address; kept after an unload, menu_pid = 0) */
    Rx2ModSlot        s[RX2MM_SLOTS];
    volatile int32_t  watch_pid;           /* rbp pid that runs the unload watcher */
    volatile int32_t  readers;             /* FLAC/WAV readers of ours alive in rbp */
    uint8_t           def[RX2MM_SLOTS];    /* each slot's default (restored on unload) */
    Rx2Patch          p[RX2MM_LOG];
    volatile uint32_t installs;            /* FLAC installs this boot (a re-install ends a pending unload) */
    uint32_t          opts[RX2MM_SLOTS];   /* option texts of a slot (const u16 *[], rbp address), 0 = OFF/ON */
    uint8_t           nopts[RX2MM_SLOTS];
    uint32_t          pwords[RX2MM_SLOTS]; /* a switch with options: its patch words per option 1..,
                                              const uint32_t [][RX2MM_PATCHES] in rbp; 0 = pon for all */
} Rx2ModReg;
_Static_assert(sizeof(Rx2ModReg) <= 4096, "the registry is one page");

static Rx2ModReg *g_reg = 0;
static void uw_log(const char *m);

static Rx2ModReg *rx2mm_map(void){
    if (g_reg) return g_reg;
    int fd = open(RX2MM_PATH, O_RDWR | O_CREAT, 0644);
    if (fd < 0) return 0;
    if (ftruncate(fd, 4096) != 0) { close(fd); return 0; }
    void *p = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return 0;
    g_reg = (Rx2ModReg *)p;
    if (g_reg->magic != RX2MM_MAGIC){ memset(g_reg, 0, sizeof *g_reg); g_reg->magic = RX2MM_MAGIC; }
    return g_reg;
}

/* Note the original of `nw` words at `addr` before they are first changed (phase 2: no
 * allocation). A word already noted keeps its first original (a re-install after an unload
 * finds the stock words again anyway). */
static void rx2mm_note(uint32_t addr, int nw, int group){
    Rx2ModReg *r = g_reg;
    if (!r) return;
    int free_i = -1;
    for (int i = 0; i < RX2MM_LOG; i++){
        if (r->p[i].addr == addr) return;
        if (!r->p[i].addr && free_i < 0) free_i = i;
    }
    if (free_i < 0){ uw_log("patch log full: a word will not be restored on unload"); return; }
    Rx2Patch *e = &r->p[free_i];
    e->nw = (uint16_t)nw; e->group = (uint16_t)group;
    e->orig[0] = *(volatile uint32_t *)(uintptr_t)addr;
    e->orig[1] = nw > 1 ? *(volatile uint32_t *)(uintptr_t)(addr + 4) : 0;
    __sync_synchronize();
    e->addr = addr;
}

/* ------------------------------------------------------------------ unload watcher */

/* Write a slot's instruction words for its state: page made writable for the store and put
 * back, one aligned word per patch, then the I-cache is flushed. The task that runs the code may
 * get in between two words: if the first one grows, the second one is written first (ui-fps: the
 * sleep length must never be below the limit it is computed against). */
static void rx2mm_apply_patches(Rx2ModSlot *s){
    long pg = sysconf(_SC_PAGESIZE);
    int v = s->enabled;
    const uint32_t *t = g_reg ? (const uint32_t *)(uintptr_t)g_reg->pwords[s - g_reg->s] : 0;
    int back = s->paddr[0] && (!v ? s->poff[0] : t ? t[(v - 1) * RX2MM_PATCHES] : s->pon[0])
                              > *(volatile uint32_t *)(uintptr_t)s->paddr[0];
    for (int i = 0; i < RX2MM_PATCHES; i++){
        int k = back ? RX2MM_PATCHES - 1 - i : i;
        uint32_t a = s->paddr[k];
        if (!a) continue;
        uintptr_t base = a & ~((uintptr_t)pg - 1);
        if (mprotect((void *)base, pg, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) continue;
        *(volatile uint32_t *)(uintptr_t)a = !v ? s->poff[k] : t ? t[(v - 1) * RX2MM_PATCHES + k] : s->pon[k];
        __builtin___clear_cache((char *)(uintptr_t)a, (char *)(uintptr_t)a + 4);
        mprotect((void *)base, pg, PROT_READ | PROT_EXEC);
    }
}

/* WHITE MODE runs at the stock 20 fps only: with more pictures per second it can fill CPU core 1. The screen
 * has priority over the database there, so lists stay at "Wait" and tracks at "Now Loading" (seen on a
 * real RX2). While WHITE MODE is ON, UI FPS BOOST is OFF and its row is grey (rx2modmenu.c). */
static int rx2mm_slot(const char *name){
    for (uint32_t i = 0; g_reg && i < g_reg->n && i < RX2MM_SLOTS; i++)
        if (!strcmp(g_reg->s[i].name, name)) return (int)i;
    return -1;
}
static int rx2mm_locked(int i){                  /* is switch i held at stock by another one? */
    int w = rx2mm_slot("WHITE MODE");
    return i >= 0 && w >= 0 && g_reg->s[w].enabled && i == rx2mm_slot("UI FPS BOOST");
}
static int rx2mm_rule(void){                     /* 1 = UI FPS BOOST had to go OFF */
    int f = rx2mm_slot("UI FPS BOOST");
    if (!rx2mm_locked(f) || !g_reg->s[f].enabled) return 0;
    g_reg->s[f].enabled = 0;
    rx2mm_apply_patches(&g_reg->s[f]);
    return 1;
}

static void uw_log(const char *m){
    if (rx2_logs())
    rx2_logline(m);
}

/* Is `src` (a mount point) still in /proc/mounts? */
static int uw_mounted(const char *src){
    static char buf[8192];
    int fd = open("/proc/mounts", O_RDONLY);
    if (fd < 0) return 1;
    int n = 0, k;
    while (n < (int)sizeof buf - 1 && (k = read(fd, buf + n, sizeof buf - 1 - n)) > 0) n += k;
    close(fd);
    buf[n] = 0;
    char pat[80];
    size_t l = strlen(src);
    if (l > sizeof pat - 3) return 1;
    pat[0] = ' '; memcpy(pat + 1, src, l); pat[l + 1] = ' '; pat[l + 2] = 0;
    return strstr(buf, pat) != 0;
}

#ifdef RX2MM_SETTINGS
/* True while the UTILITY switch KEEP MODS is ON (absent = OFF). */
static int uw_keep_mods(void){
    for (uint32_t i = 0; g_reg && i < g_reg->n && i < RX2MM_SLOTS; i++)
        if (!strcmp(g_reg->s[i].name, RX2MM_KEEPNAME))
            return g_reg->s[i].enabled != 0;
    return 0;
}
#endif

/* Restore the logged words of `group` while every other rbp thread is stopped. A helper process
 * that SHARES rbp's memory (clone CLONE_VM: a fork would have to commit rbp's ~800 MB and fails)
 * ptrace-stops every rbp thread except the watcher (which only waits for it), writes the words
 * back, and lets the threads go. Raw syscalls only in the helper (no malloc, no stdio). */
static struct { pid_t pid, watcher; int group, restored, stopped; } uw;
static char uw_stack[16384] __attribute__((aligned(16)));
static pid_t uw_tids[256];
static char uw_db[4096];
static int uw_child(void *arg){
    (void)arg;
    int n = 0;
    char dir[32] = "/proc/";
    { char t[12]; int i = 0, v = uw.pid; do { t[i++] = '0' + v % 10; v /= 10; } while (v);
      int j = 6; while (i) dir[j++] = t[--i]; memcpy(dir + j, "/task", 6); }
    int dfd = open(dir, O_RDONLY | O_DIRECTORY);
    int nb;
    while (dfd >= 0 && (nb = syscall(SYS_getdents64, dfd, uw_db, sizeof uw_db)) > 0){
        for (int o = 0; o < nb && n < 256;){
            unsigned short reclen = *(unsigned short *)(uw_db + o + 16);
            const char *nm = uw_db + o + 19;
            o += reclen;
            if (*nm < '0' || *nm > '9') continue;
            pid_t t = 0; for (const char *q = nm; *q; q++) t = t * 10 + (*q - '0');
            if (t == uw.watcher) continue;
            if (ptrace(PTRACE_ATTACH, t, 0, 0) < 0) continue;
            uw_tids[n++] = t;
        }
    }
    if (dfd >= 0) close(dfd);
    /* Wait only once every thread has its stop signal: the audio thread (top real-time priority) can
     * keep CPU 2 to itself, and a thread below it there never gets to stop while audio still runs. */
    for (int i = 0; i < n; i++){ int st; waitpid(uw_tids[i], &st, __WALL); }
    uw.stopped = n;
    long pg = sysconf(_SC_PAGESIZE);
    for (int i = 0; i < RX2MM_LOG; i++){
        Rx2Patch *e = &g_reg->p[i];
        if (!e->addr || e->group != uw.group) continue;
        uintptr_t base = e->addr & ~((uintptr_t)pg - 1);
        if (mprotect((void *)base, pg * 2, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) continue;
        volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)e->addr;
        w[0] = e->orig[0];
        if (e->nw > 1) w[1] = e->orig[1];
        __builtin___clear_cache((char *)w, (char *)w + 4 * e->nw);
        mprotect((void *)base, pg * 2, PROT_READ | PROT_EXEC);
        e->addr = 0;
        uw.restored++;
    }
    for (int i = 0; i < n; i++) ptrace(PTRACE_DETACH, uw_tids[i], 0, 0);
    return 0;
}
static int uw_restore(int group){
    uw.pid = getpid();
    uw.watcher = (pid_t)syscall(SYS_gettid);
    uw.group = group; uw.restored = 0; uw.stopped = -1;
    pid_t c = clone(uw_child, uw_stack + sizeof uw_stack, CLONE_VM | SIGCHLD, 0);
    if (c < 0) return -1;
    int st;
    while (waitpid(c, &st, 0) < 0 && errno == EINTR) {}
    return (WIFEXITED(st) && uw.stopped > 0) ? uw.restored : -1;
}

static void uw_unload(const char *src){
    int bf = open(RX2MM_BUSY, O_WRONLY | O_CREAT, 0644);
    if (bf >= 0) close(bf);
    unlink(RX2MM_SRC);
    uint32_t inst0 = g_reg->installs;
    char m[160];
    strcpy(m, "unload: stick gone ("); strncat(m, src, 80); strcat(m, "), every mod back to stock");
    uw_log(m);
    /* 1. switches OFF: stock paths, the dashboard closes, the FPS words go stock. The menu
     *    goes inactive (its rows ignore presses) and hides its rows: one aligned word, safe
     *    with the UI running. */
    g_reg->menu_pid = 0;
    __sync_synchronize();
    if (g_reg->table) *(volatile uint32_t *)(uintptr_t)g_reg->table = RX2MM_UTIL_STOCK;
    for (uint32_t i = 0; i < g_reg->n && i < RX2MM_SLOTS; i++){
        g_reg->s[i].enabled = 0;
        rx2mm_apply_patches(&g_reg->s[i]);
    }
    /* rbp's UI task fetches the title data again (Ui_PlayTitleDataUpdate), so texts a mod changed
     * (key-shift: the key) go stock while the hooks are still in */
    if (*(volatile uint32_t *)0x004e8344u == RX2MM_UTIL_STOCK) *(volatile uint32_t *)0x01e66d54u = 1;
    /* WHITE MODE: the stock colours come with the next picture, so have some drawn: the whole of layer 0
     * counts as changed. Several times, as rbp may be clearing that mark just now. */
    for (int i = 0; i < 4; i++){
        volatile int32_t *r = (volatile int32_t *)0x0171bb5cu;
        r[0] = 0; r[1] = 0; r[2] = 800; r[3] = 480;
        usleep(200000);
    }
    /* 2. code back to stock (the FLAC/WAV reader detours wait for their last reader) */
    int n0 = uw_restore(0);
    if (n0 < 0){                 /* nothing changed: the mods stay switched OFF, try again soon */
        uw_log("unload: could not stop rbp's threads, retrying");
        sleep(3);
        n0 = uw_restore(0);
    }
    if (n0 < 0){                 /* still not: leave every mod switched OFF (= stock behaviour) */
        uw_log("unload: FAILED, the mods stay loaded but switched OFF until the next power cycle");
        unlink(RX2MM_BUSY);
        return;
    }
    /* 3. fresh state for the next insert */
    for (uint32_t i = 0; i < g_reg->n && i < RX2MM_SLOTS; i++) g_reg->s[i].enabled = g_reg->def[i];
    unlink("/dev/shm/flac-fx-combo.flac.installed");
    unlink("/dev/shm/flac-fx-combo.fx.installed");
    unlink("/dev/shm/flac-fx-combo.dev.installed");
    unlink("/dev/shm/flac-fx-combo.tempo.installed");
    unlink("/dev/shm/flac-fx-combo.key.installed");
    unlink("/dev/shm/flac-fx-combo.artist.installed");
    unlink("/dev/shm/flac-fx-combo.rec.installed");
    unlink("/dev/shm/flac-fx-combo.wave.installed");
    unlink("/dev/shm/flac-fx-combo.gate.installed");
    unlink("/dev/shm/flac-fx-combo.jump.installed");
    unlink("/dev/shm/flac-fx-combo.aux.installed");
    unlink("/dev/shm/flac-fx-combo.crush.installed");
    unlink("/dev/shm/flac-fx-combo.white.installed");
    unlink("/dev/shm/ui-fps.menu.installed");
    unlink(RX2MM_BUSY);
    char t[96] = "unload: done, words restored: ";
    { int k = strlen(t), v = n0; char d[12]; int i = 0; do { d[i++] = '0' + v % 10; v /= 10; } while (v); while (i) t[k++] = d[--i]; t[k] = 0; }
    uw_log(t);
    if (g_reg->readers > 0) uw_log("unload: a deck still plays a FLAC/WAV track of ours, its reader hooks stay until it is unloaded");
    while (g_reg->readers > 0 && g_reg->installs == inst0) sleep(2);
    if (g_reg->installs == inst0 && uw_restore(1) >= 0) uw_log("unload: FLAC/WAV reader hooks restored");
}

#ifdef RX2MM_SETTINGS
#include "rx2settings.c"
#include "rx2diag.c"
#endif

#ifdef RX2MM_SETTINGS
/* Keep the log flag equal to the MOD LOGS switch (no such switch yet: leave it alone). */
static void uw_logflag(int *final){
    for (uint32_t i = 0; g_reg && i < g_reg->n && i < RX2MM_SLOTS; i++){
        if (strcmp(g_reg->s[i].name, RX2_LOGNAME)) continue;
        if (!g_reg->s[i].enabled == !rx2_logs()) return;
        if (g_reg->s[i].enabled){
            char src[80];                       /* the flag names the stick the log goes to */
            int fd = open(RX2MM_SRC, O_RDONLY), n = fd < 0 ? 0 : read(fd, src, sizeof src);
            if (fd >= 0) close(fd);
            if (n <= 0 || (fd = open(RX2_LOGFLAG, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return;
            (void)!write(fd, src, n);
            close(fd);
            if ((fd = open(RX2_RAMLOG, O_WRONLY | O_TRUNC)) >= 0) close(fd);     /* a session of its own */
            uw_log("logs: switched on in UTILITY (from the next insert on the log also has the loading)");
        } else { uw_log("logs: switched off"); *final = 1; }
        return;
    }
}
#endif

static void *uw_thread(void *arg){
    (void)arg;
    char src[72];
#ifdef RX2MM_SETTINGS
    int kept = 0;
#endif
    for (;;){
#ifdef RX2MM_SETTINGS
        dg_wait();
        int off = 0;
        if (rs_loaded) uw_logflag(&off);    /* before that the switch does not have the stick's value yet */
        dg_tick();
        if (off) unlink(RX2_LOGFLAG);       /* the last line is on the stick */
#else
        sleep(2);
#endif
        int fd = open(RX2MM_SRC, O_RDONLY);
        if (fd < 0) continue;
        int n = read(fd, src, sizeof src - 1);
        close(fd);
        if (n <= 0) continue;
        src[n] = 0;
        while (n && (src[n - 1] == '\n' || src[n - 1] == ' ')) src[--n] = 0;
        if (!n) continue;
#ifdef RX2MM_SETTINGS
        /* Pulled with KEEP MODS on: whatever is at that mount point from now on
         * may be another stick, so never read or write its RX2_MODS.txt. */
        if (!kept && uw_mounted(src)){ rs_poll(src); continue; }
        if (uw_keep_mods()){ kept = 1; continue; }
        kept = 0;                 /* switched off: unload now, whatever stick is in */
#else
        if (uw_mounted(src)) continue;
#endif
        unlink(RX2MM_READY);
#ifdef RX2MM_SETTINGS
        dg_reset();
#endif
        uw_unload(src);
#ifdef RX2MM_SETTINGS
        rs_loaded = 0;
#endif
    }
    return 0;
}

/* Phase 1 (constructor): the first mod in this rbp starts the watcher. */
static void rx2mm_start_watcher(void){
    Rx2ModReg *r = rx2mm_map();
    int32_t me = (int32_t)getpid(), old = r ? r->watch_pid : 0;
    if (!r || old == me || !__sync_bool_compare_and_swap(&r->watch_pid, old, me))
        return;                               /* already watching in this rbp */
    pthread_t t;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&a, 64 * 1024);
    if (pthread_create(&t, &a, uw_thread, 0) != 0) r->watch_pid = 0;
    pthread_attr_destroy(&a);
}
