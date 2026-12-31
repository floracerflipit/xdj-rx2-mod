#!/bin/sh
# build-mods.sh — build the ptrace injector and the hook .so's (flac-playback, beat-fx-bass-dry,
# ui-fps-boost, dev-dashboard, tempo-bpm-snap, key-shift, artist-in-title, master-rec, 3band-waveform, gate-cue, beat-jump, aux-eq, bitcrush, white-mode), write each
# install function's offset into the autoexec.sh scripts, and build the stick images
# (all-mods-stick, flac-playback, ui-fps-boost: dist/autoexec.bin).
#
# Run from src/:  sh mods/build-mods.sh
# Every switch starts at stock. START_ON=1 in front of the command starts BEAT FX BASS DRY, TEMPO BPM SNAP,
# ARTIST IN TITLE (ON), BEAT JUMP (4-32) and MASTER REC (USB1+2) switched on. KEY SHIFT has 5 modes
# (OFF / CAMELOT / SEMITONE / SHIFT+CAMELOT / SHIFT+SEMITONE) and always starts at OFF.
# Needs the rx2-mods build image and build/sysroot/usr/local/pdj/aes256.key.
set -e
cd "$(dirname "$0")/.."
IMG=rx2-mods:latest
# shown in the log: the release and a hash of the sources
VERSION="v2.2 build $(cat mods/*/*.c mods/*/*.h mods/*/autoexec.sh | sed 's/OFF=0x[0-9a-f]*/OFF=/g' | shasum -a 256 | cut -c1-8)"

docker run --rm -e START_ON="$START_ON" -e VERSION="$VERSION" -v "$PWD":/work -w /work/mods "$IMG" sh -ec '
# rbp is ARMv7-A with VFPv3/NEON and the soft-float calling convention (readelf -A): build the
# same way, so float math (FLAC decode, the bass filter) uses the FPU instead of libgcc calls
F="-shared -fPIC -O2 -s -marm -march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp
   -Wall -Wno-misleading-indentation -nodefaultlibs
   -L/work/build/sysroot/lib -L/work/build/sysroot/usr/lib
   -Wl,-rpath-link,/work/build/sysroot/lib:/work/build/sysroot/usr/lib -l:libc.so.6 -l:libpthread.so.0 -lgcc"
if [ -n "$START_ON" ]; then F="$F -DRX2MM_START_ON"; fi
(cd flac-playback  && arm-linux-gnueabi-gcc -o flac_hook.so flac_hook.c drflac_impl.c drwav_impl.c -I. "-DRX2MM_VERSION=\"$VERSION\"" $F)
(cd beat-fx-bass-dry && arm-linux-gnueabi-gcc -o fx_lowband_hook.so fx_lowband_hook.c -I. $F)
(cd ui-fps-boost         && arm-linux-gnueabi-gcc -o uifps_menu.so uifps_menu.c $F)
(cd dev-dashboard  && arm-linux-gnueabi-gcc -o devdash_hook.so devdash_hook.c $F)
(cd tempo-bpm-snap     && arm-linux-gnueabi-gcc -o tempo_snap.so tempo_snap.c $F)
(cd key-shift      && arm-linux-gnueabi-gcc -o key_shift.so key_shift.c $F)
(cd artist-in-title    && arm-linux-gnueabi-gcc -o artist_name.so artist_name.c $F)
(cd master-rec       && arm-linux-gnueabi-gcc -o rec_both.so rec_both.c $F)
(cd 3band-waveform     && arm-linux-gnueabi-gcc -o wave_3band.so wave_3band.c $F)
(cd gate-cue       && arm-linux-gnueabi-gcc -o gate_cue.so gate_cue.c $F)
(cd beat-jump      && arm-linux-gnueabi-gcc -o beat_jump.so beat_jump.c $F)
(cd aux-eq         && arm-linux-gnueabi-gcc -o aux_eq.so aux_eq.c $F)
(cd bitcrush       && arm-linux-gnueabi-gcc -o bitcrush.so bitcrush.c $F)
(cd white-mode     && arm-linux-gnueabi-gcc -o white_mode.so white_mode.c $F)
# every function a hook calls must exist in the player'\''s old libraries, or its dlopen fails there
for l in /work/build/sysroot/lib/*.so*; do arm-linux-gnueabi-nm -D --defined-only $l 2>/dev/null || true; done | sed "s/.* //; s/@.*//" | sort -u > /tmp/have
for f in */*.so; do
  m=$(arm-linux-gnueabi-nm -D -u $f | sed -n "s/^ *U //p" | sed "s/@.*//" | sort -u | comm -23 - /tmp/have)
  [ -z "$m" ] || { echo "ERROR: $f needs what the player does not have: $m"; exit 1; }
