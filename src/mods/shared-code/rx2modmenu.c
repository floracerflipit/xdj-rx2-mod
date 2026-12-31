/* rx2modmenu.c — one UTILITY entry per mod, each switched ON/OFF at runtime (rbp v1.43).
 *
 * SPDX-License-Identifier: CC-BY-NC-SA-4.0
 *
 * #include this file into a hook's translation unit AFTER rtlogf. RAM only: the state lives in
 * /dev/shm and in rbp's heap, both gone on reboot. The registry itself is in rx2reg.c.
 *
 * Registry: every mod maps the same page, /dev/shm/rx2mods.reg, and claims a slot by name
 * (rx2mod_register). The slot's `enabled` word is the mod's switch; the hook reads it on each
 * call. Several hook .so's live in one rbp; the first that installs the menu becomes its owner
 * (menu_pid == rbp's pid) and shows an entry for every registered slot, its own and the others'
 * (also for mods registered after it: the table pointer is kept in the registry).
 *
 * The RX2's UTILITY screen (Ui_Utility.c in rbp) is driven by a C table:
 *   0x4e8344  u32 count (22)
 *   0x4e8348  stUtilityObjects[count], 0x38 bytes each:
 *     +0x00 const u16 *name        +0x04 const u16 **options   +0x08 u16 n_options
 *     +0x0c int value (committed)  +0x10 int edit (-1 = none)  +0x14 int 1
 *     +0x18 InitItem  +0x1c SetLine(e, lines)  +0x20 StartEdit  +0x24 SelMenu(e, i)
 *     +0x28 IsModified  +0x2c EnterMenu(e)  +0x30 IsGrey  +0x34 Reset
 * UiBrowse_{Init,StartEdit,Change,FinishEdit,ResetEdit,SetDispUtilityList} reach it only through
 * literal-pool words holding 0x4e8344 (and one 0x4e8348). The owner copies count + the 22 stock
 * entries into a bigger block, appends one entry per mod, and points those 7 words at the copy.
 * Stock entries keep their own functions; ours reuse the generic Util_StartEdit/SelMenu/
 * IsModified/Reset and bring their own SetLine/StartEdit/EnterMenu/IsGrey, which read and write the
 * registry instead of a player setting. A grey row cannot be opened (stock: MIXER MODE).
 * After an unload (rx2reg.c) the literals keep pointing at the copy with its count back at 22;
 * a later install reuses that copy (same .so) or accepts it in place of the stock table. */

#include "../shared-code/rx2reg.c"

/* ---- rbp v1.43 ---- */
#define MM_UTIL_COUNT      0x004e8344u
#define MM_UTIL_STOCK      RX2MM_UTIL_STOCK
#define MM_ENTRY           0x38
#define MM_FN_INITDUMMY    0x0010ee2cu
#define MM_FN_STARTEDIT    0x0010ee30u
#define MM_FN_SELMENU      0x0010ee58u
#define MM_FN_ISMODIFIED   0x0010ee88u
#define MM_FN_LINE         0x000f6c10u     /* getUiBrowseListLinePointer(list 0/1, row on the screen 1..8) */
#define MM_FN_INITIAL      0x000f6e94u     /* getInitialNo(list): entry shown in the first row */
#define MM_FN_RESET        0x0010eeccu
/* literal-pool words that hold &count (0x4e8344) ... and the one that holds &entries[0] */
static const uint32_t mm_lit_count[] = { 0x0011058c, 0x0011077c, 0x001108c8, 0x00110a94,
                                         0x00110b24, 0x00111284 };
#define MM_LIT_ENTRIES     0x0011127cu

typedef struct { uint16_t len; uint16_t text[256]; } MmLine;   /* at +0x20 of a line buffer */

static const uint16_t mm_txt_off[] = { 'O','F','F',0 }, mm_txt_on[] = { 'O','N',0 };
static const uint16_t *mm_options[2] = { mm_txt_off, mm_txt_on };  /* value 0 = OFF, 1 = ON */
static uint32_t *g_mm_block = 0;            /* {count, entries[22 + RX2MM_SLOTS]} */
#define MM_BLOCK_BYTES (4 + (MM_UTIL_STOCK + RX2MM_SLOTS) * MM_ENTRY)

