# Nefit TopLine Compact HRC 25/CW4: busgedrag en waarden

Wat de eigen ketel op de EMS-bus zegt, hoe vaak, en wat de thermostaat terugschrijft (TQ-10, WP0.4). Basis voor de
EMS-driver (TQ-14) en voor het schrijven van een aanvoersetpoint (TQ-15, alleen met akkoord van Aernout).

**Bronnen**, alle in `docs/ketels/logs/` (formaat: `README.md` daar):

| Log | Wat | Duur |
| --- | --- | --- |
| `2026-11-28-txoff.log.gz` | Meeluisteren, EMS-ESP zendt niets: alleen ketel en thermostaat | 2026-11-28 09:31 – 11-29 09:33 (24 u) |
| `2026-11-29-readonly.log.gz` | EMS-ESP (adres `0x49`) stelt leesvragen, schrijft niets | 2026-11-29 09:34 – 10:55 (1 u 21 min) |
| `2026-11-29-values.txt` | `show devices` en `show values` uit de EMS-ESP-console, ter controle van de decodering | momentopname |

**Type-id's en offsets** komen uit EMS-ESP v3.9.1 (GPL-3.0, <https://github.com/emsesp/EMS-ESP32>, tag `v3.9.1`:
`src/devices/boiler.cpp`, `src/devices/thermostat.cpp`, `src/core/emsesp.cpp`), net als bij `ems_frame` (NOTICE). Elke
decodering hieronder is nagerekend tegen `2026-11-29-values.txt` (zie *Testvectoren*).

**Tijden**: intervallen en antwoordtijden komen uit het uptime-veld van EMS-ESP (ms-resolutie). Kloktijden in de tekst
zijn die van de Mac (eerste kolom van de log). Let op: de tijd in `values.txt` en in de syslog-kop is die van EMS-ESP,
die de klok van de thermostaat overneemt; die loopt ~63 s vóór op de Mac (thermostaat 09:39:32 bij Mac 09:38:28).

## Hoe je een telegram leest

Een EMS 1.0-telegram is `afzender ontvanger type offset data… CRC`. **Offset** is de positie van de eerste databyte
binnen het hele "register" van dat type; staat hij op `00`, dan is databyte 0 ook positie 0. Alle offsets in de
tabellen hieronder tellen vanaf de eerste databyte, zoals EMS-ESP ze noemt. Een ontvanger met de hoogste bit aan
(`0x88` = `0x08` + `0x80`) is een leesvraag; de data is dan één byte: hoeveel bytes gevraagd worden.

```
08 00 18 00 50 02 8D 55 55 09 01 25 …  1B
│  │  │  │  └ data[0] = 0x50 = 80 °C gevraagde aanvoer, data[1..2] = 0x028D = 653 → 65,3 °C aanvoer, …
│  │  │  └ offset 0
│  │  └ type 0x18 (UBAMonitorFast)
│  └ ontvanger 0x00 = iedereen (broadcast)
└ afzender 0x08 = ketel
```

Twee bytes zijn big-endian (hoge byte eerst). `0x8000` (16 bit) of `0x80`/`0xFF` (8 bit) betekent "geen sensor".

## 1. Apparaten op de bus

| Adres | Apparaat | Product-id | Versie | Rol |
| --- | --- | --- | --- | --- |
| `0x08` | Ketel: Topline, regelautomaat GB162 (UBA) | 115 | 03.06 | Busmaster: pollt de andere adressen, zendt elke 10 en 60 s zijn waarden rond |
| `0x09` | BC10, het bedieningspaneel in de ketel | 114 | 01.03 | Zegt uit zichzelf niets; antwoordt alleen op een versievraag |
| `0x17` | Thermostaat RC20 (Moduline 300) | 77 | 03.03 | De huidige regelaar: schrijft elke minuut aanvoer en vermogen naar de ketel |
| `0x49` | EMS-ESP (alleen in de read-only log) | – | – | Stelt leesvragen |

Bron: antwoord op type `0x02` (versie), bijvoorbeeld `08 49 02 00 73 03 06 …` = product 0x73 = 115, versie 03.06.
De ketel zendt elke minuut type `0x07`: een bitmasker van de actieve adressen (`03 80 00 …`: bits voor 0x08, 0x09 en
0x17; in de read-only log komt `02` op positie 8 erbij = 0x49).

