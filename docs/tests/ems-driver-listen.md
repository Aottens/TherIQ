# Checklist: eigen firmware luistert op de EMS-bus van de Nefit (TQ-14, WP0.5)

Gate 3: alleen Aernout vinkt af. Kopieer naar `docs/tests/runs/<datum>-TQ-14.md` voor een run. Doel: de TherIQ-firmware
op de C6-Zero leest via het BBQKees-bord aanvoer, retour en modulatie van de eigen ketel en logt ze elke 10 s. De
firmware **zendt niets**: de TX-pin van het bord wordt alleen hoog gehouden (rustniveau van een UART), de UART zelf
heeft geen TX-pin. De RC20 blijft de enige regelaar (harde regels 2 en 3).

## Terugweg
- **Jack eruit = oude situatie.** Het bord hangt parallel aan de bus via de service-jack, net als bij TQ-09. Aan ketel
  en thermostaat is niets losgedraaid of ingesteld, en TherIQ schrijft niets, dus er hoeft niets teruggezet te worden.
- Wanneer meteen terug: thermostaatdisplay leeg, storingscode op de ketel die er vóór het aansluiten niet was, of de
  ketel gedraagt zich anders. Jack eruit; binnen een minuut moeten thermostaat en ketel weer normaal zijn. Zo niet:
  ketel één keer uit en aan met de hoofdschakelaar.
- **Na de run** gaat het bord terug naar de klassieke ESP32 met EMS-ESP (zie *Afronden*). EMS-ESP bewaart zijn
  instellingen, dus *EMS Tx Mode* staat daar nog op Off; dat wordt bij het terugzetten gecontroleerd.

## Voeding en de Mac
Het BBQKees-bord is niet galvanisch gescheiden (ADR-013): de massa van de C6 hangt via het bord aan de bus. Wat je moet
vermijden, is een tweede verbinding met aarde via de USB-kabel, zoals een Mac aan de lader met een geaard scherm of
ethernet erbij. De seriële log komt alleen via USB naar buiten, dus:

- De C6 hangt met USB aan de **MacBook op de accu**: lader eraf, geen scherm, ethernet of andere kabel aan de Mac. Dan
  zweeft de Mac net zo als een netadapter (die heeft ook geen aarde), en zie je toch de log.
- Een netadapter alleen als de C6 zonder log moet doordraaien; voor deze run niet nodig.

## Benodigd
- [ ] Waveshare ESP32-C6-Zero met de TherIQ-firmware (al geflasht op 30-11 met `0403b87`; koppeling met Apple Home en
      HA is daarbij gewist, zie *Flashen*. Voor deze run niet nodig)
- [ ] BBQKees EMS Interface Board V3.1, nu nog aan de klassieke ESP32 met EMS-ESP (in huis)
- [ ] EMS service cable (jack) van TQ-09 (in huis)
- [ ] 4 dupont-draadjes female-female (in huis)
- [ ] MacBook met Chrome, accu ≥ 50 %; USB-C-kabel die data doet
- [ ] Multimeter (in huis)

## Image ophalen en flashen (C6 alleen aan de Mac, niet aan de ketel)
- [ ] Groene run van de PR-branch of van `main` na de merge: github.com/Aottens/TherIQ/actions → workflow *firmware*
      → artifact onderaan. Commit van de run: ________
- [ ] Flashen (overslaan als het bord al `0403b87` of nieuwer draait):
      `uvx --from esptool==5.1.0 esptool --port /dev/cu.usbmodem101 write-flash 0x0 build/theriq-ketelunit.bin`
      (poort kan ook `usbmodem1101` heten: `ls /dev/cu.usbmodem*`; lukt het niet: BOOT ingedrukt houden tijdens het
      insteken van USB). **Let op:** dit image is een merged bin vanaf 0x0 en vult de NVS-partitie met `0xFF`, dus de
      koppeling met Apple Home en HA verdwijnt ook zonder `erase-flash`. Na de run opnieuw koppelen
- [ ] Opstartlog (ESP Web Flasher-console of `screen /dev/cu.usbmodem1101 115200`) toont
      `EMS listen-only on UART1, RX GPIO2, TX GPIO3 held high` en `TherIQ boiler unit started`
- [ ] Elke 10 s een regel van `ems` met `flow -- C, return -- C, modulation -- %, …` en `telegrams 0, polls 0,
      errors 0`: zonder bus nog niets gelezen, en zo hoort het (geen verzonnen waarden)

## Vergelijkingswaarden met EMS-ESP (vóór het verhuizen)
Na het verhuizen luistert EMS-ESP niet meer mee. Noteer daarom eerst wat EMS-ESP ziet, als referentie.

