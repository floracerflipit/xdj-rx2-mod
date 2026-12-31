/* uifps_menu.c — the UTILITY switch for the ui-fps mod (rbp v1.43). RAM only.
 *
 * SPDX-License-Identifier: CC-BY-NC-SA-4.0
 *
 * autoexec.sh checks gui_task's code and has the injector dlopen this .so into rbp, which registers
 * "UI FPS BOOST" in the shared mod registry (../shared-code/rx2modmenu.c): OFF (stock, 20 fps), 30, 40, 50
 * or 60. gui_task draws one frame and sleeps the rest of 50 ms; a step shortens that period, so it is a
 * limit, not a promise: a frame that takes longer is followed at once. The switch starts OFF.
 * This .so loads last, so it also registers "MOD LOGS" (OFF / ON, ../shared-code/rx2log.h).
 * The steps are two instruction words each, written when the row changes (OFF: the stock words).
 *
 *   0xc225c  cmp r4, #P-1   (stock e3540031)
 *   0xc2288  rsb r0, r4, #P (stock e2640032)
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>

#include "../shared-code/rx2log.h"
static void rawlog(const char *s){ (void)write(2, s, strlen(s)); }

#include "../shared-code/rx2modmenu.c"

#define ADDR_CMP   0x000c225cu
#define ADDR_RSB   0x000c2288u
#define STOCK_CMP  0xe3540031u     /* cmp r4, #49 */
#define STOCK_RSB  0xe2640032u     /* rsb r0, r4, #50 */

__attribute__((constructor))
static void uifps_init(void){
    uint32_t cmp = *(volatile uint32_t *)ADDR_CMP, rsb = *(volatile uint32_t *)ADDR_RSB;
    if ((cmp & 0xffffff00u) != 0xe3540000u || (rsb & 0xffffff00u) != 0xe2640000u){
        rtlogf("uifps: gui_task words are not firmware 1.43's (%08x %08x), not registering", cmp, rsb);
        return;
    }
    static const uint16_t o0[] = { 'O', 'F', 'F', 0 }, o30[] = { '3', '0', 0 }, o40[] = { '4', '0', 0 },
                          o50[] = { '5', '0', 0 }, o60[] = { '6', '0', 0 };
    static const uint16_t *opts[] = { o0, o30, o40, o50, o60 };
#define STEP(ms) { 0xe3540000u | ((ms) - 1), 0xe2640000u | (ms) }
    static const uint32_t words[][RX2MM_PATCHES] = { STEP(33), STEP(25), STEP(20), STEP(17) };
    rx2mod_register_opts("UI FPS BOOST", 0, opts, 5);
    if (g_rx2mm_last){
        Rx2ModSlot *s = g_rx2mm_last;
        s->paddr[0] = ADDR_CMP; s->pon[0] = words[0][0]; s->poff[0] = STOCK_CMP;
        s->paddr[1] = ADDR_RSB; s->pon[1] = words[0][1]; s->poff[1] = STOCK_RSB;
        g_reg->pwords[s - g_reg->s] = (uint32_t)(uintptr_t)words;
        rx2mm_apply_patches(s);              /* the words for the switch's state (OFF = stock) */
    }
    rx2mod_register(RX2MM_KEEPNAME, 0);     /* KEEP MODS, OFF/ON; live only: not saved in RX2_MODS.txt */
    rx2mod_register(RX2_LOGNAME, 0);       /* the last row: logs only when somebody asks for them */
    rx2menu_prepare();
    rx2mm_start_watcher();
}

__attribute__((visibility("default")))
int uifps_install(void){
    int r = rx2menu_install();
    if (r < 0){ rawlog("[uifps] modmenu commit FAIL\n"); return -1; }
    return 0;
}