**Niet in de log**: de pollbyte waarmee de ketel elk adres de beurt geeft, en de één-byte-bevestigingen van
schrijfopdrachten. EMS-ESP logt pas vanaf vijf bytes. Hoe vaak de ketel pollt, meet TQ-14 met de logic analyzer.

## 2. Telegramtypes en ritme

24 u meeluisteren (`2026-11-28-txoff.log.gz`), mediaan- en p90-interval:

| Afzender → ontvanger | Type | Naam (EMS-ESP) | Aantal | Mediaan | p90 | Lengte | Betekenis |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0x08 → alle | `0x18` | UBAMonitorFast | 12042 | 9,8 s | 10,6 s | 30 | Aanvoer, retour, vermogen, status, druk, servicecode. Elke 10 s, plus extra telegrammen bij een wijziging (~40 % van de intervallen < 8,5 s) |
| 0x08 → alle | `0x34` | UBAMonitorWW | 8668 | 10,0 s | 10,4 s | 22 | Warm water: temperatuur, tapdebiet, vlaggen |
| 0x08 → alle | `0x19` | UBAMonitorSlow | 1446 | 59,8 s | 59,8 s | 32 | Keteltemperatuur, pompmodulatie, tellers |
| 0x08 → alle | `0x1C` | UBAMaintenanceStatus | 1452 | 59,8 s | 59,9 s | 16 | Onderhoudsmelding (H-code) |
| 0x08 → alle | `0x07` | UBADevices | 1446 | 59,8 s | 59,9 s | 18 | Welke adressen actief zijn |
| 0x17 → 0x08 | `0x1A` | UBASetPoints | 1436 | 60,1 s | 60,4 s | 9 | **Schrijfopdracht**: gevraagde aanvoer en vermogen (§4) |
| 0x17 → 0x08 | `0x35` | UBAFlags | 1434 | 60,1 s | 60,3 s | 7 | **Schrijfopdracht**: altijd `11 00` (§4) |
| 0x17 → alle | `0x06` | RCTime | 1434 | 60,3 s | 60,4 s | 18 | Datum en tijd van de thermostaat |
| 0x17 → alle | `0x91` | RC20Monitor | 1432 | 60,3 s | 60,4 s | 19 | Kamersetpoint en kamertemperatuur |
| 0x17 → alle | `0xA3` | RCOutdoorTemp | 1434 | 60,3 s | 60,4 s | 8 | Altijd `00 00 00`: geen buitenvoeler |
| 0x17 → alle | `0xA2` | RCError | 360 | 240,3 s | 240,5 s | 18 | Storing van de thermostaat; alles `00` |
| 0x17 → alle | `0xA8` | RC20Set (offset `0x1D`) | 2 | – | – | 6 | Handmatige temperatuur gewijzigd aan de thermostaat (§7) |
| 0x17 → 0x08 (lees) | `0x1C` | UBAMaintenanceStatus | 3 | – | – | 6 | De thermostaat leest de onderhoudsmelding, net nadat die verschijnt (12:33–12:36) |

De ketel zendt **alleen EMS 1.0-types**; geen enkel EMS+-telegram (typebyte `FF`) in 24 u. Intervallen van ~20 s
(enkele tientallen) zijn verloren UDP-pakketten (81 in fase 1), geen gedrag van de ketel.

Wat dit voor TQ-14 betekent: aanvoer en retour zijn elke 10 s vers, pompmodulatie en keteltemperatuur elke minuut.
Een waarde die ouder is dan zo'n 30 s (`0x18`) of 3 min (`0x19`) betekent dat de bus weg is, niet dat de ketel traag is.

## 3. Velden die TQ-14 nodig heeft

### `0x18` UBAMonitorFast (ketel → alle, elke 10 s)

