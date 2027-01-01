# M5Stack Basic / Core – komplettes 3D-Druck-Gehäuse

Druckfertige STL-Dateien für ein komplettes Gehäuse des M5Stack Basic / Core (54 × 54 × 17 mm) mit **Displayabdeckung**, Displayrahmen, Rückwand, drei Tastenkappen und Seitentaste.

![Vorschau der Gehäuseteile](preview.png)

## Dateien

| Datei | Anzahl | Funktion |
| --- | --- | --- |
| `Display_Cover.stl` | 1× | Vordere Displayabdeckung für die 1 mm tiefe Vertiefung im `Middle_Frame`; mit Displayfenster (42,0 × 31,5 mm) und drei Tastenausschnitten (je 8,4 × 5,4 mm) |
| `Middle_Frame.stl` | 1× | Mittlerer Gehäuserahmen mit Displayöffnung, Tastenaufnahme und umlaufender Vertiefung |
| `Bottom_Shell.stl` | 1× | Rückwand / hintere Gehäuseschale |
| `Button.stl` | **3×** | Tastenkappen für die drei Fronttasten (A/B/C) |
| `Side_Button.stl` | 1× | Seitliche Einschalttaste |

Alle Teile sind bereits für den Druck ausgerichtet:

- `Display_Cover.stl`: Vorderseite liegt auf dem Druckbett, Rückseite zeigt nach oben (1,0 mm dünne Platte ohne Lippe)
- `Middle_Frame.stl`: Frontseite liegt auf dem Druckbett, Innenseite zeigt nach oben
- `Bottom_Shell.stl`: Außenseite liegt auf dem Druckbett
- `Button.stl`: flache Unterseite liegt auf dem Druckbett
- `Side_Button.stl`: Außenfläche liegt auf dem Druckbett

## Empfohlene Druckeinstellungen

- **Material:** PETG oder ABS/ASA empfohlen (wärmebeständiger als PLA, besonders in der Nähe eines Filamenttrockners). PLA ist für den reinen Gehäuseschutz möglich, wenn keine Wärmeeinwirkung auftritt.
- **Schichthöhe:** 0,20 mm (für die Tastenkappen 0,12–0,16 mm für eine glatte Oberfläche)
- **Wände:** 3–4 Perimeter (bei `Display_Cover` mindestens 3 Perimeter)
- **Infill:** 20–30 % (Tastenkappen 100 %, `Display_Cover` 100 %)
- **Stützstrukturen:** `Display_Cover`, `Middle_Frame` und `Button` ohne Stützen; bei `Bottom_Shell` ggf. Baumstützen für die kleinen Rasthaken; `Side_Button` in der ausgerichteten Lage ohne Stützen druckbar
- **Haftung:** Brim nur bei Bedarf (PETG auf glatter Platte)

## Montage

1. Drei `Button.stl` von der Vorderseite in die drei Tastenaufnahmen des `Middle_Frame` einsetzen. Die flache Seite zeigt nach innen, die gerundete Kappe nach außen.
2. `Side_Button.stl` in den seitlichen Ausschnitt einsetzen.
3. Display-/Tastenmodul und Hauptplatine (Display nach vorn) in den `Middle_Frame` legen. Darauf achten, dass die Tastenkappen auf den Tastern aufliegen und nicht klemmen.
4. `Bottom_Shell` aufsetzen und mit zwei passenden Schrauben durch die rückseitigen Bohrungen verschließen (Passung der Schraubenlöcher prüfen; üblich sind M3-Schrauben, Länge ca. 8–12 mm).
5. `Display_Cover` in die vordere Vertiefung des `Middle_Frame` einlegen. Die Abdeckung liegt dabei **innerhalb** des schmalen vorderen Randes (nicht darüber) und schließt bündig mit der Vorderkante ab. Das Displayfenster liegt über dem LCD, die drei Tastenausschnitte über den Tastenkappen; die Kappen schließen bündig mit der Abdeckung ab.
6. Falls die Abdeckung nach dem Einlegen zu locker sitzt, an den Ecken mit einem winzigen Tropfen Kunststoffkleber oder dünnem doppelseitigem Klebeband auf der Auflagefläche fixieren.
7. USB-, Grove- und M5-Bus-Öffnungen auf freie Zugänglichkeit prüfen.

## Abmessungen der Displayabdeckung

- Außenmaß: **50,2 × 50,2 mm**, Eckenradius 3,1 mm, Stärke 1,0 mm
- Passt mit ca. 0,35 mm Spiel pro Seite in die **50,9 × 50,9 mm** große Vertiefung des `Middle_Frame` (1 mm tief, Eckenradius ca. 3,4 mm)
- Sitzt vollständig in der Vertiefung; kein Überstand über den vorderen Rahmenrand
- Displayfenster: 42,0 × 31,5 mm, Eckenradius 1,5 mm, Position passend zum 2,0&Prime;-LCD (M5Stack Basic)
- Tastenausschnitte: 8,4 × 5,4 mm, Eckenradius 1,5 mm, Mittelpunkte bei X = −12 / 0 / +12 mm und Y = 21 mm (von oben gesehen)

## Kompatibilität mit dem alten M5Stack Basic (K001, Micro-USB)

Die Rahmen-/Rückwand-Dateien stammen aus dem offiziellen M5Stack-Strukturpaket für **Basic v2.7**:

- Quelle: https://github.com/m5stack/M5_Hardware/tree/master/Products/K001-V27_Basic_v2.7/Structures
- Lizenz: MIT (siehe `LICENSE-M5Stack.txt`)
- Die Außenmaße (54 × 54 × 17 mm), Displayposition und Lage der drei Fronttasten entsprechen der alten K001-Hülle. Die Dateien wurden ausgerichtet und von OBJ nach STL konvertiert; `Display_Cover.stl` wurde für die Vertiefung dieses Gehäuses neu konstruiert.
- Die v2.7-Dateien sind für die **USB-C**-Version gedacht. Beim alten Basic mit **Micro-USB** kann der USB-Ausschnitt geringfügig nachgearbeitet werden. Vor dem kompletten Druck empfiehlt sich ein Testdruck des `Middle_Frame` und der `Display_Cover`.
- Für DryBuddy: Sensor am Grove-Port A anschließen; die Leitungen für GPIO26 (Heizungsrelais) und GPIO16 (Lüfter) durch den M5-Bus-/Rückseitenbereich führen. Bei Bedarf eine kleine Kabelkerbe in die `Bottom_Shell` schleifen. Relais/SSR, Lüftertreiber und Netzspannung gehören in eine separate, fachgerechte Elektrobox – nicht in dieses kleine Gehäuse.

## Hinweis

Die Dateien sind ein Gehäuse-Ersatz für das M5Stack-Basic-Modul und kein zertifiziertes Elektrogehäuse. Für Netzspannung führende Komponenten sind die einschlägigen Sicherheitsvorschriften zu beachten.
