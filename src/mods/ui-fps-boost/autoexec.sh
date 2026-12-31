#!/bin/sh
# ui-fps-boost/autoexec.sh — raise the RX2's screen frame rate, RAM-only.
#
# rbp (firmware 1.43) draws the whole UI in `gui_task` (0xc2218, pinned to CPU core 0):
#
#     c2240  get_tim(&t0)
#     c2248  ui_com_draw()               one complete frame
#     c2250  get_tim(&t1)
#     c225c  cmp  r4, #49                elapsed = t1 - t0 (ms)
#     c2260  bls  c2288                  elapsed <= 49 -> sleep the rest of 50 ms
#     c2288  rsb  r0, r4, #50
#     c228c  bl   dly_tsk                (a frame that took longer is followed at once)
#
# i.e. the UI is capped at 20 fps (one frame per 50 ms). The UTILITY switch "UI FPS BOOST"
# (OFF / 30 / 40 / 50 / 60) rewrites the two immediates for a shorter period. It starts OFF: after
# inserting the stick the player still runs its stock 20 fps (no extra CPU load); OFF writes the
# stock words back. Reboot = stock again.
#
# The switch: uifps_menu.so is injected into rbp (ptrace injector, once per boot) and adds
# "UI FPS BOOST" to UTILITY (../shared-code/rx2modmenu.c).
#
# Cost when ON: every extra frame is one more ui_com_draw on core 0, which also runs the panel
# protocol, the browser and track loading. The audio engine runs on core 1.
#
# SPDX-License-Identifier: MPL-2.0

USB="$1"
# the log of all mods (../shared-code/rx2log.h), only while MOD LOGS is ON
log(){ [ ! -f /dev/shm/rx2mods.logs ] || { read -r u _ < /proc/uptime; printf '[%6s] ui-fps: %s\n' "${u%%.*}" "$*" >> /dev/shm/rx2mods.log; }; }

PID="$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)"
[ -n "$PID" ] || { log "ABORT: no running rbp"; exit 1; }
MEM=/proc/$PID/mem

rd(){ dd if=$MEM bs=1 skip=$1 count=$2 2>/dev/null | hexdump -v -e '1/1 "%02x"'; }

# The 60 bytes 0xc2254..0xc228f of firmware 1.43, with the two immediates as "..".
SIG='04309de5034064e0..0054e30800009ae49900eb000050e3efffff0af15702ebe49900ebfa0fa0e32d4202eb08d08de21080bde8..0064e2294202eb'
CUR="$(rd $((0xc2254)) 60)"
if ! echo "$CUR" | grep -q "^$SIG\$"; then
    log "ABORT: rbp code at 0xc2254 is not firmware 1.43's gui_task (got $CUR). Nothing changed."
    exit 1
fi

# ---- UTILITY switch ----
D="$(cd "$(dirname "$0")" 2>/dev/null && pwd)"; [ -n "$D" ] || D="$(pwd)"
MARK=/dev/shm/ui-fps.menu.installed
# A .so that rbp already has mapped is never overwritten (that would change its running code):
# the same file is reused, a different one gets its own name.
stage(){
    if [ -f "$2" ]; then
        cmp -s "$1" "$2" && { echo "$2"; return 0; }
        set -- "$1" "${2%.so}.$$.so"
    fi
    cp -f "$1" "$2" && chmod 0755 "$2" && echo "$2"
}
if [ -f "$MARK" ]; then
    :                                    # already in rbp
elif [ -f "$D/inject.bin" ] && [ -f "$D/uifps_menu.so" ]; then
    cp -f "$D/inject.bin" /dev/shm/uifps_inject && chmod 0755 /dev/shm/uifps_inject
    SO="$(stage "$D/uifps_menu.so" /dev/shm/uifps_menu.so)"
    INSTALL_OFF=0x2728   # uifps_install in uifps_menu.so (build-mods.sh writes it)
    /dev/shm/uifps_inject "$PID" "$SO" $INSTALL_OFF 2>/dev/null
    r=$?
    rm -f /dev/shm/uifps_inject     # the injector is done; free its RAM (the .so stays mapped)
    if [ "$r" = 0 ]; then : > "$MARK"; else log "UTILITY switches FAILED, code $r"; fi
else
    log "UTILITY switch: inject.bin / uifps_menu.so missing, no menu entry"
fi

sleep 1
[ "$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)" = "$PID" ] || log "CRASH, rbp ended. Switch the player off and on."
exit 0