| Offset | Grootte | Inhoud | Schaal | Voorbeeld (§8) |
| --- | --- | --- | --- | --- |
| 0 | u8 | Gevraagde aanvoer: wat de ketel nu als doel gebruikt (selFlowTemp) | °C | 80 |
| 1 | u16 | **Aanvoertemperatuur** (curFlowTemp) | ×0,1 °C | 653 → 65,3 |
| 3 | u8 | Gekozen max. brandervermogen (selBurnPow) | % | 85 |
| 4 | u8 | **Actueel brandervermogen = modulatie** (curBurnPow) | % | 85 |
| 5 | u8 | Statusbits (boilerState): bit 0 CV-vraag, 1 warm water, 3 vlam, 5 vergrendelende storing, 6 blokkerende storing, 7 onderhoud | bits | `09` = CV + vlam |
| 7 | u8 | Bits: 0 gas, 2 ventilator, 3 ontsteking, 5 CV-pomp, 6 driewegklep op warm water, 7 circulatiepomp | bits | `25` = gas, ventilator, pomp |
| 9 | u16 | Temperatuur warmwatervoorraad (wwStorageTemp1) | ×0,1 °C | 0x0203 → 51,5 |
| 11 | u16 | Tweede ketelvoeler (wwStorageTemp2) | – | `80 00`: niet aanwezig |
| 13 | u16 | **Retourtemperatuur** (retTemp) | ×0,1 °C | 525 → 52,5 |
| 15 | u16 | Vlamstroom (flameCurr) | ×0,1 µA | 368 → 36,8 |
| 17 | u8 | **Waterdruk** (sysPress); `FF` = geen sensor | ×0,1 bar | 25 → 2,5 |
| 18–19 | 2× ASCII | **Servicecode** zoals op het display | tekst | `2D 48` = "-H" |
| 20 | u16 | Servicecode-nummer | – | 200 |

Afgeleid, zoals EMS-ESP het doet (`Boiler::check_active`): **CV actief** = bits 0 en 3 van offset 5 allebei aan
(`& 0x09 == 0x09`); **warm water actief** = bits 1 en 3 (`& 0x0A == 0x0A`). **Vlam** = bit 3.

Wat de statusbits op deze ketel echt doen (uit de 24 u): `09` CV met vlam, `0A` warm water met vlam, `80` stand-by,
`81` CV-vraag zonder vlam, `C0` blokkerende storing. **Bit 7** ("onderhoud" volgens EMS-ESP) staat hier precies aan
wanneer `0x1C` de melding H07 geeft: lage waterdruk (§7). Voor TQ-14: bit 7 is een waarschuwing, geen storing.

### Servicecodes die in 24 u voorkwamen

De betekenis komt uit de servicecodelijst van de GB162-regelautomaat (Buderus), niet uit EMS-ESP; nog te controleren
in de handleiding van de HRC 25/CW4.

| Code | Nr. | Betekenis | Minuten in 24 u (één monster per minuut) |
| --- | --- | --- | --- |
| `-H` | 200 | CV-bedrijf | 796 |
| `=H` | 201 | Warmwaterbedrijf | 67 |
| `0H` | 203 | Stand-by, geen vraag | 114 |
| `0E` | 265 | Wacht: gevraagd vermogen lager dan het minimum van de ketel | 64 |
| `0A`, `0C`, `0L`, `0Y` | 305, 283, 284, 204 | Pendelblokkering, branderstart, gasklep open/ontsteking, aanvoer hoger dan gevraagd | 3 (vaak korter dan een minuut) |
| `2E` | 207 | **Waterdruk te laag: vergrendeld** | 398 (01:55–08:32) |

`0E` komt alleen voor als de thermostaat 22 % vermogen of minder vraagt (niet elke keer); het minimum van de ketel is
21 % (type `0x04`, §9). Voor TQ-14: **storing** (`State::fault`) = bit 5 of 6 van offset 5, met de servicecode erbij. Een code
alleen is geen storing: `-H`, `=H`, `0H`, `0E` zijn normaal bedrijf (ADR-020).

### `0x19` UBAMonitorSlow (ketel → alle, elke minuut)

| Offset | Grootte | Inhoud | Schaal | Voorbeeld |
| --- | --- | --- | --- | --- |
| 0 | s16 | **Buitentemperatuur** | ×0,1 °C | `80 00`: **geen buitenvoeler** → `outdoor_c` = `kUnsupported` |
| 2 | u16 | Keteltemperatuur (boilTemp) | ×0,1 °C | 628 → 62,8 |
| 4 | u16 | Rookgastemperatuur | ×0,1 °C | `80 00`: niet aanwezig |
| 9 | u8 | Modulatie CV-pomp (heatingPumpMod) | % | 90 |
| 10 | u24 | Branderstarts | – | 181054 |
| 13 | u24 | Branderuren | minuten | 1600719 = 1111 d 14 u 39 min |
| 19 | u24 | Uren CV | minuten | – |
| 22 | u24 | Starts CV | – | 53345 |