done
# the ptrace injector: static, ELF ABI note lowered so the 3.0 kernel accepts it
arm-linux-gnueabi-gcc -static -O2 -o injector/inject injector/inject.c
python3 -I ../packaging-tools/abipatch.py injector/inject
off(){ arm-linux-gnueabi-nm -D --defined-only "$1" | awk -v s="$2" "\$3==s{print \"0x\" \$1}" | sed "s/0x0*/0x/"; }
echo "FLAC=$(off flac-playback/flac_hook.so flac_install)"   >  .offsets
echo "FX=$(off beat-fx-bass-dry/fx_lowband_hook.so fx_install)" >> .offsets
echo "UIFPS=$(off ui-fps-boost/uifps_menu.so uifps_install)"       >> .offsets
echo "DEV=$(off dev-dashboard/devdash_hook.so devdash_install)" >> .offsets
echo "TEMPO=$(off tempo-bpm-snap/tempo_snap.so temposnap_install)" >> .offsets
echo "KEY=$(off key-shift/key_shift.so keyshift_install)" >> .offsets
echo "ARTIST=$(off artist-in-title/artist_name.so artistname_install)" >> .offsets
echo "REC=$(off master-rec/rec_both.so recboth_install)" >> .offsets
echo "WAVE=$(off 3band-waveform/wave_3band.so wave3band_install)" >> .offsets
echo "GATE=$(off gate-cue/gate_cue.so gatecue_install)" >> .offsets
echo "JUMP=$(off beat-jump/beat_jump.so beatjump_install)" >> .offsets
echo "AUX=$(off aux-eq/aux_eq.so auxeq_install)" >> .offsets
echo "CRUSH=$(off bitcrush/bitcrush.so bitcrush_install)" >> .offsets
echo "WHITE=$(off white-mode/white_mode.so whitemode_install)" >> .offsets
'
. mods/.offsets; rm -f mods/.offsets
echo "install offsets: flac $FLAC, fx $FX, ui-fps-boost $UIFPS, dev $DEV, tempo $TEMPO, key $KEY, artist $ARTIST, rec $REC, wave $WAVE, gate $GATE, jump $JUMP, aux $AUX, crush $CRUSH, white $WHITE"

sub(){ sed -i.bak "$1" "$2" && rm -f "$2.bak"; }
for f in mods/flac-playback/autoexec.sh; do sub "s/^FXINSTALL_OFF=0x[0-9a-f]*/FXINSTALL_OFF=$FLAC/" $f; done
sub "s/FLAC_OFF=0x[0-9a-f]*/FLAC_OFF=$FLAC/; s/FX_OFF=0x[0-9a-f]*/FX_OFF=$FX/; s/DEV_OFF=0x[0-9a-f]*/DEV_OFF=$DEV/; s/TEMPO_OFF=0x[0-9a-f]*/TEMPO_OFF=$TEMPO/; s/KEY_OFF=0x[0-9a-f]*/KEY_OFF=$KEY/; s/ARTIST_OFF=0x[0-9a-f]*/ARTIST_OFF=$ARTIST/; s/REC_OFF=0x[0-9a-f]*/REC_OFF=$REC/; s/WAVE_OFF=0x[0-9a-f]*/WAVE_OFF=$WAVE/; s/GATE_OFF=0x[0-9a-f]*/GATE_OFF=$GATE/; s/JUMP_OFF=0x[0-9a-f]*/JUMP_OFF=$JUMP/; s/AUX_OFF=0x[0-9a-f]*/AUX_OFF=$AUX/; s/CRUSH_OFF=0x[0-9a-f]*/CRUSH_OFF=$CRUSH/; s/WHITE_OFF=0x[0-9a-f]*/WHITE_OFF=$WHITE/" mods/all-mods-stick/autoexec.sh
sub "s/^FXINSTALL_OFF=0x[0-9a-f]*/FXINSTALL_OFF=$FX/" mods/beat-fx-bass-dry/old-loaders/autoexec-hook-stage2.sh
sub "s|INSTALL_OFF=0x[0-9a-f]*|INSTALL_OFF=$UIFPS|" mods/ui-fps-boost/autoexec.sh

for m in flac-playback all-mods-stick ui-fps-boost; do mkdir -p mods/$m/staging mods/$m/dist; done
for m in flac-playback all-mods-stick ui-fps-boost; do cp mods/injector/inject mods/$m/staging/inject.bin; done
cp mods/flac-playback/autoexec.sh mods/flac-playback/flac_hook.so mods/flac-playback/staging/
cp mods/all-mods-stick/autoexec.sh mods/flac-playback/flac_hook.so mods/beat-fx-bass-dry/fx_lowband_hook.so \
   mods/all-mods-stick/staging/
cp mods/ui-fps-boost/autoexec.sh mods/ui-fps-boost/uifps_menu.so mods/ui-fps-boost/staging/
cp mods/ui-fps-boost/autoexec.sh mods/all-mods-stick/staging/uifps.sh       # all mods on the all-mods stick
cp mods/ui-fps-boost/uifps_menu.so mods/dev-dashboard/devdash_hook.so mods/tempo-bpm-snap/tempo_snap.so mods/key-shift/key_shift.so \
   mods/artist-in-title/artist_name.so mods/master-rec/rec_both.so mods/3band-waveform/wave_3band.so \
   mods/gate-cue/gate_cue.so mods/beat-jump/beat_jump.so mods/aux-eq/aux_eq.so mods/bitcrush/bitcrush.so mods/white-mode/white_mode.so \
   mods/all-mods-stick/staging/

for m in flac-playback all-mods-stick; do echo "$VERSION" > mods/$m/staging/version; done

docker run --rm -v "$PWD":/work -w /work "$IMG" sh -ec '
for m in all-mods-stick flac-playback ui-fps-boost; do
  python3 packaging-tools/mkautoexec.py build mods/$m/staging mods/$m/dist/autoexec.bin \
    --key build/sysroot/usr/local/pdj/aes256.key | tail -1
done'
shasum -a 256 mods/*/dist/autoexec.bin | grep -v beat-fx-bass-dry
