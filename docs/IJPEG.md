# InfiRay-IJPEG-Decoder

Getestet mit InfiRay USB_IR_RS001_P2, IJPEG-Version `0.2.2.0`, APP2-OrgType 4,
Temperaturformat 9 und 16 Bit. Voraussetzung ist ein JPEG, das die
strukturierte IJPEG-Erweiterung enthält. Die Segmentstruktur wird über
JPEG-Marker und Längenfelder durchlaufen.

Die folgenden Positionen sind relativ zum Anfang des IJPEG-APP2-Payloads.

| Offset | Inhalt |
|---|---|
| 0x00 | Vier Versionsbytes |
| 0x04 | IJPEG-Signatur mit Nullterminator |
| 0x0c | OrgType |
| 0x0e–0x0f | Rotation und Spiegelung |
| 0x20 | IR-Blockgröße, uint64 LE |
| 0x30 | Temperaturblockgröße, uint64 LE |
| 0x38 | Temperaturformat, uint16 LE |
| 0x3a / 0x3c | Breite / Höhe des Temperaturrasters, uint16 LE |
| 0x3e | Bit pro Temperaturwert |
| 0x40 | Größe des sichtbaren Datenblocks, uint64 LE |

Die APP3-Segmentinhalte werden in JPEG-Reihenfolge als gemeinsamer Datenstrom
interpretiert. Der Temperaturblock beginnt nach dem IR-Block. Die Summe der
Blocklängen muss mit der APP3-Nutzdatenlänge übereinstimmen. Die Temperaturen
sind uint16 LE und werden mit `raw / 64.0 - 273.15` berechnet.

Rotation 3 bedeutet für die geprüften Hochformatbilder 90° gegen den
Uhrzeigersinn. Bei Originalkoordinate (x, y) wird daraus
(y, Sensorbreite − 1 − x). Der Decoder akzeptiert bei Querformat-JPEGs außerdem
den Nullcode für eine ungedrehte Matrix. Dafür liegt noch kein Kameraoriginal
vor. Andere Codes und Spiegelung werden abgelehnt.

Beim geprüften Hochformat mit eingeblendetem Klarbild enthält der sichtbare
APP3-Block nur Nullbytes. Der Klarbildausschnitt wird aus dem gerenderten JPEG
über zwei Kontrastkanten bei 420 × 499 Pixeln links oben in der 1336 × 1782
Pixel großen Ansicht erkannt. Das Temperaturraster bleibt vollständig.
Die Überlagerung verwendet zunächst die Position der Einblendung im
Original-JPEG. Ein manuell am IR-Bild ausgerichteter Zuschnitt kann
danach das IR-Bild überdecken. Motive in verschiedenen Tiefen können
durch den unterschiedlichen Aufnahmestandpunkt versetzt bleiben.

Die Referenzaufnahme enthält 49.152 Werte. Die Dekodierung ergibt
19,10 °C Minimum, 56,85 °C Maximum und 27,723027 °C Mittelwert. Grundlage sind
die in der Datei abgelegten Rohwerte und die angegebene Formel. Diese
Ergebnisse beschreiben keine unabhängige Kalibrierung.

Quellen sind die privaten Originale sowie die öffentlich dokumentierten
[InfiRay-Tags](https://github.com/exiftool/exiftool/blob/13.64/html/TagNames/InfiRay.html).
