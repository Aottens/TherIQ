# TherIQ — Backlog

Elke taak is één zin met een controleerbaar done-criterium. Grootte: S ≤ 2 u, M ≤ halve dag, L ≤ dag, XL = opsplitsen.
Status (eerste woord van de cel): `todo` · `doing` · `done` · `gate3` · `blocked`, details erachter.

- **Gemerged = klaar**: de PR zet zijn eigen rij op `done (datum, #PR)`. Geen status `review`.
- `gate3: <checklist>` = gemerged, alleen Aernouts run op hardware of de echte ketel ontbreekt nog; het pad bestaat.
- Een open punt uit een run wordt een eigen rij of IDEA in dezelfde PR, nooit een opmerking in een `done`-cel.
- Taken op de echte ketel die schrijven, zijn altijd gate 3 en vragen per test akkoord plus een beschreven terugweg.

**Builds** (een build = één sessie, één branch, één PR; zie CLAUDE.md):
Build A: TQ-04 + TQ-05 (klaar, #1 en #2).
Build B: TQ-03 + TQ-12 (klaar, #6).
Build C: TQ-09 (klaar, #17; run aan de ketel 2026-11-28/29).
Build D: TQ-11 (klaar, #14).
Build E: TQ-22 + TQ-23 (klaar, #16).
Build F: TQ-10 (klaar, #18).
Build G: TQ-32 (klaar, #19).
Build H: TQ-14 (gate 3, #20).

## Fase 0 — bewijs op devkits

| Id | Taak (één zin, controleerbaar) | WP / eis | Grootte | Status |
| --- | --- | --- | --- | --- |
| TQ-01 | CI bouwt een lege Matter-app voor esp32c6 groen met de vastgepinde toolchain. | WP0.1 | S | done (2026-11-18) |
| TQ-02 | De CI-build draait geflasht op een C6-devkit; de log toont `TherIQ boiler unit started` en de koppelcodes. | WP0.1 | S | done (2026-11-18, run `docs/tests/runs/2026-11-18-TQ-02.md`) |
| TQ-03 | Host-side unit tests (pure logica, zonder ESP-IDF) draaien in CI als eigen job; één voorbeeldtest faalt aantoonbaar als de logica breekt. | conventie | S | done (2026-11-23, #6; ADR-016) |
| TQ-04 | Matter-endpoint Thermostat (Heat/Off, setpoint, kamertemperatuur) met nepsensor (langzame sinus), waarde gezet vóór `esp_matter::start`; build groen. | WP0.2 | M | done (2026-11-18, #1; run `docs/tests/runs/2026-11-18-TQ-04-05.md`) |
| TQ-05 | BOOT-knop 10 s ingedrukt wist fabrics en wifi; de RGB-led laat het aftellen zien. | WP0.2 | S | done (2026-11-18, #1; run `docs/tests/runs/2026-11-18-TQ-04-05.md`) |
| TQ-06 | Koppelen in Apple Home, daarna multi-admin in HA; setpoint wijzigen staat binnen 2 s in de andere app (R3); met WAN-kabel uit blijft alles werken (R1). | WP0.2, R1, R3 | S | done (2026-11-23, #5; runs `docs/tests/runs/2026-11-19-TQ-06-apple.md`, `2026-11-23-TQ-06.md`); R1 verschoven naar TQ-29 (ADR-015) |
| TQ-07 | SHT45-driver (I²C, CRC-controle, middeling) levert temperatuur en RV aan het Matter-endpoint; CRC en filter hebben host tests. | WP0.3 | M | todo |
| TQ-08 | Temperatuur in Apple Home en HA wijkt < 0,3 °C af van een referentiethermometer naast de sensor. | WP0.3 | S | todo |
| TQ-09 | BBQKees-interfacebord met EMS-ESP op een klassieke ESP32 hangt alleen lezend aan de ketel; ruwe buslog van ≥ 24 u staat in `docs/ketels/logs/`. | WP0.4 | M | done (2026-11-29, #17; run `docs/tests/runs/2026-11-28-TQ-09.md`; ADR-017) |
| TQ-10 | `docs/ketels/nefit-topline-compact-hrc25-cw4.md` beschrijft lees-/schrijfwaarden, pollritme en antwoordtijden uit de log. | WP0.4 | S | done (2026-11-29, #18; ADR-022) |
| TQ-11 | Ketel-API (`boiler_api`) als C++-interface met ADR: setpoint, CV aan/uit, status, modulatie, aanvoer/retour, druk, buiten, storing. | WP0.5 | S | done (2026-11-25, #14; ADR-020) |
| TQ-12 | EMS-frame encode/decode en CRC met host tests (protocolkennis uit EMS-ESP, bronvermelding en NOTICE). | WP0.5 | M | done (2026-11-23, #6) |
| TQ-13 | EMS-interface voor de C6 gekozen en besteld. | WP0.5 | S | done (2026-11-18, ADR-013) |
| TQ-14 | EMS-driver op de C6-Zero (UART 9600, break-detectie, alleen luisteren zonder Tx) voedt `ems_boiler` en leest aanvoer, retour en modulatie van de eigen ketel; gate3-checklist. | WP0.5 | M | gate3: `docs/tests/ems-driver-listen.md` (#20; ADR-023) |
| TQ-15 | Na akkoord schrijft de firmware een aanvoersetpoint en volgt de ketel dat aantoonbaar (log); terugweg beschreven. | WP0.5 | M | todo |
| TQ-22 | Aan/uit-regelaar met hysterese als pure logica met host tests. | WP0.8 | S | done (2026-11-26, #16; ADR-021) |
| TQ-23 | Weekschema op het apparaat (minimaal nachtverlaging); handmatige wijziging geldt tot het volgende schakelmoment; host tests. | WP0.8 | M | done (2026-11-26, #16; ADR-021) |
| TQ-24 | Lus gesloten: Matter-setpoint en SHT45 sturen via de ketel-API de ketel aan/uit. | WP0.8 | M | todo |
| TQ-25 | Na akkoord 48 u stoken op de eigen ketel zonder ingrijpen, met log; bediening vanuit Apple Home én HA. | WP0.8 | S | todo |
| TQ-26 | Voeding en verbinding van het kamerunit-prototype beslist (ADR). | WP0.9 | S | done (2026-11-23, #9; ADR-018) |
| TQ-27 | E-paper en draaiknop op de Waveshare C6-Zero tonen kamertemperatuur en setpoint; draaien wijzigt het setpoint. | WP0.9 | M | todo |
| TQ-28 | Prototypebehuizing in Fusion (STEP en STL in de repo, PETG/ASA) geprint en passend om de elektronica. | WP0.9 | M | todo |
| TQ-29 | Prototype hangt aan de wand; een setpoint via de knop staat binnen 2 s in Apple Home en HA; met de WAN-kabel uit blijft dat werken, ook tussen Apple Home en HA (R1, ADR-015; sectie R1 van `docs/tests/matter-pairing.md`). | WP0.9, R1 | S | todo |
| TQ-30 | Home Assistant draait met de Matter-integratie (Matter Server) en IPv6 aan op de netwerkinterface, in hetzelfde netwerk als de ketelunit. | WP0.2, R3 | S | done (2026-11-23, HA OS op RPi 4; run `docs/tests/runs/2026-11-23-TQ-06.md`) |
| TQ-31 | Basic Information toont TherIQ als vendor- en productnaam en een echte hardwareversie in plaats van `TEST_VENDOR`/`TEST_PRODUCT`/`TEST_VERSION`; zichtbaar in HA. | WP0.2 | S | todo |
| TQ-32 | Component `ems_boiler` decodeert de broadcasts `0x18` (UBAMonitorFast) en `0x19` (UBAMonitorSlow) van de ketel naar `boiler_api::State`; host tests op de vectoren uit de ketelbeschrijving §8 en op het storingstelegram 2E. | WP0.5 | M | done (2026-11-30, #19) |

## Geparkeerd: OpenTherm (ADR-019)

Tot nader order niet plannen. Komt OpenTherm terug, dan gaan deze rijen terug naar fase 0 of 1.

| Id | Taak (één zin, controleerbaar) | WP / eis | Grootte | Status |
| --- | --- | --- | --- | --- |
| TQ-16 | OpenTherm-frame encode/decode en pariteit met host tests. | WP0.6 | S | blocked: geparkeerd (ADR-019) |
| TQ-17 | `firmware/ketelsim` gedraagt zich als OT-ketel met instelbaar gedrag (ID's, storing, traag, geen antwoord). | WP0.6 | L | blocked: geparkeerd (ADR-019) |
| TQ-18 | OT-master via RMT achter de ketel-API wisselt alle ID's uit SPEC §4 uit met de simulator. | WP0.6 | L | blocked: geparkeerd (ADR-019) |
| TQ-19 | "Unknown data-ID" wordt onthouden; een testscript draait alle simulatorscenario's automatisch. | WP0.6 | M | blocked: geparkeerd (ADR-019) |
| TQ-20 | Met de MCU in reset staat de OT-lijn gemeten in de rusttoestand. | WP0.6 | S | blocked: geparkeerd (ADR-019) |
| TQ-21 | (optioneel) Minimale OT-berichtenset werkt via de EMS-OT-converter; verschillen staan in de ketellijst. | WP0.7 | L | blocked: geparkeerd (ADR-019) |