static int mm_slot_of(const char *e){
    if (!g_mm_block) return -1;
    int i = (int)((e - ((const char *)g_mm_block + 4)) / MM_ENTRY) - MM_UTIL_STOCK;
    return (i >= 0 && i < RX2MM_SLOTS) ? i : -1;
}
static void mm_put(void *line, const uint16_t *w){
    MmLine *l = (MmLine *)((char *)line + 0x20);
    memset(l->text, 0, 512);
    int k = 0; while (w[k] && k < 255) { l->text[k] = w[k]; k++; }
    l->len = (uint16_t)k;
}
static int mm_nopts(const char *e){ return *(const uint16_t *)(e + 0x08); }
/* SetLine(entry, void *lines[2]): left = name, right = the value (or the one being edited) */
static int mm_active(void){ return g_reg && g_reg->menu_pid == (int32_t)getpid(); }
static int mm_setline(char *e, void **lines){
    int i = mm_slot_of(e);
    int *value = (int *)(e + 0x0c), edit = *(int *)(e + 0x10);
    if (i >= 0 && g_reg) *value = mm_active() ? g_reg->s[i].enabled : 0;
    int v = (edit != -1) ? edit : *value;
    mm_put(lines[0], *(const uint16_t **)e);
    if (v < 0 || v >= mm_nopts(e)) v = 0;
    mm_put(lines[1], (*(const uint16_t *const **)(e + 0x04))[v]);
    return 0;
}
/* IsGrey(entry): 1 = the row is grey and cannot be opened */
static int mm_isgrey(char *e){ return mm_active() && rx2mm_locked(mm_slot_of(e)); }
static int mm_startedit(char *e){
    return mm_isgrey(e) ? 0 : ((int (*)(char *))(uintptr_t)MM_FN_STARTEDIT)(e);
}
/* Slot i's row on the open UTILITY list again, value and grey: the player itself only does that when the
 * list scrolls or opens. UI task only (from EnterMenu, which has the lists drawn afterwards). */
static void mm_refresh(int i){
    int row = MM_UTIL_STOCK + i - ((int (*)(int))(uintptr_t)MM_FN_INITIAL)(0);
    char *e = (char *)g_mm_block + 4 + (MM_UTIL_STOCK + i) * MM_ENTRY;
    void *l[2];
    if (i < 0 || row < 0 || row > 7) return;
    for (int k = 0; k < 2; k++) if (!(l[k] = ((void *(*)(int, int))(uintptr_t)MM_FN_LINE)(k, row + 1))) return;
    int grey = mm_isgrey(e);
    mm_setline(e, l);
    for (int k = 0; k < 2; k++){
        uint8_t *f = (uint8_t *)l[k] + 3;
        *(uint32_t *)((char *)l[k] + 4) = (uint32_t)grey;
        *f = (uint8_t)((*f & 0x7f) | (grey ? 0x80 : 0) | 0x20);        /* 0x20 = draw this line again */
    }
}
/* EnterMenu(entry): commit the edited value */
static int mm_enter(char *e){
    int edit = *(int *)(e + 0x10), i = mm_slot_of(e);
    if (edit < 0 || edit >= mm_nopts(e) || i < 0 || !mm_active()) return 0;   /* unloaded: row does nothing */
    if (edit == *(int *)(e + 0x0c) || mm_isgrey(e)) return 0;
    *(int *)(e + 0x0c) = edit;
    g_reg->s[i].enabled = edit;
    rx2mm_apply_patches(&g_reg->s[i]);
    const uint16_t *t = (*(const uint16_t *const **)(e + 0x04))[edit];
    char v[16]; int k = 0;
    while (t[k] && k < 15){ v[k] = (char)t[k]; k++; }
    v[k] = 0;
    rtlogf("switch: %s = %s", g_reg->s[i].name, v);
    if (i == rx2mm_slot("WHITE MODE")){
        if (rx2mm_rule()) rtlogf("switch: UI FPS BOOST = OFF (WHITE MODE is ON)");
        mm_refresh(rx2mm_slot("UI FPS BOOST"));
    }
    return 1;
}

