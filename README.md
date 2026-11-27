# ThermoSuite

ThermoSuite ist eine Desktopanwendung zur Auswertung radiometrischer Wärmebilder und zum Erstellen von PDF-Prüfberichten. Messungen, Archiv und Berichtsexport funktionieren offline. Die KI-Bildbewertung ist optional.

**[Windows-Version herunterladen](https://github.com/robertbuss85-stack/ThermoSuite/releases/latest)** · **[Bedienungsanleitung auf Deutsch](docs/BEDIENUNGSANLEITUNG.de.md)** · **[English user guide](docs/USER-GUIDE.en.md)**

1. Unter Windows das Release-ZIP vollständig entpacken und `ThermoSuite/bin/ThermoSuite.exe` starten.
2. Über **JPG importieren** eine radiometrische Originalaufnahme öffnen. **Ordner importieren** liest eine Bildserie ein.
3. Temperaturpunkte und Bereiche messen, Profile und Histogramme auswerten, optional ein Klarbild ausrichten und über **Bericht erstellen** einen PDF-Bericht zusammenstellen.

Der radiometrische Import ist für InfiRay P2 / P2 Pro mit Original-JPEGs der Android-App im Format IJPEG 0.2.2.0 geprüft. Kamerabeispiele anderer Hersteller und Feature-Wünsche sind willkommen.

[Neues Kamerabeispiel einreichen](https://github.com/robertbuss85-stack/ThermoSuite/issues/new?template=01-kamera-kompatibilitaet.yml) · [Feature vorschlagen](https://github.com/robertbuss85-stack/ThermoSuite/issues/new?template=02-feature-wunsch.yml) · [Hinweise zum Einreichen](CONTRIBUTING.md)

![Radiometrische Ansicht einer echten Kettenzug-Aufnahme mit Messpunkten, Extremwerten und Linienprofil](docs/screenshots/waermebild.png)

## Quellcode und Lizenz

Der ThermoSuite-Quellcode steht unter der [GNU General Public License, Version 3](LICENSE) (`GPL-3.0-only`). Die gewerbliche Nutzung, etwa für bezahlte Prüfberichte, ist erlaubt. Bei Weitergabe gelten die GPLv3 und ihre Vorgaben zum Quellcode. Fremdkomponenten haben eigene Lizenzbedingungen.

[Build und Tests](BUILD.md) · [Architektur](ARCHITECTURE.md) · [IJPEG-Decoder](docs/IJPEG.md) · [Archivformat](docs/ARCHIV.md) · [Roadmap](ROADMAP.md) · [Fremdkomponenten](THIRD_PARTY_NOTICES.md)
