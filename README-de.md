<p align="center">
  <img src="Logo/klein.png" alt="BambuTagger" width="220">
</p>

<h1 align="center">BambuTagger-DryBuddy</h1>

<p align="center">
  <strong>Filamenttrockner-Controller für M5Stack Basic / Core (ESP32)</strong><br>
  Temperatur- &amp; Feuchtesensor &bull; Heizungsrelais/SSR &bull; Lüfter &bull; 2,0&Prime;-Display &bull; 3 Tasten &bull; Lautsprecher &bull; Web-UI &bull; MQTT / Home Assistant &bull; GitHub-OTA
</p>

<p align="center">
  <a href="https://www.bambutagger.de"><img alt="BambuTagger Project" src="https://img.shields.io/badge/BambuTagger-Project-00C64D?style=flat-square"></a>
  <img alt="Plattform ESP32 (M5Stack Basic)" src="https://img.shields.io/badge/Platform-ESP32%20%28M5Stack%20Basic%29-2D2D2D?style=flat-square">
  <img alt="Framework Arduino" src="https://img.shields.io/badge/Framework-Arduino-00979D?style=flat-square">
  <img alt="Web UI" src="https://img.shields.io/badge/Web_UI-Embedded%20HTML%2FCSS%2FJS-61DAFB?style=flat-square">
  <a href="https://github.com/VID-PRO/BambuTagger-DryBuddy/releases"><img alt="Release" src="https://img.shields.io/github/v/release/VID-PRO/BambuTagger-DryBuddy?style=flat-square"></a>
  <a href="LICENSE"><img alt="Lizenz AGPL-3.0" src="https://img.shields.io/badge/License-AGPL--3.0-blue?style=flat-square"></a>
  <a href="https://ko-fi.com/bambutagger"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-Support-FF5E5B?style=flat-square&logo=ko-fi&logoColor=white"></a>
</p>

<p align="center">
  <a href="docs/screenshots/display.png"><img src="docs/screenshots/display.png" alt="BambuTagger-DryBuddy Display mit Trocknungsstatus, Temperatur, Feuchte, PETG-Profil, Restzeit und Fortschritt im 3D-gedruckten Gehäuse" width="720"></a><br>
  <sub><b>DryBuddy-Display</b> – Trocknungsstatus, Temperatur/Feuchte, Profil, Restzeit, Fortschritt und WLAN-Status im 3D-gedruckten Gehäuse</sub>
</p>

[English](README.md) | **Deutsch**

