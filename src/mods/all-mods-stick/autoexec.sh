#!/bin/sh
# all-mods-stick/autoexec.sh — every RX2 mod on one stick, injected into the LIVE rbp:
#   * FLAC playback      (flac_hook.so,        flac_install @ FLAC_OFF)
#   * Beat-FX low-band   (fx_lowband_hook.so,  fx_install   @ FX_OFF)
#   * Dev dashboard      (devdash_hook.so,     devdash_install @ DEV_OFF; rekordbox key)
#   * Tempo BPM snap     (tempo_snap.so,       temposnap_install @ TEMPO_OFF; tempo fader)
#   * Key shift          (key_shift.so,        keyshift_install @ KEY_OFF; SEARCH keys)
#   * Artist in title    (artist_name.so,      artistname_install @ ARTIST_OFF; browse list + decks)
#   * MASTER REC stick   (rec_both.so,         recboth_install @ REC_OFF; USB2, USB1 or both)
#   * 3BAND waveform     (wave_3band.so,      wave3band_install @ WAVE_OFF; SHORTCUT, waveform color)
#   * Gate cue           (gate_cue.so,        gatecue_install @ GATE_OFF; hot cue pads)
#   * Beat jump 4-32     (beat_jump.so,       beatjump_install @ JUMP_OFF; beat jump pads)
#   * AUX EQ             (aux_eq.so,          auxeq_install @ AUX_OFF; MIC EQ knobs)
#   * Bitcrush           (bitcrush.so,        bitcrush_install @ CRUSH_OFF; DUB ECHO held)
#   * White mode         (white_mode.so,      whitemode_install @ WHITE_OFF; screen colours)
#   * UI FPS boost       (uifps.sh = ui-fps-boost/autoexec.sh, run last)
#
# SPDX-License-Identifier: MPL-2.0
# Derived from the beat-fx-bass-dry live-injection path (Tratosca/rx3-toolkit, MPL-2.0).
# The two hooks patch DISJOINT functions in rbp (FLAC: endswith/analyze/fileRead/dtors;
# FX: operateBeatEffect/onEv_Tap) so they coexist. We ptrace-attach rbp, dlopen each .so and
# run its exported install fn (threads stopped) — once per hook, sequentially. NO rbp restart.
# RAM-only + reversible: reboot WITHOUT the stick = stock player.

USB="$1"
TAG="flac-fx-combo"
RAM=/dev/shm
INJDST="$RAM/combo_inject"
# PER-HOOK markers (RAM, cleared only on reboot). Re-patching an already-patched prologue
# corrupts rbp, so each hook is injected AT MOST ONCE per boot. A per-hook marker (vs a single
# global one) stays safe even on PARTIAL success: an installed hook is skipped on re-insert,
# while a hook that failed may still be retried.
MARK_FLAC="$RAM/flac-fx-combo.flac.installed"
MARK_FX="$RAM/flac-fx-combo.fx.installed"
MARK_DEV="$RAM/flac-fx-combo.dev.installed"
MARK_TEMPO="$RAM/flac-fx-combo.tempo.installed"
MARK_KEY="$RAM/flac-fx-combo.key.installed"
MARK_ARTIST="$RAM/flac-fx-combo.artist.installed"
MARK_REC="$RAM/flac-fx-combo.rec.installed"
MARK_WAVE="$RAM/flac-fx-combo.wave.installed"
MARK_GATE="$RAM/flac-fx-combo.gate.installed"
MARK_JUMP="$RAM/flac-fx-combo.jump.installed"
MARK_AUX="$RAM/flac-fx-combo.aux.installed"
MARK_CRUSH="$RAM/flac-fx-combo.crush.installed"
MARK_WHITE="$RAM/flac-fx-combo.white.installed"

# hook file name  ->  offset of its exported install function
FLAC_SO="flac_hook.so";       FLAC_OFF=0x9718
FX_SO="fx_lowband_hook.so";   FX_OFF=0x2c28
DEV_SO="devdash_hook.so";     DEV_OFF=0x54a0
TEMPO_SO="tempo_snap.so";     TEMPO_OFF=0x2920
KEY_SO="key_shift.so";        KEY_OFF=0x3d1c
ARTIST_SO="artist_name.so";   ARTIST_OFF=0x2c10
REC_SO="rec_both.so";         REC_OFF=0x4160
WAVE_SO="wave_3band.so";      WAVE_OFF=0x4934
GATE_SO="gate_cue.so";        GATE_OFF=0x2a88
JUMP_SO="beat_jump.so";       JUMP_OFF=0x296c
AUX_SO="aux_eq.so";            AUX_OFF=0x2a80
CRUSH_SO="bitcrush.so";        CRUSH_OFF=0x314c
WHITE_SO="white_mode.so";       WHITE_OFF=0x3210

D="$(cd "$(dirname "$0")" 2>/dev/null && pwd)"; [ -n "$D" ] || D="$(pwd)"