### `0x34` UBAMonitorWW (ketel → alle, elke 10 s)

| Offset | Grootte | Inhoud | Schaal | Voorbeeld |
| --- | --- | --- | --- | --- |
| 0 | u8 | Ingestelde warmwatertemperatuur | °C | 60 |
| 1 | u16 | **Warmwatertemperatuur** (wwCurTemp) | ×0,1 °C | 515 → 51,5 |
| 5 | u8 | Bits: 1 eenmalig laden, 2 desinfectie, 3 laden, 4 naladen, 5 temperatuur ok, 6 actief | bits | `21` |
| 8 | u8 | Soort warmwater: 3 = voorraad (buffer) | – | 3 |
| 9 | u8 | **Tapdebiet** | ×0,1 l/min | 0; douche: 26–30 → 2,6–3,0 l/min |
| 10 | u24 | Warmwateruren | minuten | 185236 = 128 d 15 u 16 min |
| 13 | u24 | Warmwaterstarts | – | 127709 |

Het tapdebiet van 2,6–3,0 l/min tijdens de douche is laag; de schaal ×0,1 is die van EMS-ESP. Of dat klopt, kan
Aernout nagaan met een emmer en een stopwatch; voor de regeling maakt het niet uit (warm water herken je aan bit 1 van
`0x18` offset 5).

### `0x1C` UBAMaintenanceStatus (ketel → alle, elke minuut)

Offset 5 = onderhoudsmelding als getal: `00` → "H00" (geen), `07` → **"H07", waterdruk laag**. Op 2026-11-28 stond H07
aan bij een druk van 0,7–0,8 bar en ging uit bij ~0,9 bar (§7). Offsets 0–4 en 7 zijn niet bekend in EMS-ESP; offset 7
is `40` zolang H07 aan staat.

### `0x10` en `0x11` UBAErrorMessage (alleen op leesvraag)

Het storingsgeheugen. Data: code (2× ASCII), nummer (u16), jaar (+2000, bit 7 = klok geldig), maand, uur, dag, minuut,
duur (u16, minuten). In de read-only log:

- `0x10`: `36 41 00 E3 97 04 10 13 11 00 00` → 6A (227) op 19-04-2023 16:17: geen vlam bij ontsteking.
- `0x11`: `32 45 00 CF 9A 0B 01 1D 37 00 00` → **2E (207) op 29-11-2026 01:55**, dezelfde als `lastcode` in
  `values.txt`.

### Afbeelding op de ketel-API (`boiler_api::State`)

| Veld | Bron | Ververst |
| --- | --- | --- |
| `flow_c` | `0x18` offset 1 | 10 s |
| `return_c` | `0x18` offset 13 | 10 s |
| `modulation_pct` | `0x18` offset 4 | 10 s |
| `pressure_bar` | `0x18` offset 17 | 10 s |
| `burner_on` | `0x18` offset 5 bit 3 | 10 s |
| `heating_active` | `0x18` offset 5 `& 0x09 == 0x09` | 10 s |
| `fault`, `fault_code` | `0x18` offset 5 bit 5/6, offset 18–20 | 10 s |
| `outdoor_c` | `0x19` offset 0 = `0x8000` → `kUnsupported` | 60 s |

Niet in de API, wel nuttig voor de web-UI later: warmwatertemperatuur en tapdebiet (`0x34`), H-melding (`0x1C`).

## 4. Wat de thermostaat naar de ketel schrijft

De RC20 schrijft elke 60 s twee telegrammen naar de ketel. Dit is het voorbeeld voor TQ-15.

### `0x1A` UBASetPoints: aanvoer en vermogen

```
17 08 1A 00 5A 64 00 00 51
│  │  │  │  │  │  │  │  └ CRC
│  │  │  │  │  │  │  └ data[3] = 0x00 (altijd 0)
│  │  │  │  │  │  └ data[2] = pompmodulatie 0 (altijd 0: de ketel kiest zelf)
│  │  │  │  │  └ data[1] = gevraagd vermogen 0x64 = 100 %
│  │  │  │  └ data[0] = gevraagde aanvoer 0x5A = 90 °C
│  │  │  └ offset 0
│  │  └ type 0x1A
│  └ ontvanger 0x08 = ketel (geen broadcast, geen leesvraag: een schrijfopdracht)
└ afzender 0x17 = thermostaat
```

