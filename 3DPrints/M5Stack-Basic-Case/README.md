# M5Stack Basic / Core – komplettes 3D-Druck-Gehäuse

Druckfertige STL-Dateien für ein komplettes Gehäuse des M5Stack Basic / Core (54 × 54 × 17 mm) mit Displayrahmen, Rückwand, drei Tastenkappen und Seitentaste.

![Vorschau der Gehäuseteile](preview.png)

## Dateien

| Datei | Anzahl | Funktion |
| --- | --- | --- |
| `Middle_Frame.stl` | 1× | Vorderer Displayrahmen / Gehäusering mit Displayöffnung und Tastenausschnitten |
| `Bottom_Shell.stl` | 1× | Rückwand / untere Gehäuseschale |
| `Button.stl` | **3×** | Tastenkappen für die drei Fronttasten (A/B/C) |
| `Side_Button.stl` | 1× | Seitliche Einschalttaste |

Die Dateien sind bereits für den Druck ausgerichtet:

- `Middle_Frame.stl`: Frontseite liegt auf dem Druckbett, Innenseite zeigt nach oben
- `Bottom_Shell.stl`: Außenseite liegt auf dem Druckbett
- `Button.stl`: flache Unterseite liegt auf dem Druckbett
- `Side_Button.stl`: Außenfläche liegt auf dem Druckbett

## Empfohlene Druckeinstellungen

- **Material:** PETG oder ABS/ASA empfohlen (wärmebeständiger als PLA, besonders wenn das Gerät in der Nähe eines Filamenttrockners betrieben wird). PLA ist für den reinen Gehäuseschutz möglich, wenn keine Wärmeeinwirkung auftritt.
- **Schichthöhe:** 0,20 mm (für die Tastenkappen 0,12–0,16 mm für eine glatte Oberfläche)
- **Wände:** 3–4 Perimeter
- **Infill:** 20–30 % (Tastenkappen 100 %)
- **Stützstrukturen:** `Middle_Frame` und `Button` ohne Stützen; bei `Bottom_Shell` ggf. Baumstützen für die kleinen Rasthaken; `Side_Button` in der ausgerichteten Lage ohne Stützen druckbar
- **Haftung:** Brim nur bei Bedarf (PETG auf glatter Platte)

## Montage

1. Drei `Button.stl` von der Vorderseite in die drei Ausschnitte des `Middle_Frame` einsetzen. Die flache Seite zeigt nach innen, die gerundete Kappe nach außen.
2. `Side_Button.stl` in den seitlichen Ausschnitt einsetzen.
3. Display-/Tastenmodul und Hauptplatine (mit Display nach vorn) in den `Middle_Frame` legen. Darauf achten, dass die Tastenkappen auf den Tastern aufliegen und nicht klemmen.
4. `Bottom_Shell` aufsetzen und mit zwei passenden Schrauben durch die rückseitigen Bohrungen verschließen (Passung der Schraubenlöcher prüfen; üblich sind M3-Schrauben, Länge ca. 8–12 mm).
5. USB-, Grove- und M5-Bus-Öffnungen auf freie Zugänglichkeit prüfen.

## Kompatibilität mit dem alten M5Stack Basic (K001, Micro-USB)

Diese Dateien stammen aus dem offiziellen M5Stack-Strukturpaket für **Basic v2.7**:

- Quelle: https://github.com/m5stack/M5_Hardware/tree/master/Products/K001-V27_Basic_v2.7/Structures
- Lizenz: MIT (siehe `LICENSE-M5Stack.txt`)
- Die Außenmaße (54 × 54 × 17 mm) und die Lage der drei Fronttasten entsprechen der alten K001-Hülle. Die Dateien wurden nur ausgerichtet und von OBJ nach STL konvertiert.
- Die v2.7-Dateien sind für die **USB-C**-Version gedacht. Beim alten Basic mit **Micro-USB** kann der USB-Ausschnitt geringfügig nachgearbeitet werden. Vor dem kompletten Druck empfiehlt sich ein Testdruck des `Middle_Frame`.
- Für DryBuddy: Sensor am Grove-Port A anschließen; die Leitungen für GPIO26 (Heizungsrelais) und GPIO16 (Lüfter) durch den M5-Bus-/Rückseitenbereich führen. Bei Bedarf eine kleine Kabelkerbe in die `Bottom_Shell` schleifen. Relais/SSR, Lüftertreiber und Netzspannung gehören in eine separate, fachgerechte Elektrobox – nicht in dieses kleine Gehäuse.

## Hinweis

Die Dateien sind ein Gehäuse-Ersatz für das M5Stack-Basic-Modul und kein zertifiziertes Elektrogehäuse. Für Netzspannung führende Komponenten sind die einschlägigen Sicherheitsvorschriften zu beachten.