/* option texts and value of slot i in a menu block */
static void mm_fill_options(uint32_t block, int i){
    uint32_t *w = (uint32_t *)(uintptr_t)(block + 4 + (MM_UTIL_STOCK + i) * MM_ENTRY);
    w[1] = g_reg->opts[i] ? g_reg->opts[i] : (uint32_t)(uintptr_t)mm_options;
    w[2] = g_reg->opts[i] ? g_reg->nopts[i] : 2;      /* u16 n_options (+ padding) */
    w[3] = (uint32_t)g_reg->s[i].enabled;
}
static void mm_fill_entry(int i){            /* entry for slot i in the owner's block */
    uint32_t *w = (uint32_t *)((char *)g_mm_block + 4 + (MM_UTIL_STOCK + i) * MM_ENTRY);
    w[0] = (uint32_t)(uintptr_t)g_reg->s[i].wname;
    mm_fill_options((uint32_t)(uintptr_t)g_mm_block, i);
    w[4] = (uint32_t)-1;
    w[5] = 1;
    w[6] = MM_FN_INITDUMMY;
    w[7] = (uint32_t)(uintptr_t)&mm_setline;
    w[8] = (uint32_t)(uintptr_t)&mm_startedit;
    w[9] = MM_FN_SELMENU;
    w[10] = MM_FN_ISMODIFIED;
    w[11] = (uint32_t)(uintptr_t)&mm_enter;
    w[12] = (uint32_t)(uintptr_t)&mm_isgrey;
    w[13] = MM_FN_RESET;
}

/* A mod's start value: stock (0), so a fresh stick changes nothing until UTILITY switches it on.
 * Built with -DRX2MM_START_ON (START_ON=1 sh mods/build-mods.sh) it is `v`, the author's choice. */
#ifdef RX2MM_START_ON
#define RX2MM_START(v) (v)
#else
#define RX2MM_START(v) 0
#endif

/* Phase 1 or 2 (no allocation). Returns the mod's switch, valid for the process. `opts` = the texts
 * of `nopts` options (option 0 = stock), or 0 for OFF/ON. A new slot starts at `def` (also after an unload, rx2reg.c). Never NULL: without the registry the mod is on. */
static volatile int32_t g_rx2mm_always_on = 1;
static Rx2ModSlot *g_rx2mm_last = 0;      /* slot of the latest rx2mod_register in this .so */
static volatile int32_t *rx2mod_register_opts(const char *name, int def, const uint16_t **opts, int nopts){
    Rx2ModReg *r = rx2mm_map();
    if (!r) return &g_rx2mm_always_on;
    for (uint32_t i = 0; i < r->n && i < RX2MM_SLOTS; i++)
        if (!strncmp(r->s[i].name, name, sizeof r->s[i].name - 1)){ 
            r->opts[i] = (uint32_t)(uintptr_t)opts; r->nopts[i] = (uint8_t)nopts;      /* this rbp's addresses */
            if (r->menu_pid == (int32_t)getpid() && r->table) mm_fill_options(r->table, (int)i);
            g_rx2mm_last = &r->s[i]; return &r->s[i].enabled; }
    if (r->n >= RX2MM_SLOTS) return &g_rx2mm_always_on;
    uint32_t i = r->n;
    Rx2ModSlot *s = &r->s[i];
    memset(s, 0, sizeof *s);
    strncpy(s->name, name, sizeof s->name - 1);
    for (int k = 0; s->name[k] && k < 27; k++) s->wname[k] = (unsigned char)s->name[k];
    s->enabled = def;
    r->opts[i] = (uint32_t)(uintptr_t)opts; r->nopts[i] = (uint8_t)nopts;
    r->def[i] = (uint8_t)s->enabled;
    g_rx2mm_last = s;
    __sync_synchronize();
    r->n = i + 1;
    /* the menu is already up (another .so owns it): the owner pre-filled every entry, so the
     * new one only has to be counted. */
    if (r->menu_pid == (int32_t)getpid() && r->table){
        mm_fill_options(r->table, (int)i);
        __sync_synchronize();
        *(volatile uint32_t *)(uintptr_t)r->table = MM_UTIL_STOCK + r->n;
    }
    return &s->enabled;
}
__attribute__((unused))
static volatile int32_t *rx2mod_register(const char *name, int def_on){
    return rx2mod_register_opts(name, def_on ? 1 : 0, 0, 0);
}