Wat de RC20 in 24 u schreef: **geen vraag** `00 00 00 00` (512×), en anders **altijd 90 °C** met een vermogen tussen
12 en 100 %. De RC20 regelt dus op **vermogen**, niet op aanvoertemperatuur: 90 °C is een plafond, het
vermogenspercentage is de eigenlijke stuurwaarde. Hetzelfde getal staat in zijn eigen broadcast `0x91` op offset 8
(vermogen) en 9 (aanvoer).

**Wat de ketel ermee doet** (harde regel 4: de ketel beperkt zelf):

- Aanvoer: `0x18` offset 0 wordt min(90, 80) = **80 °C**, het maximum dat in de ketel staat (`0x16` offset 1 = 80).
- Vermogen: `0x18` offset 3 wordt min(gevraagd, **85 %**), het maximum uit `0x16` offset 2.
- Bij 22 % of minder brandt hij soms niet en meldt hij `0E` (minimum 21 %, §9).
- Tijdens warm water negeert hij de CV-vraag en gebruikt hij zijn eigen waarden (aanvoer 64–65 °C, vermogen tot 143).
- Een nieuwe waarde staat in het **eerstvolgende `0x18`-telegram**: mediaan 4,6 s na de schrijfopdracht, dus binnen
  één ritme van 10 s.

### `0x35` UBAFlags

Altijd `17 08 35 00 11 00 C1` (data `11 00`), 1434× in 24 u, ook 's nachts zonder vraag. EMS-ESP verwerkt dit type
niet ("not readable, only for settings"); de betekenis van `0x11` is onbekend.

### Gevolgen voor TQ-15

- **Telegram**: `<TherIQ-adres> 08 1A 00 <aanvoer °C> <vermogen %> 00 00 <CRC>`, elke 60 s herhaald zoals de RC20
  doet. Voorstel voor de eerste run: aanvoer = ons setpoint, vermogen = 100 %, zodat de ketel zelf moduleert op de
  aanvoertemperatuur. Of de GB162 dat doet (in plaats van op 85 % te blijven branden), is precies wat de run moet
  laten zien; de RC20 gebruikt deze combinatie nooit (hij vraagt nooit minder dan 90 °C).
- EMS-ESP (`Boiler::set_flow_temp`) schrijft alleen offset 0, één byte; dan blijft het vermogen staan dat de RC20
  het laatst schreef. Dat is te zwak voor een eigen regelaar: TherIQ schrijft alle vier bytes.
- `0x35` `11 00` meesturen of niet: open punt voor TQ-15. Veilig is het gedrag van de RC20 nadoen.
- **Eén regelaar tegelijk** (harde regel 3): de RC20 overschrijft `0x1A` elke minuut, ook met `00 00 00 00` als hij
  geen warmte vraagt. Zolang de RC20 op de bus hangt, wint wie het laatst schrijft. TQ-15 kan dus alleen met de RC20
  van de bus, of in een korte test tussen twee RC20-telegrammen in, met de RC20 als terugweg. Dat kiest Aernout.

## 5. Antwoordtijden op leesvragen

Uit de read-only log (`2026-11-29-readonly.log.gz`): tijd van de echo van de leesvraag van EMS-ESP tot het antwoord,
beide met het uptime-veld. Dat is de tijd van het einde van de vraag tot het einde van het antwoord, inclusief de
zendtijd van het antwoord zelf (≈ 1 ms per byte bij 9600 baud) en de verwerking in EMS-ESP; de ms-stempels hebben
daardoor een paar ms ruis.

| Apparaat | Antwoorden | Mediaan | p90 | Max |
| --- | --- | --- | --- | --- |
| Ketel `0x08` | 552 | 29 ms | 42 ms | 44 ms |
| BC10 `0x09` | 14 | 23 ms | 34 ms | 35 ms |
| RC20 `0x17` | 774 | 109 ms | 173 ms | 224 ms |

De ketel antwoordt altijd binnen 45 ms, ook op types die hij niet kent (dan met een leeg antwoord, §6). Voor TQ-14:
een time-out van 250 ms op een antwoord van de ketel laat ruim vijf keer marge en is nog kort genoeg om dezelfde
pollronde opnieuw te vragen. De RC20 is drie tot vijf keer trager; TherIQ hoeft hem niet uit te lezen.