- [ ] EMS-ESP web-UI → *Dashboard* → *Boiler*, tijd: ________
      aanvoer (`curflowtemp`) ________ °C, retour (`rettemp`) ________ °C, vermogen (`curburnpow`) ________ %,
      druk (`syspress`) ________ bar, servicecode ________
- [ ] Tegelijk afgelezen: ketelscherm toont ________ (de manometer in de bijkeuken is niet betrouwbaar: de druk
      vergelijken we met `syspress` van EMS-ESP)
      Of zonder web-UI: `curl -s http://ems-esp.local/api/boiler` geeft dezelfde velden als JSON

## Bord verhuizen
- [ ] Jack uit de ketel (EMS-ESP is nu van de bus)
- [ ] ESP32 met EMS-ESP los van de voeding; de vier draadjes los van H1
- [ ] C6-Zero los van USB. Bedrading, alle vier op de linker header van de C6-Zero:

| Pin op H1 | C6-Zero | Waarom |
| --- | --- | --- |
| VCC | **3V3** (nooit 5V) | De spanning op RX/TX volgt VCC; 5 V op VCC = 5 V op de GPIO's = kapotte C6 |
| TX | **GPIO 3** (`3` op de print) | Niet kruisen: TX bij TX. De firmware houdt deze pin alleen hoog |
| RX | **GPIO 2** (`2` op de print) | Hier komen de bytes van de bus binnen |
| GND | **GND** | |

- [ ] Bedrading nagekeken: niets op 5V, TX en RX niet gekruist
- [ ] Mac van de lader, geen andere kabels; C6 met USB aan de Mac. Opstartlog als hierboven
- [ ] **TX in rust**: multimeter tussen H1-TX en GND = ________ V (verwacht ~3,3 V: hoog, er wordt niets gezonden)

## Aansluiten en luisteren
- [ ] Uitgangssituatie: thermostaatdisplay normaal, ketel zonder storingscode, kamer ________ °C, setpoint ________ °C
- [ ] Jack eerst in het bord, dan in de ketel. Tijd: ________
- [ ] Binnen een minuut: thermostaatdisplay normaal, geen nieuwe storingscode. Anders: *Terugweg*
- [ ] Binnen 10 s na aansluiten een `ems`-regel met getallen bij `flow`, `return` en `modulation`. Eerste regel met
      waarden, letterlijk: ________________________________________________
- [ ] **Vergelijken**, binnen een minuut tegelijk afgelezen:
      `syspress` van EMS-ESP hierboven ________ bar en `pressure` ________ bar (verschil ≤ 0,2 bar; de druk zakt
      door een bekend lek, dus rekening houden met de tijd ertussen);
      ketelscherm ________ en `code` ________ (zelfde servicecode, of uitleg);
      `flow`, `return`, `modulation` liggen in de buurt van de EMS-ESP-waarden hierboven, rekening houdend met de tijd
      ertussen (de ketel moduleert): ________
- [ ] **Break-detectie werkt**: na 10 minuten `telegrams` ________ (verwacht zo'n 200–250: elke 10 s `0x18` en `0x34`,
      plus extra `0x18` bij een wijziging, en elke minuut nog drie van de ketel en vijf van de RC20; ketelbeschrijving §2) en `errors` ________ (verwacht 0; een paar vlak na het
      insteken van de jack mag). Loopt `errors` net zo hard op als `telegrams` had moeten doen, dan klopt de
      break-afhandeling niet: noteer de regel en ga naar *Terugweg*
- [ ] `polls` na 10 minuten: ________ (één byte plus break: pollbytes van de ketel en bevestigingen; beantwoordt de
      open vraag uit de ketelbeschrijving §1 hoe vaak de ketel pollt)
- [ ] `fault no` (of `yes` met de code als de ketel echt in storing staat), `burner` en `heating` kloppen met wat de
      ketel doet (vlam aan? CV-vraag van de RC20?)
- [ ] Thermostaat en ketel na 10 minuten nog normaal

## Afronden
- [ ] Jack uit de ketel. C6 los van USB, vier draadjes los van H1
- [ ] Bord terug aan de klassieke ESP32 (VCC 3V3, TX GPIO 5, RX GPIO 23), ESP32 op de netadapter
- [ ] EMS-ESP: `show ems` of web-UI → *Settings* → *Application*: *EMS Tx Mode* = **Off**
- [ ] Jack eerst in het bord, dan in de ketel; EMS-ESP ziet de ketel weer (`08` in *Devices* of `watch raw`)
- [ ] Thermostaat en ketel normaal
- [ ] Runbestand gecommit op een branch; PR naar `main`

## Open punten
- 
