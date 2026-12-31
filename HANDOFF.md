# XDJ-RX2 Mods — technische Notizen

Stand: v2.3, Firmware **1.43**. Alle 14 Mods laufen auf einem Stick, getestet im Emulator und
am 31.12.2026 auf einem echten XDJ-RX2.

## Stand und offene Punkte (31.12.2026)
- **Aktuell ist v2.3.** Image `autoexec.bin`, SHA-256 beginnt mit `bd87b776`. Neu: der Schalter `KEEP MODS`
  ([Pull Request 5](https://github.com/floracerflipit/xdj-rx2-mod/pull/5)) und der Schriftzug `mods by floracerflipit`
  in der Titelzeile leerer Decks (`src/mods/shared-code/rx2mark.c`).
- **Offen:** [Pull Request 6](https://github.com/floracerflipit/xdj-rx2-mod/pull/6) (Tonarten der Zahl nach sortieren) und
  [Pull Request 7](https://github.com/floracerflipit/xdj-rx2-mod/pull/7) (KEY SHIFT mit Halbtönen und SHIFT).

## Regeln für Änderungen
- Nur RAM. Auf dem Stick nur an Ort und Stelle schreiben (Grund: „Gemerkte Schalter“ unten).
- Jeder Schalter startet auf OFF bzw. Original, und Stick ziehen stellt das Original vollständig wieder her.
- Sparsam mit CPU und RAM umgehen. Lasttests mit langen Titeln machen, die wirklich spielen; echte Werte liefert nur
  das Gerät.
- Nie veröffentlichen: AES-Schlüssel, entschlüsselte Pioneer-Dateien.

## Prinzip
- **RAM-only.** Nichts wird in den Flash, die Firmware oder die Einstellungen geschrieben. Die
  Mods schreiben nur in `/dev/shm`, in den Speicher des laufenden `rbp` und auf den Bildschirm,
  dazu auf den Stick: Schalter (`RX2_MODS.txt`) und bei `MOD LOGS` ON das Log (`RX2_LOGS/`). Stick ziehen oder Reboot ohne Stick = Originalzustand.
- **Kein `rbp`-Neustart.** Ein Neustart von `rbp` friert das Gerät ein (GPU/Display-Init läuft
  nur einmal beim Boot). Deshalb wird in den laufenden Prozess injiziert.
- **Recovery:** Hängt der Player, einmal aus- und einschalten.

## Liefermechanismus (Firmware-eigen)
USB-Insert → udev (`12-usb-memory-auto-mount.rules`) → `/root/pdj/decrypt_autoexec.sh` →
`autoexec.bin` per `losetup -e aes` entschlüsseln, ISO nach `/mnt/iso` mounten →
`./autoexec.sh <stick-pfad>` als root.
- `autoexec.bin` = ISO 9660 (Volume „UsbAuto“), AES-256-CBC pro 512-Byte-Sektor,
  IV = LE32(Sektor) + 12 Nullbytes. Packer: `src/packaging-tools/mkautoexec.py`.
- Den Schlüssel liefert dieses Repo **nicht** mit; er stammt aus der eigenen Firmware.

## Ablauf beim Einstecken (`mods/all-mods-stick/autoexec.sh`)
1. Wurde der Stick, der die Mods installiert hat, gerade gezogen: bis zu 30 s auf den Rückbau warten.
2. Steht `MOD LOGS = ON` in `RX2_MODS.txt`: ein neues Log in `/dev/shm/rx2mods.log` beginnen.
3. Sind alle Hook-Marker gesetzt (`/dev/shm/flac-fx-combo.*.installed`): nichts patchen, nur den FPS-Teil
   erneut ausführen. So ist ein zweiter Stick harmlos.
4. Sonst: Injector und Hook-`.so` nach `/dev/shm` kopieren und die dreizehn Hooks nacheinander injizieren.
   Zwischen den Schritten prüfen, ob `rbp` noch lebt. Stürzt das Laden einer beschädigten `.so` in `rbp` ab, hält es
   noch die Sperre seines Programmladers: dann nichts mehr laden, bis der Player neu startet.
5. Mountpunkt des Sticks nach `/dev/shm/rx2mods.src` schreiben, `uifps.sh` setzt den FPS-Schalter auf. Danach liest der
   Thread in `rbp` die Schalter aus `RX2_MODS.txt`.
6. Die Injector-Kopien werden am Ende gelöscht; die `.so` bleiben (von `rbp` gemappt).

## Injection (`mods/injector/inject.c`)
ptrace-Attach an `rbp` → alle Threads stoppen (`/proc/pid/task/*`) → im Ziel `dlopen()`
aufrufen (ABI-Selbsttest per `getpid()` vorher) → exportierte `*_install()` aufrufen →
detach. Zweiphasig:
- **Phase 1** (Konstruktor, Threads laufen): nur Trampoline allozieren, kein Code-Patch.
- **Phase 2** (`*_install()`, alle Threads gestoppt): 8-Byte-Prolog-Detours
  (`LDR PC,[PC,#-4]`) schreiben + `__clear_cache`. Ohne malloc/stdio, damit ein gestoppter
  Thread mit Lock nicht blockiert.

Exit-Codes: `0` installiert · `2` dlopen NULL · `10` ABI-Test fehlgeschlagen ·
`11` install fehlgeschlagen · sonst ptrace-Fehler.

Gebaut statisch, danach `packaging-tools/abipatch.py` (ELF-ABI-Note 3.2.0 → 2.6.16, sonst „kernel too
old“ auf dem 3.0-Kernel).

Beim Anhalten bekommen erst alle Threads ihr Stoppsignal, dann wird gewartet. Der Audio-Thread hat die
höchste Echtzeit-Priorität und kann Kern 2 sonst so belegen, dass ein Thread darunter nie anhält
(`mods/test-programs/stoporder.c` stellt das nach).

## Hooks (rbp 1.43)
Alle Adressen stehen in der Tabelle in `mods/all-mods-stick/README.md`, die Einzelheiten in
`mods/*/README.md`, die FLAC-Analyse in `mods/flac-playback/DESIGN.md`. Die Mods ändern getrennte Stellen.

## Registry, UTILITY-Schalter und Rückbau (`mods/shared-code/`)
Registry `/dev/shm/rx2mods.reg` (Magic „RXM6“, eine Speicherseite): bis 16 Schalter und ein Patch-Log mit 96
Plätzen (69 belegt).
- `rx2modmenu.c`: Jeder Hook meldet sich mit `rx2mod_register(name, default)` an, bei mehr als zwei Stufen mit
  `rx2mod_register_opts`. Die Einträge erscheinen am Ende der UTILITY-Liste.
  Alle Schalter starten auf Original; mit `START_ON=1 sh mods/build-mods.sh` starten fünf davon eingeschaltet
  (`RX2MM_START`).
- `rx2reg.c`: Vor jeder Änderung kommt das Originalwort ins Patch-Log. Ein Thread in `rbp` sieht alle 2 s in
  `/proc/mounts` nach dem Stick. Ist er weg, schaltet er alle Mods aus, hält `rbp` kurz an und schreibt
  alle Originalwörter zurück.
- Nach dem Wechsel auf eine neue Version einmal neu starten: Der Rückbau-Thread der alten Version kennt die
  Marker neuer Mods nicht. Geänderte Mods lädt der Loader trotzdem frisch (unter eigenem Namen). Im Log nennt die Zeile
  `insert:` dann die richtige Version, die Zeile `switched on:` noch die alte.

## Dashboard-Zeichnung
`DS_HW_UpdateScreen` blittet Layer und Fenster in einen DirectFB-Back-Buffer (800×480 RGB16,
Pitch 1600) und kopiert ihn per `Flip` auf `/dev/fb0`. Direkt in den Framebuffer zu zeichnen
flackert, weil der nächste Flip es überschreibt. Daher: vor jedem Update das Panel per
`Lock`/`Unlock` in den Back-Buffer kopieren und die Blits so aufteilen, dass sie das Panel
aussparen. Der Panel-Puffer wird nur angelegt, solange das Dashboard offen ist; die Werte
werden einmal pro Sekunde neu berechnet.

## White Mode (`mods/white-mode/`)
Ein Detour am `Flip`-Aufruf (`0x16ceac`) rechnet das geänderte Rechteck mit NEON in helle Farben um und schreibt es direkt
nach `/dev/fb0`. Der Back-Buffer von `rbp` bleibt im Original, deshalb genügt zum Ausschalten der nächste Flip. Mittlere Töne
werden zusätzlich abgedunkelt, sonst ist graue Schrift auf Weiß zu blass.

WHITE MODE läuft nur mit den originalen 20 fps: Ist er an, setzt `rx2mm_rule` (`shared-code/rx2reg.c`) UI FPS BOOST auf OFF, und die Zeile
in UTILITY ist grau. Beides zusammen lastete Kern 1 zeitweise voll aus. `gui_task` (Priorität 24) hat Vorrang vor den
Datenbank-Threads (15 bis 21), deshalb blieben Listen bei „Wait“ und Titel bei „Now Loading“.

## Messwerte echte Hardware
v2.2-Vorabstand mit WHITE MODE (30.12.2026, 64 min am Stück, kein Absturz, Hänger oder `DROPOUT`): 4,2 bis 4,9 ms je Bild. Kern 1
im Schnitt 45 bis 54 % ohne FPS-Boost; mit `UI FPS BOOST` 30 waren es 71 bis 84 % (Spitzen 99 %), ohne WHITE MODE dort 60 bis
61 %. Kern 2 höchstens 37 % (Spitze 49 %), Chip nach einer Stunde 45 °C.

Frühere Fassung mit neun Mods, Dashboard-Log: Kern 1 (UI) 58 % (Spitze 67 %) bei `UI FPS BOOST` OFF, 67–68 % (Spitze
70 %) bei 40 und 50; Kern 2 (Audio) 43–49 %; Chip 31–36 °C. Der FPS-Boost ist auf Kern 1 der größte Posten.

## Build
`sh mods/build-mods.sh` aus `src/` (Docker-Image `rx2-mods:latest`, Sysroot
aus der eigenen Firmware unter `build/sysroot/`, Schlüssel unter
`build/sysroot/usr/local/pdj/aes256.key`). Baut Injector und Hooks, trägt die
`*_install()`-Offsets in die Loader ein und packt die Images. Der Injector ist reproduzierbar:
`inject.c` ergibt Byte für Byte das ausgelieferte `inject.bin`. Das Image selbst bekommt bei
jedem Build eine andere Prüfsumme (Zeitstempel im ISO), der Inhalt bleibt gleich.

Tests ohne Gerät, aus `src/`: `sh mods/test-programs/settingstest.sh` (gemerkte Schalter, 270 Prüfungen) und
`sh mods/test-programs/diagtest.sh` (Log, 585 Prüfungen), dazu `whitetest.sh` (Farben von WHITE MODE) und `crushtest.sh` (Klang
von BITCRUSH) im selben Ordner.

## Gemerkte Schalter (`shared-code/rx2settings.c`)
`RX2_MODS.txt` hat immer 1536 Bytes (24 Zeilen zu 64) und wird **an Ort und Stelle** überschrieben, nie umbenannt,
gekürzt oder gelöscht. Grund: Der Kernel 3.0 schreibt FAT-Verzeichniseinträge bis zu 30 s verspätet. „Neue Datei
schreiben und umbenennen“ hinterließ nach dem Ziehen einen Eintrag auf freigegebene Cluster.

## Log (`shared-code/rx2log.h`, `rx2diag.c`)
- Alle Mods und `autoexec.sh` schreiben Zeilen `[Sekunden] Text` in `/dev/shm/rx2mods.log`, aber nur, solange
  `/dev/shm/rx2mods.logs` existiert (Schalter `MOD LOGS`). Der Thread in `rbp` überträgt sie alle 2 s nach
  `RX2_LOGS/RX2_LOG.txt` (immer 64 KB, ebenfalls an Ort und Stelle).
- Der Absturz-Handler (SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT) notiert Thread, Adresse, Aufrufer und Register, wartet
  höchstens 3 s auf die Übertragung und lässt `rbp` dann wie im Original abstürzen.
- Als Hänger gilt, wenn Anzeige-, Tasten- oder Audio-Thread 6 s lang nicht mehr lief. Tonaussetzer kommen aus `avail_max` von ALSA.
- glibc 2.13 auf dem Player exportiert weder `fstat` noch `clock_gettime`. `build-mods.sh` prüft deshalb jedes
  Symbol der Hooks gegen die Bibliotheken des Players.
- Das veröffentlichte v2.3 meldet sich im Log als `v2.3 build 7d81dbd4` (v2.2: `30957dc6`). Ein eigener Build hat eine andere Kennung.
