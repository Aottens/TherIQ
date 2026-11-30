# TherIQ — Stand

De overdracht, één scherm: wat nu waar is, wat de volgende stap is, wat op wie wacht. Geen geschiedenis: wat gebouwd
is staat in `BACKLOG.md`, waarom in `DECISIONS.md`. Herschrijven, nooit aanvullen. Maximaal 70 regels.

## Nu
- Fase 0, bewijs op devkits. Mijlpaal 31-12-2026: TherIQ regelt de Nefit via EMS, kamerunit aan de wand (ADR-008).
- De ketelunit draait op de Waveshare C6-Zero als Matter-thermostaat (endpoint 1, Off/Heat) met een nepsensor, en zit
  tegelijk in Apple Home en Home Assistant (multi-admin, R3 gehaald). R1 wordt gemeten in de run van TQ-29 (ADR-015).
- Host tests draaien in CI als job `host-tests` (CMake + CTest + `assert`, ADR-016). Pure logica staat in
  componenten onder `firmware/ketelunit/components/`, zonder IDF-includes; `firmware/host_tests/` test dezelfde bron.
- De EMS-keten staat er, alleen luisterend: UART1 (`ems_driver/ems_uart.cpp`, break-detectie, TX alleen hoog
  gehouden) → `ems_driver::EmsBoiler` (afbakenen op de break, tellers) → `ems_frame` → `ems_boiler` (`0x18`/`0x19`)
  → `boiler_api`-snapshot (ADR-020, ADR-023). `main` logt elke 10 s aanvoer, retour, modulatie, druk, status,
  servicecode en de tellers. Op de echte bus nog niet gedraaid: dat is de gate-3-run van TQ-14.
- De C6-Zero draait sinds 30-11 `0403b87` (opstartlog en lege `ems`-regels gecontroleerd), maar is daardoor uit
  Apple Home en HA: het merged image wiste de NVS. Opnieuw koppelen na de run.
- De kamerregeling staat er als pure logica: component `control` (hysterese en weekschema, ADR-021). Nog niet
  aangeroepen in `main`; dat doet TQ-24.
- HA draait op HA OS op een Raspberry Pi 4 (192.168.50.39) met de Matter-integratie.
- OpenTherm is geparkeerd tot nader order (ADR-019). TQ-16 t/m TQ-21 staan onder *Geparkeerd* in de backlog.
- De eigen ketel is beschreven in `docs/ketels/nefit-topline-compact-hrc25-cw4.md`, uit de logs in
  `docs/ketels/logs/`. Alleen EMS 1.0 (ADR-022). De RC20 (handmatige modus) schrijft elke minuut `0x1A`.
- EMS-ESP v3.9.1 met het BBQKees-bord hangt nog aan de service-jack, *EMS Tx Mode* Off: zendt niets.

## Volgende
De run van TQ-14 aan de ketel, met Aernout stap voor stap in de chat: `docs/tests/ems-driver-listen.md`.
- Eerst de EMS-ESP-waarden noteren als referentie, dan het BBQKees-bord naar de C6-Zero (RX GPIO 2, TX GPIO 3,
  VCC 3V3). Log via USB met de MacBook op de accu (ADR-023), daarna het bord terug naar EMS-ESP.
- `errors` ≈ 0 bewijst dat de break-afhandeling klopt; `polls` per minuut beantwoordt §1 van de ketelbeschrijving.
Daarna TQ-24 (lus sluiten, wacht ook op TQ-07); TQ-15 (schrijven) pas na Aernouts keuze hieronder.

Zodra de SHT45-breakout er is: TQ-07 (SHT45-driver) + TQ-31 (vendor- en productnaam) als één build die toch flasht.

## Wacht op Aernout
- **Run TQ-14** aan de ketel (checklist hierboven), daarna merge van het runbestand.
- **Waterdruk CV**: een radiator lekt (gaat eruit in februari, met de nieuwe douche). Warm 2,6 bar op zo 09:38,
  1,2 bar op ma 20:10: bijvullen vóór elke lange run, anders strandt de 48 u-run (TQ-25) op 2E. Manometer in de
  bijkeuken is onbetrouwbaar; `curl -s http://ems-esp.local/api/boiler` → `syspress`.