> [!NOTE]
> Unabhängiges Community-Projekt. Nicht verbunden mit Bambu Lab, M5Stack oder den Herstellern von Heizungen, Relais, Lüftern oder Sensoren. Diese Firmware ist kein zertifiziertes Sicherheitsgerät. Heizungs- und 230-V-Hardware erfordern geeignete elektrische Schutzmaßnahmen (siehe [Sicherheit](#sicherheit)).

---

## Überblick

DryBuddy macht aus einem M5Stack Basic (dem ursprünglichen ESP32-Controller mit 2,0&Prime;-Display, drei Tasten und Lautsprecher) einen lokalen Filamenttrockner-Controller für DIY-Trockenboxen und Filamenttrockner.

Das Gerät liest einen Temperatur-/Feuchtesensor am Grove-Port, schaltet ein Heizungsrelais/SSR und einen Lüfter, zeigt den Status auf dem Display mit Drei-Tasten-Bedienung und Lautsprecher für Fertig-/Fehlermeldungen und bietet eine Weboberfläche mit MQTT-/Home-Assistant-Anbindung sowie GitHub-OTA-Updates.

**Projektstatus:** Die Firmware kompiliert sauber mit PlatformIO und passt in den 2-MB-OTA-Slot. Ein Test mit echter Heizungs-/Lüfter-Hardware wird vor dem unbeaufsichtigten Betrieb empfohlen.

---

## Funktionen

| Bereich | Details |
| --- | --- |
| Controller | M5Stack Basic / Core (ESP32-D0WDQ6, 4 MB Flash, 520 KB SRAM, kein PSRAM) |
| Display | 2,0&Prime; 320&times;240 TFT (ILI9342C, SPI) mit Trocknungsstatus, Temperatur, Feuchte, Profil, Fortschritt und Restzeit |
| Bedienung | Drei Hardware-Tasten (A/B/C): Profilwahl, Start, Pause/Fortsetzen, Stopp, Zieltemperatur &plusmn;1&nbsp;&deg;C |
| Lautsprecher | Hinweistöne bei Trocknungsende und Fehlern, Tastenton, Lautstärke einstellbar |
| Klimasensor | Automatische Erkennung am Grove-Port A (I&sup2;C): BME280 (0x76/0x77), SHT31/SHT35, SHT40/SHT41/SHT45 (0x44/0x45), SHT21/Si7021 (0x40), AHT20/AHT21 (0x38) |
| Heizungsausgang | Relais-/SSR-Ansteuerung auf GPIO26 (Grove-Port B oder M5-Bus), aktiv High, beim Boot sicher aus |
| Lüfterausgang | Lüftersteuerung auf GPIO16 (Grove-Port C oder M5-Bus), aktiv High, läuft während der Trocknung und 120 s Nachlauf |
| Trocknungsprofile | Acht Profile (PLA, PETG, ABS, TPU, PA, PC, ASA, PVA), Name, Zieltemperatur und Dauer in der Weboberfläche editierbar |
| Web-UI | Dunkle BambuTagger-Oberfläche: Übersicht/Steuerung, Profile, Einstellungen, Live-Log und Firmware-Update |
| Netzwerk | 2,4-GHz-WLAN, Setup-AP-Fallback mit Captive-DNS, mDNS (`bambutagger-drybuddy.local`), ArduinoOTA und GitHub-OTA |
| MQTT | Optionaler MQTT-Broker (TCP 1883), Home-Assistant-MQTT-Discovery für Sensoren sowie Heizung/Lüfter, Kommando-Topic |
| Sicherheit | Sensor-Timeout-Überwachung, harte Übertemperaturabschaltung bei 75&nbsp;&deg;C, Fehler-Latch, Lüfter-Nachlauf, min. 2 s Relais-Schaltabstand, OTA-Verriegelung |
| Speicher | Einstellungen und Profile in NVS (kein PSRAM erforderlich) |

---

## Hardware und Verdrahtung

### Benötigte Hardware

- **M5Stack Basic / Core** (ESP32-D0WDQ6, 4 MB Flash, 2,0&Prime; 320&times;240 Display, 3 Tasten, Lautsprecher). Die Firmware nutzt das Board `m5stack-core-esp32`. Core2 / CoreS3 / andere ESP32-Boards werden von diesem Build nicht unterstützt.
- **Temperatur-/Feuchtesensor-Modul** mit 3,3-V-Versorgung und I&sup2;C-Pull-ups am **Grove-Port A (rot)** oder den entsprechenden M5-Bus-Pins.
- **Heizungsrelais / Solid-State-Relais (SSR)** mit 3,3-V-kompatiblem Steuereingang an **GPIO26** (Grove-Port B / M5-Bus).
- **DC-Lüfter** über MOSFET- oder Relais-Modul mit Freilaufdiode an **GPIO16** (Grove-Port C / M5-Bus). Bei mehr als wenigen Milliampere eine separate Versorgung für den Lüfter verwenden.
- **Hardware-Sicherheitskomponenten** für den Heizkreis (Thermosicherung, Thermostat, Sicherung, geeignetes Gehäuse und Leitungen).

### Pinbelegung

| Funktion | M5Stack-Basic-Anschluss | ESP32-GPIO | Hinweis |
| --- | --- | --- | --- |
| Klimasensor SDA | Grove A (rot), SDA | GPIO21 | Teilt sich den internen M5Stack-I&sup2;C-Bus; 100 kHz |
| Klimasensor SCL | Grove A (rot), SCL | GPIO22 | Nur 3,3-V-Sensormodule |
| Heizungsrelais / SSR | Grove B (schwarz), Pin 2 / M5-Bus | GPIO26 | Aktiv High, 3,3-V-Logik |
| Lüfter-MOSFET / Relais | Grove C (blau), Pin 2 / M5-Bus | GPIO16 | Aktiv High, 3,3-V-Logik |
| Display, Tasten, Lautsprecher | intern | onboard | Initialisierung über M5Unified |

Grove-Port-Spannung: **3,3-V-Logik** an GPIO26/GPIO16 verwenden. Wenn das Relais-/SSR- oder MOSFET-Modul aktiv Low ist, `HEATER_ACTIVE_HIGH` / `FAN_ACTIVE_HIGH` in `include/config.h` ändern und neu bauen. Niemals Heizung, Lüfter oder Netzspannung direkt an einen GPIO-Pin anschließen.

### Unterstützte Klimasensoren

Alle Sensoren werden beim Start automatisch erkannt und jede Sekunde abgefragt. Wird kein Sensor gefunden, versucht die Firmware es weiter, zeigt `No sensor found` an und startet keine Trocknung.

| Sensor | I&sup2;C-Adresse |
| --- | --- |
| BME280 | `0x76` oder `0x77` |
| SHT31 / SHT35 | `0x44` oder `0x45` |
| SHT40 / SHT41 / SHT45 | `0x44` oder `0x45` |
| SHT21 / Si7021 | `0x40` |
| AHT20 / AHT21 | `0x38` |

Ein **3,3-V**-Sensormodul verwenden. Keine 5-V-Sensormodule am Grove-Port anschließen.

### Sicherheit

> [!WARNING]
> Heizelemente und 230-V-Netzspannung können Brände, Stromschläge und schwere Verletzungen verursachen. Die Heizung nur über ein geeignetes Relais/SSR und eine ausreichend dimensionierte, geschlossene Heizungsbaugruppe betreiben. Installation und Änderungen an Netzspannungs-Hardware müssen von einer Elektrofachkraft durchgeführt werden. Wenn möglich, eine Niederspannungs-DC-Heizung bevorzugen.

Die Firmware bietet folgende Software-Schutzfunktionen, die aber **kein zertifiziertes Hardware-Sicherheitssystem ersetzen**:

- Heizungs- und Lüfterausgang werden beim Reset/Start vor jeder anderen Initialisierung ausgeschaltet.
- Die Heizung kann nur während einer laufenden Trocknung und bei gültigem, aktuellem Sensorwert eingeschaltet werden.
- **Harte Übertemperaturabschaltung bei 75&nbsp;&deg;C**; Zieltemperaturen sind auf 30&ndash;70&nbsp;&deg;C begrenzt.
- Fällt der Sensorwert während Trocknung/Pause aus oder ist länger als 5 Sekunden veraltet, wird die Heizung sofort ausgeschaltet und das Gerät geht in den verriegelten **ERROR**-Zustand.
- Bei Übertemperatur oder Sensorfehler bleibt die Heizung aus und der Lüfter läuft bis zur Fehlerquittierung weiter.
- Nach Pause, manuellem Stopp oder Trocknungsende läuft der Lüfter **120 s** zur Kühlung weiter.
- Mindestens 2 s zwischen zwei Heizungs-Relais-Schaltvorgängen (schont das Relais).
- Ein laufendes OTA-Update bricht eine aktive Trocknung aus Sicherheitsgründen ab.
- Zusätzlich extern erforderlich: Thermosicherung / Temperatursicherung in Reihe zur Heizung, unabhängiger Übertemperaturschutz, korrekt dimensionierte Sicherung, feuerfestes Gehäuse, Zugentlastung und Trennung von Netz- und Kleinspannung.

---

## Trocknungsprofile

Acht Standardprofile (Name bis 16 Zeichen, Zieltemperatur und Dauer in der Weboberfläche editierbar; Grenzen: 30&ndash;70&nbsp;&deg;C, 15&ndash;1440 min):

| Profil | Zieltemperatur | Dauer |
| --- | --- | --- |
| PLA | 45&nbsp;&deg;C | 4:00 h |
| PETG | 55&nbsp;&deg;C | 6:00 h |
| ABS | 65&nbsp;&deg;C | 6:00 h |
| TPU | 45&nbsp;&deg;C | 4:00 h |
| PA | 70&nbsp;&deg;C | 8:00 h |
| PC | 70&nbsp;&deg;C | 6:00 h |
| ASA | 65&nbsp;&deg;C | 6:00 h |
| PVA | 45&nbsp;&deg;C | 4:00 h |

Die Profile sind Startwerte. Immer die Trocknungsempfehlungen des Filamentherstellers beachten und sicherstellen, dass Heizung/Box für die gewählte Temperatur geeignet sind.

---

## Bedienung

### Display und Tasten

Das 2,0&Prime;-Display zeigt:

- aktuelle Temperatur und Luftfeuchtigkeit (oder `--.-` / `No sensor found`)
- gewähltes Profil, Zieltemperatur und Dauer
- großes Status-Badge (`READY`, `DRYING`, `PAUSED`, `COOLING`, `DONE`, `ERROR`)
- Fortschrittsbalken, Restzeit, Heizungs-/Lüfterstatus und Live-Meldungszeile
- WLAN-Signal-Icon oben rechts im Header (Signalstärke bei Verbindung, durchgestrichen ohne Verbindung)
- abgelehnte Aktionen (z. B. Start ohne Sensor oder während einer laufenden Trocknung) als temporäre Fehlermeldung über den Tastenhinweisen, bei langem Text laufend
- Tastenhinweise für den aktuellen Zustand

Tastenfunktionen:

| Zustand | Taste A | Taste B | Taste C |
| --- | --- | --- | --- |
| `READY` | vorheriges Profil | Trocknung starten | nächstes Profil |
| `DRYING` | Ziel &minus;1&nbsp;&deg;C | kurz: Pause; halten &ge;1,5 s: Stopp | Ziel +1&nbsp;&deg;C |
| `PAUSED` | Ziel &minus;1&nbsp;&deg;C | kurz: Fortsetzen; halten &ge;1,5 s: Stopp | Ziel +1&nbsp;&deg;C |
| `COOLING` | &mdash; | &mdash; | &mdash; |
| `DONE` | Quittieren + vorheriges Profil | Quittieren (zurück zu `READY`) | Quittieren + nächstes Profil |
| `ERROR` | &mdash; | Fehler quittieren (zurück zu `READY`) | &mdash; |

Nach dem Start wird die Heizung mit einer Hysterese von &minus;0,8&nbsp;&deg;C / +0,3&nbsp;&deg;C um die Zieltemperatur geregelt.

**Screensaver:** Nach 5 Minuten ohne Bedienung dimmt die Hintergrundbeleuchtung auf 20 %, nach 10 Minuten schaltet sich das Display aus. Ein Tastendruck weckt das Display und wird verbraucht, ohne eine Tastenaktion auszulösen. Beide Zeiten lassen sich in der Web-UI einstellen (0 = nie); ein laufendes OTA-Update hält das Display wach.

### Erste Einrichtung (Web-UI)

1. Beim ersten Start (oder wenn kein WLAN konfiguriert ist) öffnet DryBuddy den Setup-AP **`BambuTagger-DryBuddy`** mit Passwort **`987654321`**. Im Browser **http://192.168.4.1/** öffnen.
2. Unter **Einstellungen** die 2,4-GHz-WLAN-Zugangsdaten eingeben und optional einen MQTT-Broker konfigurieren.
3. Speichern &amp; neu starten. Nach dem Verbinden ist das Gerät unter `http://bambutagger-drybuddy.local/` oder seiner DHCP-IP erreichbar. Ist das konfigurierte WLAN 15 Sekunden lang nicht erreichbar, wird der Setup-AP wieder geöffnet.
4. Unter **Profile** Zieltemperatur/Dauer bei Bedarf anpassen.
5. Sensor, Heizung und Lüfter anschließen und zuerst ohne Filament vorsichtig testen (Temperaturverlauf und Schaltverhalten beobachten).

### Seiten der Web-UI

- **Übersicht:** Status, große Temperatur-/Feuchte-Karten, Heizungs-/Lüfter-Pills, Profilauswahl, Fortschritt, Start/Pause/Fortsetzen/Stopp/Quittieren, Ziel &plusmn;1&nbsp;&deg;C, Live-Log.
- **Profile:** Name, Zieltemperatur und Dauer für alle acht Profile bearbeiten.
- **Einstellungen:** WLAN-Scan und Zugangsdaten, MQTT-Broker, Home-Assistant-Discovery-Präfix, Lautstärke, Tontest, Screensaver-Zeiten (Dimmen/Schlafen, 0 = nie), Neustart.
- **Firmware:** Systeminformationen, GitHub-OTA-Prüfung/-Update mit Fortschritt und SHA-256-Prüfung.

<p align="center">
  <a href="docs/screenshots/web-overview.png"><img src="docs/screenshots/web-overview.png" alt="BambuTagger-DryBuddy Web-UI-Übersicht mit Status, Temperatur/Feuchte, Heizung/Lüfter und Trocknungsfortschritt" width="760"></a><br>
  <sub><b>Web UI → Übersicht</b> – Status, Temperatur/Feuchte, Heizung/Lüfter und Trocknungsfortschritt</sub>
</p>

---

## MQTT und Home Assistant

Den Broker in der Web-UI unter **Einstellungen &rarr; MQTT / Home Assistant** konfigurieren. MQTT nutzt unverschlüsseltes TCP (Standardport 1883, kein TLS). Broker-Host leer lassen deaktiviert MQTT.

Die Topics verwenden das Gerätekürzel `mac6` (die letzten 24 Bit der ESP32-MAC, Hex klein):

| Topic | Richtung | Nutzlast / Bedeutung |
| --- | --- | --- |
| `drybuddy/<mac6>/availability` | out | `online` / `offline` (LWT, retained) |
| `drybuddy/<mac6>/temperature` | out | Temperatur in &deg;C |
| `drybuddy/<mac6>/humidity` | out | relative Luftfeuchtigkeit in % |
| `drybuddy/<mac6>/target_temperature` | out | aktive Zieltemperatur in &deg;C |
| `drybuddy/<mac6>/remaining_s` | out | verbleibende Trocknungszeit in Sekunden |
| `drybuddy/<mac6>/mode` | out | `idle`, `running`, `paused`, `cooldown`, `done`, `error` |
| `drybuddy/<mac6>/profile` | out | aktueller Profilname (Standard: `PLA` &hellip; `PVA`) |
| `drybuddy/<mac6>/heater` | out | `ON` / `OFF` |
| `drybuddy/<mac6>/fan` | out | `ON` / `OFF` |
| `drybuddy/<mac6>/error` | out | aktueller Fehlertext (leer, wenn keiner) |
| `drybuddy/<mac6>/command` | in | Klartext-Befehle (siehe unten) |

Befehle:

- `start` &ndash; Start mit aktuellem Profil
- `start 0` &ndash; `start 7` &ndash; Start mit Profilindex 0&ndash;7
- `pause`, `resume`, `stop`, `ack`
- `profile 0` &ndash; `profile 7` &ndash; Profil wählen (nur im Zustand Idle/Done)
- `temp 55` &ndash; Zieltemperatur setzen (nur während Running/Paused, begrenzt auf 30&ndash;70&nbsp;&deg;C)

Home-Assistant-MQTT-Discovery veröffentlicht Sensoren für Temperatur, Luftfeuchtigkeit, Zieltemperatur, Restzeit, Modus, Profil und Fehler sowie Binärsensoren für Heizung und Lüfter. Das Discovery-Präfix ist standardmäßig `homeassistant` und in den Einstellungen änderbar.

---

## Flashen

### PlatformIO (Entwicklung)

```bash
pio run -e m5stack-basic -t upload
```

Benötigt PlatformIO mit `espressif32@6.8.0`. Für vorab konfiguriertes WLAN oder ein eigenes ArduinoOTA-Passwort `include/secrets.example.h` nach `include/secrets.h` kopieren (optional; die Laufzeitkonfiguration über die Web-UI ist der empfohlene Weg).

### Factory-Image (Release)

`BambuTagger-DryBuddy.bin` aus den GitHub-Releases herunterladen und mit esptool an Adresse `0x0` flashen:

```bash
python -m esptool --chip esp32 write-flash 0x0 BambuTagger-DryBuddy.bin
```

Der M5Stack Basic nutzt einen CP2104-USB-UART-Bridge. Den passenden COM-Port wählen; falls das Flashen fehlschlägt, die Reset-Taste beim Verbinden halten oder ein funktionierendes USB-Datenkabel verwenden.

### GitHub-OTA

In der Web-UI unter **Firmware** auf **Nach Update suchen** klicken. Das Gerät lädt `firmware.json` und `firmware.bin` vom neuesten GitHub-Release, prüft die SHA-256-Prüfsumme und schreibt das App-Image in den inaktiven OTA-Slot. Ein laufender Trocknungszyklus wird für OTA-Updates abgelehnt; die Firmware bricht die Heizung zusätzlich ab, falls ein Update unerwartet startet. Der OTA-Fortschritt (Prozent, Fortschrittsbalken und Zielversion) wird während des gesamten Updates auf dem M5Stack-Display angezeigt – unabhängig davon, ob das Update über die Web-UI, das GitHub-OTA oder ArduinoOTA gestartet wurde.

Das ArduinoOTA-Passwort ist standardmäßig `drybuddy`; vor dem Einsatz `OTA_PASSWORD` in `include/secrets.h` oder `include/config.h` ändern.

---

## Web-API

Der integrierte Webserver stellt eine JSON-API bereit, die von der UI genutzt wird:

| Endpunkt | Methode | Beschreibung |
| --- | --- | --- |
| `/api/status` | GET | vollständiger Geräte-, Sensor-, Trockner-, Profil- und MQTT-Status |
| `/api/control` | POST | `{ "action": "start" \| "pause" \| "resume" \| "stop" \| "ack" \| "select" \| "adjust_target" \| "set_target", ... }` |
| `/api/profiles` | GET/POST | die acht Profile (Name, Zieltemperatur, Dauer) lesen oder ersetzen |
| `/api/settings` | GET/POST | WLAN, MQTT, Discovery-Präfix, Lautstärke, Screensaver-Zeiten (`dim_timeout_min`, `sleep_timeout_min`) |
| `/api/wifi/scan` | POST | 2,4-GHz-Netze scannen |
| `/api/audio/test` | POST | Testton abspielen |
| `/api/reboot` | POST | Gerät neu starten |
| `/api/log` | GET | letzte RAM-Logzeilen |
| `/api/ota/status` | GET | OTA-Status, Version und Fortschritt |
| `/api/ota/check` | POST | neuestes GitHub-Release prüfen |
| `/api/ota/update` | POST | neueste Firmware installieren |

---

## Repository-Struktur

```text
include/
  config.h              Pins, Grenzwerte, Standardwerte
  secrets.example.h     optionale Compile-Zeit-Zugangsdaten
  build_version.h       aus Git-Tags/Release-Version erzeugt
src/
  main.cpp              Setup und Hauptloop
  sensors.cpp/.h        I&sup2;C-Autoerkennung und Klimasensor-Treiber
  dryer.cpp/.h          Zustandsautomat, Heizungs-/Lüfterregelung, Sicherheit
  ui.cpp/.h             M5Stack-Display und Tastenbedienung
  audio.cpp/.h          Lautsprecher-Hinweiston-Task
  settings.cpp/.h       NVS-Persistenz
  wifi_portal.cpp/.h    WLAN-Verbindung und Setup-AP-Fallback
  mqtt_bridge.cpp/.h    MQTT-Client und Home-Assistant-Discovery
  web_server.cpp/.h     JSON-API und Webserver für die eingebettete UI
  ota.cpp/.h            GitHub-OTA-Updater
  log.cpp/.h            RAM-Ereignis-Log
  web_assets.cpp/.h     eingebettete web/index.html und Icons (generiert)
web/
  index.html            Web-UI-Quelle (eingebettet durch scripts/embed_web.py)
scripts/
  version.py            Git-Tag-/Release-Version einbetten
  embed_web.py          Web-UI und Logo-Icons einbetten
  make_manifest.py      dist/firmware.json für OTA erzeugen
  export_readme_pdf.py  README.md/README-de.md als PDF exportieren
partitions.csv          4-MB-Flash-Layout mit zwei 0x1F0000-OTA-Slots
platformio.ini          PlatformIO-Build-Definition
```

### Docs/Assets neu bauen

```bash
python scripts/embed_web.py
python scripts/export_readme_pdf.py --lang en
python scripts/export_readme_pdf.py --lang de
```

Der Release-Workflow prüft vor dem Build, ob `src/web_assets.cpp` aktuell ist.

---

## Lizenz

[AGPL-3.0](LICENSE) &ndash; siehe Lizenzdatei im Repository. Die enthaltenen BambuTagger-Logos gehören zum BambuTagger-Projekt.

---

<p align="center">
  <sub><a href="https://www.bambutagger.de">bambutagger.de</a> · <a href="https://ko-fi.com/bambutagger">Support on Ko-fi</a></sub>
</p>