/* Phase 1: allocate the table block (only if nobody in this rbp owns the menu yet). */
static void rx2menu_prepare(void){
    Rx2ModReg *r = rx2mm_map();
    if (!r || r->menu_pid == (int32_t)getpid()){ return; }
    if (*(volatile uint32_t *)MM_UTIL_COUNT != MM_UTIL_STOCK){
        rtlogf("modmenu: UTILITY table count %u != %u, no menu", *(volatile uint32_t *)MM_UTIL_COUNT, MM_UTIL_STOCK);
        return;
    }
    /* stock, or still on the copy an earlier install of this boot left after its unload */
    uint32_t want = *(volatile uint32_t *)(uintptr_t)mm_lit_count[0];
    if (want != MM_UTIL_COUNT && (!r->table || want != r->table)){
        rtlogf("modmenu: literal @%08x is not &count, no menu", mm_lit_count[0]); return; }
    for (unsigned k = 1; k < sizeof mm_lit_count / sizeof mm_lit_count[0]; k++)
        if (*(volatile uint32_t *)(uintptr_t)mm_lit_count[k] != want){
            rtlogf("modmenu: literal @%08x is not &count, no menu", mm_lit_count[k]); return; }
    if (*(volatile uint32_t *)MM_LIT_ENTRIES != want + 4){ rtlogf("modmenu: entries literal mismatch, no menu"); return; }
    g_mm_block = (uint32_t *)malloc(MM_BLOCK_BYTES);
}

#include "../shared-code/rx2mark.c"

/* Phase 2 (all threads stopped, alloc-free): copy the live table, add our entries, repoint the
 * 7 literal words. 0 = menu installed here, 1 = not this .so's job, -1 = failed. */
static int rx2menu_install(void){
    if (!g_mm_block || !g_reg || g_reg->menu_pid == (int32_t)getpid()) return 1;
    /* the 22 stock rows come from the table the UI uses now: the stock one, or the copy an
     * earlier install left after its unload (its rows carry the values the UI has kept up to
     * date). Re-installing into that very copy keeps its rows as they are. */
    uint32_t cur = *(volatile uint32_t *)(uintptr_t)mm_lit_count[0];
    if (cur != (uint32_t)(uintptr_t)g_mm_block)
        memcpy(g_mm_block, (const void *)(uintptr_t)cur, 4 + MM_UTIL_STOCK * MM_ENTRY);
    for (int i = 0; i < RX2MM_SLOTS; i++) mm_fill_entry(i);
    uint32_t n = g_reg->n; if (n > RX2MM_SLOTS) n = RX2MM_SLOTS;
    g_mm_block[0] = MM_UTIL_STOCK + n;
    long pg = sysconf(_SC_PAGESIZE);
    uintptr_t lo = 0x00110000u & ~((uintptr_t)pg - 1), hi = (0x00111284u | ((uintptr_t)pg - 1)) + 1;
    if (mprotect((void *)lo, hi - lo, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) return -1;
    for (unsigned k = 0; k < sizeof mm_lit_count / sizeof mm_lit_count[0]; k++){
        rx2mm_note(mm_lit_count[k], 1, 2);
        *(volatile uint32_t *)(uintptr_t)mm_lit_count[k] = (uint32_t)(uintptr_t)g_mm_block;
    }
    rx2mm_note(MM_LIT_ENTRIES, 1, 2);
    *(volatile uint32_t *)MM_LIT_ENTRIES = (uint32_t)(uintptr_t)g_mm_block + 4;
    __builtin___clear_cache((char *)lo, (char *)hi);
    mprotect((void *)lo, hi - lo, PROT_READ | PROT_EXEC);
    g_reg->table = (uint32_t)(uintptr_t)g_mm_block;
    g_reg->menu_pid = (int32_t)getpid();
    mk_install();
    return 0;
}
