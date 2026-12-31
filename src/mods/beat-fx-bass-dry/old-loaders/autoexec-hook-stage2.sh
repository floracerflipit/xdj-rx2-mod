#!/bin/sh
# autoexec-hook-stage2.sh — STAGE 2: inject the REAL effect hook into the live rbp.
#
# Builds on the proven stage-1 live-injection (ptrace -> dlopen, no restart). Differences:
#   * loads fx_lowband_hook.so (the band-split BEAT-FX detour + TAP toggle), not the probe;
#   * the hook must PERSIST in RAM independent of the USB stick (rbp keeps it mmapped for
#     its whole run; the ISO is unmounted + the stick is pulled right after this script).
#     /dev/shm is a roomy tmpfs (default ~half of RAM) and survives both -> copy the .so
#     there and dlopen from there. (The stage-1 probe could run from the ISO because it was
#     throwaway; a persistent hook on the ISO would SIGBUS once the stick is removed.)
#   * passes the injector the offset of the hook's exported fx_install(): after dlopen the
#     injector STOPS ALL rbp threads and calls fx_install(), which writes the two prologue
#     patches with every thread frozen -> no torn instruction stream on the live audio/UI
#     threads. (The constructor only ALLOCATES trampolines; it never patches rbp's code.)
#
# Reversible/safe: RAM-only, nothing to flash. If a patch goes wrong rbp may freeze ->
# power-cycle; a reboot without the stick restores the stock deck completely.

USB="$1"
TAG="beat-fx-bass-dry"
RAM=/dev/shm
HOOKDST="$RAM/fx_lowband_hook.so"
MARK="$RAM/fx-lowband.installed"    # RAM marker: present => already hooked this boot (cleared on reboot)
FXINSTALL_OFF=0x2cd8                # offset of exported fx_install() in fx_lowband_hook.so
LOG="$USB/RX2_RUNTIME/$TAG.log"

[ -d "$USB" ] && mkdir -p "$USB/RX2_RUNTIME" 2>/dev/null
log(){ echo "$TAG: $*"; [ -n "$USB" ] && echo "$*" >> "$LOG" 2>/dev/null; }

# Already hooked this boot? Re-inserting the stick (rbp still running) must NOT re-patch —
# that would build a trampoline from the already-patched prologue and corrupt rbp. The marker
# lives in RAM, so it is gone after a reboot and a fresh install happens then.
if [ -f "$MARK" ]; then
    log "STAGE2 SKIP: already installed this boot ($MARK present). Reboot to reinstall."
    exit 0
fi

D="$(cd "$(dirname "$0")" 2>/dev/null && pwd)"; [ -n "$D" ] || D="$(pwd)"
pick(){ for f in "$@"; do [ -f "$f" ] && { echo "$f"; return 0; }; done; return 1; }
INJSRC="$(pick "$D/inject.bin" "$D/inject.bin." "$D/inject" "$D/inject.")"
HOOKSRC="$(pick "$D/fx_lowband_hook.so" "$D/fx_lowband_hook.so.")"

if [ -z "$INJSRC" ] || [ ! -x "$INJSRC" ] || [ -z "$HOOKSRC" ]; then
    log "STAGE2 ABORT: inj='$INJSRC' (x=$([ -x "$INJSRC" ] && echo y || echo n)) hook='$HOOKSRC'"
    log "image dir ($D):"; ls -la "$D" >> "$LOG" 2>/dev/null
    exit 1
fi

SRCSZ="$(wc -c < "$HOOKSRC" 2>/dev/null)"
log "hook source: $HOOKSRC ($SRCSZ bytes); injector: $INJSRC"
log "ram (/dev/shm) space:"; df "$RAM" >> "$LOG" 2>/dev/null

# Copy the hook into persistent RAM and verify byte-for-byte; fall back to ISO with a loud
# warning (ISO-backed mapping dies when the stick is pulled -> only valid while stick stays in).
LOADPATH="$HOOKSRC"
if cp -f "$HOOKSRC" "$HOOKDST" 2>/dev/null; then
    chmod 0755 "$HOOKDST" 2>/dev/null
    DSTSZ="$(wc -c < "$HOOKDST" 2>/dev/null)"
    if [ -n "$SRCSZ" ] && [ "$DSTSZ" = "$SRCSZ" ]; then
        LOADPATH="$HOOKDST"; log "hook staged in RAM OK ($DSTSZ bytes) -> $HOOKDST (persists without stick)"
    else
        log "RAM copy TRUNCATED (src=$SRCSZ dst=$DSTSZ) -> loading from ISO (KEEP STICK INSERTED)"
    fi
else
    log "RAM copy failed -> loading from ISO (KEEP STICK INSERTED)"
fi

PID="$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)"
[ -n "$PID" ] || PID="$(pgrep -x rbp 2>/dev/null | head -n1)"
if [ -z "$PID" ]; then log "STAGE2 ABORT: no running rbp"; exit 1; fi
log "STAGE2 injecting HOOK into LIVE rbp pid=$PID; loadpath=$LOADPATH fx_install=+$FXINSTALL_OFF"

"$INJSRC" "$PID" "$LOADPATH" "$FXINSTALL_OFF" 2>> "$LOG"
rc=$?
log "STAGE2 injector exit rc=$rc (0=hook installed, 2=dlopen null, 10=abi fail, 11=install fail, else ptrace err)"

sleep 1
NOW="$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)"
if [ "$rc" = "0" ] && [ "$NOW" = "$PID" ]; then
    : > "$MARK" 2>/dev/null                 # mark installed so a re-insert this boot is a no-op
    log "STAGE2 RESULT: HOOK INSTALLED, rbp alive (pid=$NOW). Try a BEAT FX effect; TAP toggles bass in/out."
elif [ "$NOW" = "$PID" ]; then
    log "STAGE2 RESULT: rbp alive (pid=$NOW) but install rc=$rc — see injector log above."
else
    log "STAGE2 RESULT: rbp pid changed/gone (was $PID now '$NOW') — likely crashed; power-cycle to recover."
fi
exit 0
