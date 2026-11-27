# Fremdkomponenten in ThermoSuite 0.4.0

Der ThermoSuite-eigene Programmcode steht unter GPL-3.0-only. Der
zugehörige Quellcode und die Build-Skripte dieser Version sind unter dem
[Tag v0.4.0](https://github.com/robertbuss85-stack/ThermoSuite/tree/v0.4.0)
verfügbar. Der vollständige Lizenztext liegt in `LICENSE`.

## Laufzeit

| Komponente | Version | Herkunft | Zweck | Lizenz |
|---|---|---|---|---|
| Qt Base | 6.11.2 | [Qt](https://code.qt.io/cgit/qt/qtbase.git/tag/?h=v6.11.2) | Core, Gui, Widgets, Sql, Qt Test, PDF, Druck, Plattform- und Formatplugins | Die verwendeten Bibliotheken sind unter LGPL-3.0 beziehungsweise den im Qt-Quellpaket genannten Alternativen verfügbar. Qt-Werkzeuge haben eigene Lizenzbedingungen. |
| SQLite | 3.53.4 im Windows-Kit | [SQLite](https://sqlite.org/copyright.html) | Datenbank über das QSQLITE-Plugin | Public Domain |
| ExifTool von Phil Harvey | 13.64 lokal geprüft | [ExifTool](https://github.com/exiftool/exiftool/tree/13.64) | Separates Programm für den Metadatenadapter. Für neue Archivimporte erforderlich. | Perl Artistic License oder GPL gemäß dem ExifTool-Lizenztext |

ThermoSuite bindet die Qt-Bibliotheken dynamisch. Bei Weitergabe des Qt-Laufzeitpakets
sind die zugehörigen Lizenzhinweise, der korrespondierende Quellcode beziehungsweise
eine nach der Lizenz zulässige Bereitstellung und der Austausch der Qt-Bibliotheken
zu berücksichtigen. Der Qt-Quellstand ist bei
[Qt 6.11.2](https://download.qt.io/official_releases/qt/6.11/6.11.2/submodules/) erhältlich.
Das [Qt-SBOM](https://doc.qt.io/qt-6.11/sbom.html) beschreibt die Qt-internen
Drittkomponenten und deren Lizenzen. Im Windows-Paket liegt die zugehörige
SPDX-Datei im Ordner licenses.

Die portable Windows-Ausgabe enthält ExifTool 13.64 einschließlich des
zugehörigen Strawberry-Perl-Laufzeitpakets 5.32.1.1. Der Windows-Port stammt
von [Oliver Betz](https://oliverbetz.de/pages/Artikel/ExifTool-for-Windows).
Die Laufzeitlizenzen liegen in `bin/exiftool_files`. Die Quellstände und
Build-Informationen sind bei [ExifTool 13.64](https://github.com/exiftool/exiftool/tree/13.64),
[Perl 5.32.1](https://github.com/Perl/perl5/tree/v5.32.1) und
[Strawberry Perl 5.32.1.1](https://strawberryperl.com/release-notes/5.32.1.1-64bit.html)
verfügbar.
Die von Microsoft bereitgestellten Visual C++ 2022 Redistributable DLLs
stellen die Windows-C++-Laufzeit für MSVC v143 bereit. Quelle und
Redistributionsbedingungen dokumentiert
[Microsoft](https://learn.microsoft.com/cpp/windows/redistributing-visual-cpp-files).

Die optionalen Online-Modi greifen auf die Dienste von OpenAI zu. Unter
Linux und macOS verwendet die Prüfung der JWT-Signatur die Systembibliothek
OpenSSL 3 (Apache-2.0). [OpenSSL-Lizenz](https://www.openssl.org/source/license.html).

## Recherche

- [ks00x/p2proviewer](https://github.com/ks00x/p2proviewer) beschreibt die Extraktion
  aus App-JPEGs. Im Repository war keine Lizenz ausgewiesen. Die Implementierung
  von ThermoSuite verwendet eigene Logik.
- [LeoDJ/P2Pro-Viewer](https://github.com/LeoDJ/P2Pro-Viewer) (MIT) behandelt
  insbesondere den Kamerastream. Als Hintergrundmaterial gelesen.
- [InfiRay-Tags](https://github.com/exiftool/exiftool/blob/13.64/html/TagNames/InfiRay.html)
  dokumentieren die Strukturfelder. Die Feldbeschreibung und die lokalen
  Originalaufnahmen bilden die Grundlage des eigenen IJPEG-Decoders.
- [thermview](https://github.com/v0l/thermview) (GPL-3.0) wurde als
  Vergleichsprojekt angesehen.
- [OpenCV](https://github.com/opencv/opencv) (Apache-2.0) und
  [Qwt](https://qwt.sourceforge.io/) (Qwt License 1.0) wurden für Bildverarbeitung
  beziehungsweise Diagramme geprüft. Qt deckt den ersten Meilenstein ab.
