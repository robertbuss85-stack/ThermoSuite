# Build und Tests

Benötigt werden Git, CMake ab 3.24, ein C++20-Compiler, Qt 6.11.2 mit Qt Base,
Qt Test und QSQLITE sowie ExifTool für lokale Importtests. Windows nutzt
MSVC 2022 x64 und das Windows SDK. Linux/macOS verwenden Ninja mit GCC oder
Clang. Für Linux und macOS braucht der Build zusätzlich OpenSSL 3 für die
Prüfung signierter Anmeldetokens. Windows verwendet CNG und DPAPI aus dem
Windows-SDK. Für das Linux-Deployment werden Qt-Laufzeitabhängigkeiten und
patchelf benötigt.

## Windows

```powershell
$env:THERMOSUITE_QT = 'C:/Pfad/zu/Qt/6.11.2/msvc2022_64'
$env:Path = "$env:THERMOSUITE_QT/bin;$env:Path"
$env:THERMOSUITE_EXIFTOOL = 'C:/Pfad/zu/exiftool.exe'
cmake --preset windows
cmake --build --preset windows --parallel
ctest --preset windows
cmake --install build/windows --config Release --prefix dist/ThermoSuite
```

Die Startdatei liegt unter `dist/ThermoSuite/bin/ThermoSuite.exe`. Die
Qt-Bibliotheken und Plugins werden vom Qt-Deployment-Skript installiert.
Für ein Windows-Paket mit ExifTool kann bei der Konfiguration zusätzlich
THERMOSUITE_EXIFTOOL_BUNDLE auf das ausgepackte ExifTool-Windows-Paket mit
exiftool.exe und exiftool_files gesetzt werden.

## Linux und macOS

```sh
export THERMOSUITE_QT=/pfad/zum/qt-kit
export PATH="$THERMOSUITE_QT/bin:$PATH"
cmake --preset unix
cmake --build --preset unix --parallel
ctest --preset unix
cmake --install build/unix --config Release --prefix dist/ThermoSuite
```

Auf macOS liegt ThermoSuite als App-Bundle vor. Unter Linux startet
`dist/ThermoSuite/bin/ThermoSuite`. Das Zielsystem benötigt die systemseitigen
Qt-Laufzeitabhängigkeiten, insbesondere X11/XCB oder eine passende Desktopumgebung.

In der Standardkonfiguration laufen synthetische Tests ohne private Daten.
Mit `-DTHERMOSUITE_FIXTURES_DIR=<Ordner>` prüft CTest zusätzlich alle
`Xinf_*.jpg` im privaten Prüfsatz sowie Import, Archiv, Messpunkte und Export.
`-DTHERMOSUITE_REFERENCE_NAME=<Dateiname>` bestimmt das Bild für
die hinterlegten Temperaturvergleichswerte, standardmäßig `reference.jpg`.
Für diese Tests muss der private Prüfsatz vorliegen und ExifTool erreichbar sein.

Der GitHub-Actions-Workflow baut auf Windows, Linux und macOS und erzeugt
portable Archivpakete. ExifTool kann separat installiert werden. Signierung
und macOS-Notarisierung sind für diesen Entwicklungsstand nicht eingerichtet.

## Verifikation

Getestet auf Windows 11 x64 mit MSVC 19.44, Windows SDK 10.0.26100,
Qt 6.11.2, CMake/CTest 4.5.1 und ExifTool 13.64. Beide CTest-Läufe
sind erfolgreich. Der Datensatz aus neun privaten IJPEG-Aufnahmen
einschließlich der Referenz wurde erfolgreich geprüft.
Linux und macOS sind im Workflow konfiguriert. Ein Lauf auf diesen
Systemen steht aus.