Wat EMS-ESP elke minuut vroeg en kreeg: van de ketel `0x14` (totale looptijd), `0x16` (CV-parameters), `0x33`
(warmwaterparameters); van de RC20 `0x8F` (schakelprogramma, vijf stukken), `0x90` (temperaturen T1–T4), `0x91`,
`0xA8` (modus en handmatige temperatuur). Eenmalig: `0x04`, `0x07`, `0x10`, `0x11`, `0x15`, `0x1C`.

In de eerste minuut, toen EMS-ESP nog `Tx is not stable` meldde, vroeg hij 107× de versie (`0x02`) en de naam
(`0x01`) van de ketel, met 0,3 s ertussen; de ketel antwoordde elke keer. EMS-ESP zag zijn eigen vraag of het
antwoord kennelijk niet goed terug. Voor TQ-14: de echo van wat je zelf zendt, moet je herkennen voordat je op een
antwoord wacht.

## 6. Types die de ketel niet kent: EMS+ is niet nodig

`show devices` gaf voor de ketel als *pending* (geregistreerd in EMS-ESP, nooit ontvangen): `0xBF 0xC2 0xC6 0x1A 0x35
0x27 0x2A 0xD1 0xE3 0xE4 0xE5 0xE6 0xE9 0xEA 0xEB 0x28 0x2E0 0x2CC 0x2E 0x3B`. Wat de logs daarover laten zien:

| Type(s) | Wat EMS-ESP verwacht | Wat de ketel deed |
| --- | --- | --- |
| `0x27`, `0x28`, `0xC2`, `0xC6`, `0xE6`, `0xEA`, `0xEB` | Leesbare instellingen en storingen (o.a. EMS 1.0-varianten van de "Plus"-types) | Gevraagd; **leeg antwoord** (`08 49 <type> 00 <CRC>`, geen data): "ken ik niet" |
| `0x01` offset 27 (apparaatnaam) | Naam | Leeg antwoord (ketel en BC10) |
| `0x04` offset 15, `0x16` offset 12 | Rest van het register | Leeg antwoord: het register is daar op (`0x16` heeft 12 bytes) |
| `0x2CC` (EMS+, `49 88 FF 00 0A 01 CC`) | Druk van een warmtepomp | **Geen antwoord**, 4× geprobeerd; EMS-ESP gaf op (`Last Tx Read operation failed after 3 retries`) |
| `0xE3`, `0xE4`, `0xE5`, `0xE9`, `0x2E0`, `0xBF`, `0x2A`, `0xD1`, `0x2E`, `0x3B` | Broadcasts van nieuwere (EMS+-)ketels | Nooit gezonden in 25 u |
| `0x1A`, `0x35` | Schrijfopdrachten aan de ketel | Pending omdat alleen de RC20 ze zendt, niet de ketel |

De types die de ketel wél zendt of beantwoordt, zijn allemaal EMS 1.0 (`0x02 0x04 0x07 0x10 0x11 0x14 0x15 0x16 0x18
0x19 0x1C 0x33 0x34`). Op een EMS+-leesvraag antwoordt hij niet eens. **Conclusie**: deze ketel spreekt EMS 1.0;
de EMS-driver heeft voor dit huis geen EMS+-types nodig (ADR-022). `ems_frame` kan EMS+ al wel coderen, dus een
latere ketel kost geen nieuwe framelaag.

De RC20 is ook EMS 1.0: de pending `0x12` (storingsgeheugen van nieuwere thermostaten) beantwoordt hij leeg; `0x13`
is in de log niet gevraagd.

## 7. Dagcyclus (28–29 november)

Uit de 24 u-log, per minuut. Kamertemperatuur en -setpoint uit `0x91`, de rest uit `0x18`, `0x34` en `0x1A`.