# MASTER REC can record to this stick in USB1 too: rbp lists the recordings only if the folder is
# there when it reads the stick in (it creates it itself on a USB2 stick)
[ -d "$USB" ] && mkdir -p "$USB/PIONEER REC" 2>/dev/null

# ---- the log (../shared-code/rx2log.h): one file in RAM, which rbp copies to RX2_LOGS on the stick
RAMLOG=$RAM/rx2mods.log
FLAG=$RAM/rx2mods.logs
LOGS=""
ERR=$RAM/rx2mods.err       # what the injector says about the mod it loads; deleted at the end
up(){ read -r u _ < /proc/uptime; echo "${u%%.*}"; }
log(){ [ -z "$LOGS" ] || printf '[%6s] %s\n' "$(up)" "$*" >> $RAMLOG; }
# Only while MOD LOGS is ON. The mods are not loaded yet, so look for the switch in RX2_MODS.txt; later rbp
# keeps the flag up to date.
logs_on(){
    tr '\r' '\n' < "$USB/RX2_MODS.txt" 2>/dev/null | sed 's/#.*//' | grep -i '^[^A-Za-z]*MOD *LOGS *[=:]' \
        | tail -n 1 | grep -iq '[=:] *ON *$'
}
# How this session starts: the end of the last one (a pulled stick cannot take it along), the player, the
# stick, and what the kernel has said about USB and file systems so far.
start_log(){
    old="$(awk '/ unload: stick gone/{o = ""; on = 1} on{o = o $0 "\n"} END{printf "%s", o}' $RAMLOG 2>/dev/null | tail -n 6)"
    : > $RAMLOG
    echo "$USB" > $FLAG
    LOGS=1
    [ -z "$old" ] || printf 'after the stick was pulled:\n%s\n' "$old" >> $RAMLOG
    log "insert: mods $(cat "$D/version" 2>/dev/null), firmware $(fw_printenv release 2>/dev/null | cut -d= -f2), kernel $(uname -r | cut -d- -f1), player on for $(up) s"
    set -- $(df -k "$USB" 2>/dev/null | tail -n 1)
    [ $# -ge 6 ] && log "stick: $USB, $(($2 / 1024)) MB, $(($4 / 1024)) MB free"
    dmesg 2>/dev/null | grep -E 'I/O error|FAT-fs|reset (high|full)-speed|device descriptor|not accepting|disconnect|unable to enumerate|over-current|Out of memory|offline' \
        | grep -v 'lost page write' | tail -n 6 | while read -r l; do log "kernel, before: $l"; done
}
# The log on the stick is written by rbp. If rbp is gone or never got a mod, do it here.
save_log(){
    [ -n "$LOGS" ] && [ -d "$USB" ] && mkdir -p "$USB/RX2_LOGS" && cp -f $RAMLOG "$USB/RX2_LOGS/LOAD_FAILED.txt" && sync
}

# UI FPS boost: its own script (checks two words, adds its UTILITY switch; safe to repeat).
# Runs last, after the hooks.
fps(){ if [ -f "$D/uifps.sh" ]; then sh "$D/uifps.sh" "$USB"; else log "ui-fps: uifps.sh missing"; fi; }

# Unload on removal: rbp restores every patched word once the stick that installed the mods
# (its mount point is in $SRC) is gone (../shared-code/rx2reg.c). If that stick was just pulled
# and this is the next insert, let the unload finish first, then install afresh.
SRC=$RAM/rx2mods.src
if [ -f "$MARK_FLAC" ] && { [ -f $RAM/rx2mods.unloading ] || { [ -f "$SRC" ] && ! grep -q " $(cat "$SRC") " /proc/mounts; }; }; then
    n=0; while [ -f "$MARK_FLAC" ] && [ $n -lt 30 ]; do sleep 1; n=$((n + 1)); done
fi

# All hooks already installed this boot? Do NOT re-patch them; only the FPS part runs again.
if [ -f "$MARK_FLAC" ] && [ -f "$MARK_FX" ] && [ -f "$MARK_DEV" ] && [ -f "$MARK_TEMPO" ] && [ -f "$MARK_KEY" ] && [ -f "$MARK_ARTIST" ] && [ -f "$MARK_REC" ] && [ -f "$MARK_WAVE" ] && [ -f "$MARK_GATE" ] && [ -f "$MARK_JUMP" ] && [ -f "$MARK_AUX" ] && [ -f "$MARK_CRUSH" ] && [ -f "$MARK_WHITE" ]; then
    [ -f $FLAG ] && LOGS=1 && log "insert: $USB has mods too, but the ones of $(cat "$SRC" 2>/dev/null) are running: nothing to do"
    fps
    exit 0
fi
if logs_on; then start_log; else rm -f $FLAG; fi
T0=$(up)
if [ -f $RAM/rx2mods.damaged ]; then
    log "load: not tried, a damaged image was in before. Switch the player off and on."; save_log
    exit 0
fi
pick(){ for f in "$@"; do [ -f "$f" ] && { echo "$f"; return 0; }; done; return 1; }

INJSRC="$(pick "$D/inject.bin" "$D/inject")"
if [ -z "$INJSRC" ] || [ ! -f "$INJSRC" ]; then
    log "load: ABORT, injector missing (inject.bin)"; save_log
    exit 1
fi

# Stage injector into RAM and force +x there (ISO Rock Ridge mode may be non-exec).
INJRUN="$INJSRC"
if cp -f "$INJSRC" "$INJDST" 2>/dev/null; then
    chmod 0755 "$INJDST" 2>/dev/null
    [ -x "$INJDST" ] && INJRUN="$INJDST"
fi
# The injector is only needed while this script runs: delete the RAM copy on every exit path.
trap 'rm -f "$INJDST" $ERR' EXIT
if [ ! -x "$INJRUN" ]; then
    chmod 0755 "$INJRUN" 2>/dev/null
    [ -x "$INJRUN" ] || { log "load: ABORT, injector not executable: $INJRUN"; save_log; exit 1; }
fi

PID="$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)"
[ -n "$PID" ] || PID="$(pgrep -x rbp 2>/dev/null | head -n1)"
if [ -z "$PID" ]; then log "load: ABORT, no running rbp"; save_log; exit 1; fi

rm -f $RAM/rx2mods.ready     # written again below, once every switch is there

# Inject one hook: stage its .so into persistent RAM (the ISO is unmounted + the stick may be
# pulled right after; an ISO-backed mapping would SIGBUS), then run the injector.
inject_one(){
    nm="$1"; off="$2"; mk="$3"
    if [ -f "$mk" ]; then return 0; fi
    src="$(pick "$D/$nm")"
    if [ -z "$src" ]; then log "load: $nm is not in the image"; return 20; fi
    dst="$RAM/$nm"; load="$src"
    if [ -f "$dst" ] && cmp -s "$src" "$dst"; then
        load="$dst"          # loaded before this boot (stick pulled, mods unloaded): reuse it
    else
        # never overwrite a .so rbp may have mapped: a different one gets its own name
        [ -f "$dst" ] && dst="$RAM/${nm%.so}.$$.so"
        if cp -f "$src" "$dst" 2>/dev/null; then
            chmod 0755 "$dst" 2>/dev/null
            if [ "$(wc -c < "$dst" 2>/dev/null)" = "$(wc -c < "$src" 2>/dev/null)" ]; then
                load="$dst"
            else
                log "load: $nm does not fit into RAM, loaded from the stick"
            fi
        else
            log "load: $nm could not be copied to RAM, loaded from the stick"
        fi
    fi
    "$INJRUN" "$PID" "$load" "$off" 2> $ERR
    r=$?
    if [ "$r" != 0 ] && [ -n "$LOGS" ]; then
        log "load: $nm FAILED, code $r (2 = could not be opened, 10 = the injected call failed, 11 = its install refused, else ptrace)"
        tail -n 5 $ERR | while read -r l; do log "load:   $l"; done
    fi
    [ "$r" = 0 ] && : > "$mk" 2>/dev/null     # mark THIS hook done so a re-insert won't re-patch it
    return $r
}

alive(){ p="$(pidof rbp 2>/dev/null | tr ' ' '\n' | head -n1)"; [ -z "$p" ] && p="$(pgrep -x rbp 2>/dev/null | head -n1)"; echo "$p"; }

# FLAC first, then FX. rbp must survive between the injections. Each hook self-guards via its marker, so a
# hook already installed this boot is skipped (never re-patched).
bad=0
for m in FLAC FX DEV TEMPO KEY ARTIST REC WAVE GATE JUMP AUX CRUSH WHITE; do
    eval "nm=\$${m}_SO off=\$${m}_OFF mk=\$MARK_$m"
    inject_one "$nm" "$off" "$mk" || bad=$((bad + 1))
    sleep 1
    NOW="$(alive)"
    if [ "$NOW" != "$PID" ]; then
        log "load: CRASH, rbp ended while $nm was loaded (was $PID, now '$NOW'). Switch the player off and on."; save_log
        exit 0
    fi
    # rbp stumbled over this file while opening it (the injector caught that): it still holds the lock of its
    # program loader, and the next mod would take rbp down. The player goes on with what it has.
    if grep -q 'dlopen.*CRASHED' $ERR 2>/dev/null; then log "load: stopped after $nm, the image is damaged"; bad=14; break; fi
done

if [ $bad = 14 ]; then : > $RAM/rx2mods.damaged; save_log; exit 0; fi
[ $bad = 0 ] && echo "$USB" > "$SRC"      # pulling this stick unloads every mod again
fps
[ -f $RAM/ui-fps.menu.installed ] || bad=$((bad + 1))
[ "$(alive)" = "$PID" ] || { save_log; exit 0; }
log "load: $((14 - bad)) of 14 mods loaded in $(($(up) - T0)) s"
if [ -f "$SRC" ]; then : > $RAM/rx2mods.ready   # now rbp reads the switches from RX2_MODS.txt on this stick (../shared-code/rx2settings.c)
else log "load: incomplete, the next insert tries the missing ones again"; save_log; fi
exit 0