- Inkoop (`docs/FASE-0.md`, inkooplijst): bij HobbyElectronica de ESP32-C6 DevKit C 16 MB (HE1251), de rotary
  encoder, de 12 V-voeding en de step-down; bij BerryBase de SHT45 en het 2,9"-e-paper (WS-19408); bij TinyTronics de
  logic analyzer. E-paper en encoder eerst: zonder die twee kan TQ-27 niet beginnen.

## Geblokkeerd
- TQ-07: wacht op de SHT45-breakout. TQ-24: wacht op TQ-07 en de run van TQ-14.
- Gate van fase 0: R1 wacht op TQ-29 (kamerunit aan de wand).

## Aan Aernout te beslissen
- TQ-15 (aanvoersetpoint schrijven): de RC20 overschrijft `0x1A` elke minuut, ook met "geen vraag" (harde regel 3).
  Kiezen: RC20 van de bus tijdens de test, of een korte test tussen twee RC20-telegrammen met de RC20 als terugweg.
- IDEA-01 t/m IDEA-03 triëren: koppelvenster zonder reset, schema in NVS en bewerken, vorstbeveiliging in Uit.

## Goed om te weten
- Host tests lokaal (alleen `cmake` en een compiler, geen Docker), vanuit de repo-root:
  `cmake -S firmware/host_tests -B build/host && cmake --build build/host && ctest --test-dir build/host --output-on-failure`
  Een nieuwe test: testbestand in `firmware/host_tests/`, `add_executable` + `add_test(NAME TQ-nn_...)` erbij.
- Geen Docker op de Mac en weinig schijfruimte: de firmware bouwt in GitHub Actions. Flashen met de ESP Web Flasher of
  `uvx --from esptool==5.1.0 esptool --port /dev/cu.usbmodem101 write-flash 0x0 <bin>` (poort: `ls /dev/cu.usbmodem*`).
  Het CI-image is een merged bin: op 0x0 flashen wist ook de NVS (fabrics weg), met of zonder `erase-flash`.
- Zonder fabric adverteert het bord maar ~15 min via BLE na het opstarten; daarna eerst resetten, dan koppelen.
- BOOT 10 s = Matter-fabrieksreset met led-aftelling (ADR-014). Bord niet resetten zonder reden.
- Een extra controller koppelen: Apple Home → accessoire → Schakel koppelmodus in; die code in de andere app.
- QR-code lokaal: `uvx --from "qrcode[pil]==8.2" qr "MT:..." > qr.png`; niet de `QRCodeUrl` uit de log (website).
- De RC20 blijft op de EMS-bus als terugvaloptie tot WP0.8; daarna voedt de thermostaatkabel de kamerunit (ADR-018).
- EMS-ESP v3.9.1: *read-only mode* blokkeert schrijfopdrachten maar niet ruwe `send`-telegrammen (pas dicht in
  v3.10.0); *EMS Tx Mode* Off zendt helemaal niets.
- Lange log op de Mac: eerst `ipconfig getifaddr en0` = `192.168.50.75`, anders komt de syslog nergens aan.
  Logs: `python3 tools/ems_log_stats.py <log>`.
- Waveshare C6-Zero: flashen lukt niet? BOOT ingedrukt houden bij het insteken van USB. Led wil RGB-volgorde
  (`CONFIG_THERIQ_RGB_LED_ORDER_RGB=y`). Linker header: 5V, GND, 3V3, GPIO 0–5; rechts TX/RX (UART0), 14, 15, 18–22.
- Seriële console via USB: `matter onboardingcodes ble`, `matter config`, `matter esp attribute get 0x1 0x201 0x1c`.
- EMS-type-id's in TherIQ volgen EMS-ESP: EMS+-typebytes `01 A5` zijn type `0x02A5`. Neem id's uit EMS-ESP letterlijk.
