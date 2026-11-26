# Architektur

| Modul | Aufgabe |
|---|---|
| ThermoCore | Originale Sensorwerte, Celsius-Konvertierung, Statistik und Matrixformat |
| ThermoDecoders | Kamera-Interface und nativer InfiRay-IJPEG-Decoder |
| ThermoArchive | SQLite-Schema, Integritätsprüfung, SHA-256-Deduplikation und ExifTool-Aufruf |
| ThermoMeasurements | Messgeometrien, Extremwerte, Histogramm, Profile und versionierte Markierungen |
| ThermoRendering | Farbpaletten, Temperaturskalen und Präsentations-JPG |
| ThermoReports | Berichtsvorlagen, Mehrbildberichte und Seitenlayout mit QTextDocument und QPdfWriter |
| ThermoDesktop | QMainWindow, verschiebbare Docks, Tabs, Projektbaum und QGraphicsView |
| ThermoCLI | Optionales Build-Ziel für Prüfung und Statistik einer lokalen Datei |

Der Decoder liefert die orientierte Matrix. Sowohl Original-JPEG als auch
radiometrische Darstellung verwenden im Graphics View denselben
Sensorkoordinatenraum. Temperaturabfragen indizieren die Rohwertmatrix. Das
archivierte JPEG, die Matrix und die Messpunkte sind getrennte Daten.

ExifTool wird mit QProcess, JSON-Argumenten, deaktivierter Benutzerkonfiguration,
Absolutpfad und Zeitlimit aufgerufen. Archivimport läuft in diesem Meilenstein
synchron. Originale und generierte Ausgaben bleiben lokal.