| Tijd (Mac) | Wat de bus laat zien |
| --- | --- |
| za 09:31 | Start log. Kamer 15,0 °C, setpoint 18,5 °C; ketel stookt op 85 %, aanvoer 38 °C, druk **0,7 bar**, H07 aan |
| 09:31–11:30 | Opwarmen: aanvoer naar 80 °C, RC20 vraagt 100 %, daarna aflopend naar ~40 %. Kamer 18,5 °C om ~11:45 |
| 11:45–23:59 | Kamer houdt 18,4–18,7 °C. De RC20 vraagt 12–48 % vermogen; bij 22 % of minder soms `0E` (wachten). Aanvoer 50–65 °C, retour 40–55 °C |
| 10:09, 12:35–12:42, 17:16 | Korte tapbeurten (debiet in `0x34`) |
| 12:33–00:45 | Warmwater naladen (`=H`, 1–2 min) om 12:33, 13:01, 14:44, 16:30, 17:17, 17:44, 19:29, 21:11, 22:57, 00:44 |
| 23:58:35 | **Handmatig** naar 15,0 °C aan de thermostaat: `17 00 A8 1D 1E` (offset 29 = handmatige temperatuur, 0x1E/2 = 15,0). RC20 schrijft vanaf dan `0x1A` = `00 00 00 00` |
| zo 00:00–08:31 | Geen warmtevraag; kamer zakt van 18,6 naar 15,8 °C. Druk zakt mee met de temperatuur: 0,3 → **0,1 bar** |
| 01:55 | **Storing 2E (207), waterdruk te laag**: status `C0`, ketel vergrendeld tot 08:32 |
| 07:00 | **Niets.** De RC20 staat in modus *handmatig* (`0xA8` offset 23 = 1), dus zijn schakelprogramma (eerste schakelmoment ma 07:00) doet niets |
| 08:31:47 | **Handmatig** naar 18,0 °C: `17 00 A8 1D 24` |
| 08:32–08:33 | Druk springt van 0,1 naar 1,4 bar en 2E verdwijnt: de installatie is bijgevuld. Ketel start meteen met warm water |
| 08:38–09:21 | **Douche**: 43 min tapdebiet (2,6–3,0 l/min volgens de schaal van EMS-ESP), warmwaterbedrijf (`=H`), aanvoer 64 °C, vermogen 37–46 %. De RC20 vraagt al 100 %, maar warm water gaat voor: CV wacht |
| 09:23–09:33 | CV-opwarmen: 85 %, aanvoer van 29 naar 57 °C, retour van 19 naar 44 °C; druk loopt op naar 2,2 bar (2,6 bar om 09:38) |

**Nachtverlaging en opwarmen** gebeuren in dit huis dus met de hand, niet door een programma. Wat TherIQ als standaard
heeft (ADR-021: 15,5 °C vanaf 21:30, 18,5 °C vanaf 16:30 of 10:00), is een gemiddelde van wat Aernout doet; deze nacht
week daar iets van af (15,0 om 23:58, 18,0 om 08:31).

**Branderstarts**: 22 in 24 u (181032 → 181054, `0x19`). Geen pendelen; de ketel houdt zelf een branderpauze van minimaal 10 min aan (§9).

### Opvallend: de waterdruk

| Moment | Aanvoer | Druk |
| --- | --- | --- |
| za 09:44 | 64 °C | 1,0 bar |
| za 18:31 | 63 °C | 0,6 bar |
| za 23:31 | 57 °C | 0,5 bar |
| zo 08:31 | 24 °C | 0,1 bar |
| zo 08:33, na bijvullen | 23 °C | 1,4 bar |
| zo 09:38 | 65 °C | 2,6 bar |

