/* rx2mark.c: "mods by floracerflipit" in the empty title bar of a deck, so that everybody sees that this
 * player runs mods (rbp v1.43, RAM only). Included by rx2modmenu.c, installed together with the menu.
 *
 * SPDX-License-Identifier: CC-BY-NC-SA-4.0
 *
 * ui_CTRL_COUNTER_CounterInfoUpdate gives each deck's title to its text field in one place:
 *     241494  add r2, r2, #42                          ; UTF-16 title, empty without a track
 *     241498  bl  ui_com_draw_SetTextStringByBuffer    ; (r0 field, r1 1, r2 text)
 * Both words become a jump to mk_site, which hands over our text instead when the deck has no track and no
 * title. That code only runs when rbp updates the bar anyway, so the mark costs nothing while tracks play. */
#define MK_SITE    0x00241494u
#define MK_W0      0xe282202au
#define MK_W1      0xebfc53dfu
#define MK_STATE   0x01e62b84u          /* state of deck 1, deck 2 is 0x5c further: 1 = no track */
#define MK_DECK    0x018a90f0u          /* the deck that CounterInfoUpdate is drawing (0 or 1) */
#define MK_DIRTY   0x01e66d54u          /* Ui_PlayTitleDataUpdate: rbp's UI task fetches and draws the titles again */

static const uint16_t mk_text[] = u"mods by floracerflipit";

__attribute__((used))
static const uint16_t *mk_pick(const uint16_t *title){
    uint32_t d = *(volatile uint32_t *)MK_DECK;
    if (!mm_active() || title[0] || d > 1 || *(volatile uint32_t *)(uintptr_t)(MK_STATE + 0x5c * d) != 1) return title;
    return mk_text;
}
__attribute__((naked, used))
static void mk_site(void){
    __asm__("push {r0, r1}\n\t"
            "add  r0, r2, #42\n\t"
            "bl   mk_pick\n\t"
            "mov  r2, r0\n\t"
            "pop  {r0, r1}\n\t"
            "movw lr, #0x149c\n\t"      /* back behind the call: 0x24149c */
            "movt lr, #0x24\n\t"
            "movw ip, #0x641c\n\t"      /* ui_com_draw_SetTextStringByBuffer: 0x15641c */
            "movt ip, #0x15\n\t"
            "bx   ip");
}
/* all threads stopped, alloc-free */
static void mk_install(void){
    volatile uint32_t *f = (volatile uint32_t *)MK_SITE;
    if (f[0] != MK_W0 || f[1] != MK_W1) return;
    long pg = sysconf(_SC_PAGESIZE);
    void *base = (void *)(uintptr_t)(MK_SITE & ~((uint32_t)pg - 1));
    if (mprotect(base, pg, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) return;
    rx2mm_note(MK_SITE, 2, 0);
    f[1] = (uint32_t)(uintptr_t)&mk_site;
    f[0] = 0xE51FF004u;                 /* ldr pc, [pc, #-4] */
    __builtin___clear_cache((char *)f, (char *)(f + 2));
    mprotect(base, pg, PROT_READ | PROT_EXEC);
    *(volatile uint32_t *)MK_DIRTY = 1;
}
