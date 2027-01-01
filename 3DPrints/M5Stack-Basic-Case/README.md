# M5Stack Basic / Core – komplettes 3D-Druck-Gehäuse

Druckfertige STL-Dateien für ein komplettes Gehäuse des M5Stack Basic / Core (54 × 54 × 17 mm) mit **Displayabdeckung**, Displayrahmen, Rückwand, drei Tastenkappen und Seitentaste.

![Vorschau der Gehäuseteile](preview.png)

## Dateien

| Datei | Anzahl | Funktion |
| --- | --- | --- |
| `Display_Cover.stl` | 1× | Vordere Displayabdeckung mit Displayfenster (42,0 × 31,5 mm) und drei Tastenausschnitten (je 8,4 × 5,4 mm) |
| `Middle_Frame.stl` | 1× | Mittlerer Gehäuserahmen mit Displayöffnung und Tastenaufnahme |
| `Bottom_Shell.stl` | 1× | Rückwand / hintere Gehäuseschale |
| `Button_Extended.stl` | **3×** | Verlängerte Tastenkappen für die Montage mit `Display_Cover.stl` (empfohlen) |
| `Button.stl` | 3× | Originale Tastenkappen (nur für Original-Frontabdeckung/ohne gedruckte Abdeckung) |
| `Side_Button.stl` | 1× | Seitliche Einschalttaste |

Alle Teile sind bereits für den Druck ausgerichtet:

- `Display_Cover.stl`: Vorderseite liegt auf dem Druckbett, Rückseite mit Zentrierlippe zeigt nach oben
- `Middle_Frame.stl`: Frontseite liegt auf dem Druckbett, Innenseite zeigt nach oben
- `Bottom_Shell.stl`: Außenseite liegt auf dem Druckbett
- `Button_Extended.stl` / `Button.stl`: flache Unterseite liegt auf dem Druckbett
- `Side_Button.stl`: Außenfläche liegt auf dem Druckbett

## Empfohlene Druckeinstellungen

- **Material:** PETG oder ABS/ASA empfohlen (wärmebeständiger als PLA, besonders in der Nähe eines Filamenttrockners). PLA ist für den reinen Gehäuseschutz möglich, wenn keine Wärmeeinwirkung auftritt.
- **Schichthöhe:** 0,20 mm (für die Tastenkappen 0,12–0,16 mm für eine glatte Oberfläche)
- **Wände:** 3–4 Perimeter (bei `Display_Cover` mindestens 3 Perimeter)
- **Infill:** 20–30 % (Tastenkappen 100 %)
- **Stützstrukturen:** `Display_Cover`, `Middle_Frame`, `Button` und `Button_Extended` ohne Stützen; bei `Bottom_Shell` ggf. Baumstützen für die kleinen Rasthaken; `Side_Button` in der ausgerichteten Lage ohne Stützen druckbar
- **Haftung:** Brim nur bei Bedarf (PETG auf glatter Platte)

## Montage

1. Drei `Button_Extended.stl` (bei Verwendung von `Display_Cover.stl`) von der Vorderseite in die drei Tastenaufnahmen des `Middle_Frame` einsetzen. Die flache Seite zeigt nach innen, die gerundete Kappe nach außen.
2. `Side_Button.stl` in den seitlichen Ausschnitt einsetzen.
3. Display-/Tastenmodul und Hauptplatine (Display nach vorn) in den `Middle_Frame` legen. Darauf achten, dass die Tastenkappen auf den Tastern aufliegen und nicht klemmen.
4. `Bottom_Shell` aufsetzen und mit zwei passenden Schrauben durch die rückseitigen Bohrungen verschließen (Passung der Schraubenlöcher prüfen; üblich sind M3-Schrauben, Länge ca. 8–12 mm).
5. `Display_Cover` mit der Zentrierlippe nach hinten in die Frontöffnung einsetzen. Das Displayfenster liegt über dem LCD, die drei Tastenausschnitte über den Tastenkappen. Die verlängerten Kappen stehen ca. 0,2 mm über die Abdeckung hinaus.
6. Die Abdeckung mit dünnem doppelseitigem Klebeband auf dem vorderen Rahmenring oder mit wenigen Tropfen Kunststoffkleber an den Ecken fixieren.
7. USB-, Grove- und M5-Bus-Öffnungen auf freie Zugänglichkeit prüfen.

## Abmessungen der Displayabdeckung

- Außenmaß: 52,2 × 52,2 mm, Eckenradius 4,15 mm, Stärke 0,8 mm (passend zur 52,5-mm-Frontfläche des Middle_Frame)
- Zentrierlippe (Rückseite): 50,0 × 50,0 mm, Eckenradius 3,0 mm, 0,8 mm hoch, mit ca. 0,45 mm Spiel in der 50,9-mm-Frontöffnung des Rahmens
- Displayfenster: 42,0 × 31,5 mm, Eckenradius 1,5 mm, Position passend zum 2,0&Prime;-LCD (M5Stack Basic)
- Tastenausschnitte: 8,4 × 5,4 mm, Eckenradius 1,5 mm, Mittelpunkte bei X = −12 / 0 / +12 mm und Y = 21 mm (von oben gesehen)
- `Button_Extended.stl` ist gegenüber `Button.stl` um 1,0 mm höher, damit die Tasten durch die 0,8 mm vorstehende Abdeckung ca. 0,2 mm herausragen

## Kompatibilität mit dem alten M5Stack Basic (K001, Micro-USB)

Die Rahmen-/Rückwand-Dateien stammen aus dem offiziellen M5Stack-Strukturpaket für **Basic v2.7**:

- Quelle: https://github.com/m5stack/M5_Hardware/tree/master/Products/K001-V27_Basic_v2.7/Structures
- Lizenz: MIT (siehe `LICENSE-M5Stack.txt`)
- Die Außenmaße (54 × 54 × 17 mm), Displayposition und Lage der drei Fronttasten entsprechen der alten K001-Hülle. Die Dateien wurden ausgerichtet und von OBJ nach STL konvertiert; `Display_Cover.stl` und `Button_Extended.stl` wurden für dieses Gehäuseset neu konstruiert.
- Die v2.7-Dateien sind für die **USB-C**-Version gedacht. Beim alten Basic mit **Micro-USB** kann der USB-Ausschnitt geringfügig nachgearbeitet werden. Vor dem kompletten Druck empfiehlt sich ein Testdruck des `Middle_Frame` und der `Display_Cover`.
- Für DryBuddy: Sensor am Grove-Port A anschließen; die Leitungen für GPIO26 (Heizungsrelais) und GPIO16 (Lüfter) durch den M5-Bus-/Rückseitenbereich führen. Bei Bedarf eine kleine Kabelkerbe in die `Bottom_Shell` schleifen. Relais/SSR, Lüftertreiber und Netzspannung gehören in eine separate, fachgerechte Elektrobox – nicht in dieses kleine Gehäuse.

## Hinweis

Die Dateien sind ein Gehäuse-Ersatz für das M5Stack-Basic-Modul und kein zertifiziertes Elektrogehäuse. Für Netzspannung führende Komponenten sind die einschlägigen Sicherheitsvorschriften zu beachten.
