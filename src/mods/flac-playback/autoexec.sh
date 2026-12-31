#!/bin/sh
# flac-playback/autoexec.sh — volatile loader for "make FLAC files playable".
#
# SPDX-License-Identifier: MPL-2.0
# Derived from the beat-fx-bass-dry live-injection path (itself derived from the RX3 toolkit,
# Tratosca/rx3-toolkit, MPL-2.0). Runs as root from the mounted stick
# (udev -> decrypt_autoexec.sh -> ./autoexec.sh) WHILE rbp is already running.
#
# Mechanism (device-proven for beat-fx-bass-dry): ptrace-attach the LIVE rbp, dlopen
# flac_hook.so, then the injector STOPS ALL rbp threads and calls the hook's exported
# flac_install() (writes the prologue detours with every thread frozen). NO rbp restart
# (restarting rbp freezes the deck). RAM-only + reversible: reboot WITHOUT the stick =
# stock player, FLAC unsupported again.
#
# After install: FLAC files on a plain USB stick (folder browse) are classified as WAV and
# decoded on the fly. See DESIGN.md for what still needs on-hardware confirmation.

USB="$1"
TAG="flac-playback"
RAM=/dev/shm
HOOKDST="$RAM/flac_hook.so"
INJDST="$RAM/flac_inject"              # injector staged + chmod'd in RAM (ISO can strip +x)
MARK="$RAM/flac-playback.installed"   # RAM marker: present => already injected this boot
FXINSTALL_OFF=0x981c                   # offset of exported flac_install() in flac_hook.so

# The log (../shared-code/rx2log.h): one file in RAM, which rbp copies to RX2_LOGS on the stick. Only with the line
# MOD LOGS = ON in RX2_MODS.txt.
logs_on(){
    tr '\r' '\n' < "$USB/RX2_MODS.txt" 2>/dev/null | sed 's/#.*//' | grep -i '^[^A-Za-z]*MOD *LOGS *[=:]' \
        | tail -n 1 | grep -iq '[=:] *ON *$'
}
LOGS=""
log(){ [ -z "$LOGS" ] || { read -r u _ < /proc/uptime; printf '[%6s] %s: %s\n' "${u%%.*}" "$TAG" "$*" >> $RAM/rx2mods.log; }; }
if logs_on; then LOGS=1; echo "$USB" > $RAM/rx2mods.logs; else rm -f $RAM/rx2mods.logs; fi

# Re-inserting the stick (rbp still running) must NOT re-patch: a second trampoline built
# from the already-patched prologue would corrupt rbp. The marker lives in RAM (gone on reboot).
if [ -f "$MARK" ]; then
    log "SKIP: already installed this boot ($MARK present). Reboot to reinstall."
    exit 0
fi

D="$(cd "$(dirname "$0")" 2>/dev/null && pwd)"; [ -n "$D" ] || D="$(pwd)"
pick(){ for f in "$@"; do [ -f "$f" ] && { echo "$f"; return 0; }; done; return 1; }
INJSRC="$(pick "$D/inject.bin" "$D/inject")"
HOOKSRC="$(pick "$D/flac_hook.so")"

# NOTE: do NOT require -x on the ISO copy here. genisoimage/Rock Ridge records the on-disk
# mode verbatim and mkautoexec only forces +x on .sh/.bin names, so the injector can land
# non-executable on the mounted ISO. We stage it into RAM and chmod +x there (below).
if [ -z "$INJSRC" ] || [ ! -f "$INJSRC" ] || [ -z "$HOOKSRC" ]; then
    log "ABORT: inj='$INJSRC' hook='$HOOKSRC'"
    exit 1
fi

# Stage the hook into persistent RAM (the ISO is unmounted + stick may be pulled right after;
# an ISO-backed mapping would SIGBUS. /dev/shm survives until reboot).
LOADPATH="$HOOKSRC"
SRCSZ="$(wc -c < "$HOOKSRC" 2>/dev/null)"
if cp -f "$HOOKSRC" "$HOOKDST" 2>/dev/null; then
    chmod 0755 "$HOOKDST" 2>/dev/null
    DSTSZ="$(wc -c < "$HOOKDST" 2>/dev/null)"
    if [ -n "$SRCSZ" ] && [ "$DSTSZ" = "$SRCSZ" ]; then
        LOADPATH="$HOOKDST"
    else
        log "RAM copy TRUNCATED (src=$SRCSZ dst=$DSTSZ) -> loading from ISO (KEEP STICK IN)"
    fi
else
    log "RAM copy failed -> loading from ISO (KEEP STICK IN)"
fi

# Stage the injector into RAM and force +x there (ISO Rock Ridge mode may be non-exec).
INJRUN="$INJSRC"
if cp -f "$INJSRC" "$INJDST" 2>/dev/null; then
    chmod 0755 "$INJDST" 2>/dev/null
    [ -x "$INJDST" ] && INJRUN="$INJDST"
fi
if [ ! -x "$INJRUN" ]; then
    chmod 0755 "$INJRUN" 2>/dev/null
    [ -x "$INJRUN" ] || { log "ABORT: injector not executable, chmod failed: $INJRUN"; exit 1; }
fi

PID="$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)"
[ -n "$PID" ] || PID="$(pgrep -x rbp 2>/dev/null | head -n1)"
if [ -z "$PID" ]; then log "ABORT: no running rbp"; exit 1; fi

"$INJRUN" "$PID" "$LOADPATH" "$FXINSTALL_OFF" 2>/dev/null
rc=$?
log "injector exit rc=$rc (0=installed, 2=dlopen null, 10=abi fail, 11=install fail, else ptrace err)"

sleep 1
NOW="$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)"
if [ "$rc" = "0" ] && [ "$NOW" = "$PID" ]; then
    : > "$MARK" 2>/dev/null
    log "RESULT: FLAC hook INSTALLED, rbp alive (pid=$NOW). Browse a folder with .flac files on USB."
elif [ "$NOW" = "$PID" ]; then
    log "RESULT: rbp alive (pid=$NOW) but install rc=$rc — not installed."
else
    log "RESULT: rbp pid changed/gone (was $PID now '$NOW') — likely crashed; power-cycle to recover."
fi
exit 0
