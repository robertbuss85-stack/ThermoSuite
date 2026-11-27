# Archivformat v3

Das Archiv besteht aus `archive.sqlite` und dem Unterordner `originals/`.
Die Datenbank verwendet `PRAGMA user_version=3`. ThermoSuite öffnet
und migriert vorhandene v1- und v2-Archive. Frühere Messpunkte werden als
Temperaturpunkte geladen und beim ersten Speichern der Bildmarkierungen
in das neue Format übernommen.

- `projects` enthält Projektnamen, Kunden, Prüfobjekt und Beschreibung.
- `objects` enthält pro SHA-256-Fingerprint den relativen Originalpfad,
  die binäre Matrix und das JSON der Metadaten einschließlich Decoderkennung.
- `images` ordnet den Bildinhalt einem Projekt und dem ursprünglichen
  Dateinamen zu. Pro Projekt wird derselbe Inhalt einmal geführt.
- `points` ist die bisherige Messpunkttabelle für die Migration.
- `image_edits` enthält pro Projektbild eine versionierte JSON-Struktur
  mit geordneten Markierungen, ganzzahligen Sensorkoordinaten, optionaler
  Beschriftungsposition, Notiztext, Isothermenbereich und optionalem
  Klarbildzuschnitt. Der Wert ersetzt
  nach dem ersten Speichern die bisherige Messpunktliste des Bildes.
- `assessment_drafts` enthält je Archivbild die Angaben zur Aufnahme und
  den vom Bediener gespeicherten Befund- und Empfehlungsentwurf.
- `report_templates` speichert Vorlagen nach Name mit Textfeldern, Kopf-
  und Fußzeile sowie eingebettetem Logo.
- `reports` enthält je Export einen festen PDF-Stand, Titel und UTC-Zeit.
  Er ist unabhängig von späteren Änderungen an Vorlage und Bildauswertung.
- `originals/<sha256>.jpg` enthält die unveränderten JPEG-Dateibytes.
  Beim erneuten Öffnen wird SHA-256 geprüft.

Ein abgebrochener Import kann eine vollständige, noch unreferenzierte
Originaldatei hinterlassen. Beim erneuten Import derselben Datei wird sie nach
Hashprüfung wiederverwendet. SQLite speichert die zugehörigen Tabellenzeilen
gemeinsam in einer Transaktion.

## Matrixformat TSMX

| Offset | Länge | Bedeutung |
|---|---:|---|
| 0 | 4 | ASCII TSMX |
| 4 | 2 | Version 1, uint16 LE |
| 6 | 2 | Kodierung 1, uint16 LE |
| 8 | 4 | Breite, uint32 LE |
| 12 | 4 | Höhe, uint32 LE |
| 16 | 2 × Breite × Höhe | uint16 LE je Pixel, zeilenweise von links oben |

Kodierung 1 speichert den originalen InfiRay-Sensorwert je Pixel. Die Matrix
wird bereits passend zur Anzeige orientiert. Die Konvertierung in Celsius
erfolgt beim Lesen und Auswerten.

Für eine Sicherung ThermoSuite auf allen zugreifenden Rechnern schließen und
den vollständigen Archivordner kopieren. Auf dem Zielsystem denselben Ordner
über den Parameter `--archiv` öffnen. Das Archiv kann private Metadaten
einschließlich GPS und Seriennummern enthalten.