Twee dingen: bij dezelfde aanvoertemperatuur zakt de druk op zaterdag in ~9 u met 0,4 bar (water weg: lek of
ontluchten), en tussen koud en warm zit 1,2 bar verschil (een slap expansievat geeft zo'n zwaai). Bij 2,6 bar warm
zit de installatie niet ver van de 3 bar van het overstortventiel. Dit is geen TherIQ-werk maar iets voor Aernout en
zijn installateur. Voor TQ-14 is het een cadeautje: echte telegrammen met H07, storing 2E en herstel.

## 8. Testvectoren voor TQ-14

Drie telegrammen van vlak vóór `show values` (EMS-ESP-tijd 09:38:39, Mac 09:37:35–36), met de waarden die EMS-ESP
erbij liet zien. Uptime en volledige regels: `gzcat docs/ketels/logs/2026-11-29-readonly.log.gz | grep '002+13:51:1[34]'`.

| Telegram | Verwacht (`values.txt`) |
| --- | --- |
| `08 00 18 00 50 02 8D 55 55 09 01 25 62 02 03 80 00 02 0D 01 70 19 2D 48 00 C8 00 02 00 1B` | selflowtemp 80, curflowtemp 65,3, rettemp 52,5, syspress 2,5, flamecurr 36,8, curburnpow 85, servicecode "-H" 200, heating active |
| `08 00 19 00 80 00 02 74 80 00 00 00 00 5A 02 C3 3E 18 6C CF 00 00 00 15 99 3B 00 D0 61 00 00 C8` | boiltemp 62,8, heatingpumpmod 90, burnstarts 181054, heatstarts 53345, geen buitenvoeler |
| `08 00 34 00 3C 02 03 80 00 21 00 00 03 00 02 D3 94 01 F2 DD 00 D9` | dhw settemp 60, curtemp 51,5, type buffer, starts 127709 |

Voor storing en herstel: `0x18` met `C0` en "2E" 207 rond zo 01:55 en de terugkeer om 08:32 in
`2026-11-28-txoff.log.gz`.

## 9. Instellingen van de ketel (alleen gelezen)

Eenmalig of elke minuut beantwoord in de read-only log; alles klopt met `values.txt`.

| Type | Data | Betekenis |
| --- | --- | --- |
| `0x16` UBAParameters | `FF 50 55 00 06 FA 0A 01 01 5A 32 02` | CV aan, **max. aanvoer 80 °C**, **max. vermogen 85 %**, hysterese uit +6 / aan −6 K, min. branderpauze 10 min, pompnadraai 1 min, pomp 50–90 %, modus deltaP-2 |
| `0x33` UBAParameterWW | `08 FF 3C FB 00 14 FF 02 46 00 FF` | Warm water aan, 60 °C, hysterese −5 K, aanvoeroffset 20 K, circulatiepomp 2×3 min, desinfectie 70 °C, comfort "hot", driewegklep |
| `0x04` UBAFactory | `… 19 15 8F …` (offset 4–6) | Nominaal 25 kW, vermogen min. 21 / max. 143 (eenheid van de ketel; 143 is wat hij tijdens warm water vraagt) |
| `0x14` UBATotalUptime | `79 A1 9D` | 7971229 min ≈ 5535 dagen in bedrijf |
| `0x15` UBAMaintenanceData | `00 3C 01 01 04` | Onderhoudsmelding uit; interval 6000 u; datum 01-01-2004 (niet gezet) |

De minimale branderpauze van 10 minuten zit in de ketel zelf (harde regel 4): een aan/uit-regeling van TherIQ
(ADR-021) kan de ketel niet laten pendelen, hij blokkeert dan zelf met `0A`.

## 10. Zelf nagaan

Overzicht per type met mediaan en p90, en de antwoordtijden (herbruikbaar voor elke log van `ems_syslog_capture.py`):

```bash
python3 tools/ems_log_stats.py docs/ketels/logs/2026-11-28-txoff.log.gz
```

```bash
python3 tools/ems_log_stats.py docs/ketels/logs/2026-11-29-readonly.log.gz
```

Wat de RC20 naar de ketel schreef, geteld:

```bash
gzcat docs/ketels/logs/2026-11-28-txoff.log.gz | grep -oE 'Rx: 17 08 (1A|35) .*' | sort | uniq -c | sort -rn | head
```

De twee handmatige wijzigingen aan de thermostaat:

```bash
gzcat docs/ketels/logs/2026-11-28-txoff.log.gz | grep 'Rx: 17 00 A8'
```

De storing 2E en het herstel: het eerste `0x18` met servicecode "2E" 207 (`32 45 00 CF` op offset 18–21, druk `02`
= 0,2 bar, status `C0`) en het eerste erna zonder (01:54:57 en 08:32:51; druk `0E` = 1,4 bar, code "0C"):

```bash
gzcat docs/ketels/logs/2026-11-28-txoff.log.gz | grep 'Rx: 08 00 18 ' | awk '/ 32 45 00 CF /{if(!e){print;e=1};next} e{print;exit}'
```

De dagcyclus per minuut is gemaakt met een wegwerpscript (decodeert `0x18`, `0x19`, `0x34`, `0x1A`, `0x91` met de
offsets uit §3); de echte decoder hoort in de EMS-driver (TQ-14), met host tests op de vectoren uit §8.
