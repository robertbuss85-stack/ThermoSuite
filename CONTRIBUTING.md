# Zu ThermoSuite beitragen

## Kamerakompatibilität

Für neue Kameras helfen ein bis drei frische, radiometrische Testaufnahmen.
Fotografiere ein neutrales Motiv mit einem warmen und einem kühleren Bereich,
zum Beispiel eine Tasse warmes Wasser auf einer unauffälligen Arbeitsfläche.
Deaktiviere möglichst den Standortzugriff der Kamera-App und prüfe vor dem
Hochladen sowohl das Bild als auch seine Metadaten, etwa mit
`exiftool -a -G1 -s aufnahme.jpg`. Wähle eine Aufnahme, die du öffentlich
teilen darfst und die keine vertraulichen Motive, Standorte oder Kennungen
enthält.

1. Öffne das Formular **Kamerabeispiel und Kompatibilität**.
2. Gib Hersteller, Modell, Aufnahme-App beziehungsweise Firmware, Dateiformat
   und Aufnahmemodus an.
3. Packe die unveränderten Originaldateien in eine ZIP-Datei und hänge diese
   im Formular an. Kameras können das Temperaturraster in eigenen
   Dateisegmenten speichern. Umwandeln, erneutes Speichern oder Entfernen von
   Metadaten kann diese Daten verändern.
4. Wenn möglich, gib zum Abgleich Bildminimum, Bildmaximum und einen
   Temperaturpunkt mit Position an. Ein Screenshot der Herstellersoftware
   mit sichtbarer Skala und Messposition hilft bei der Zuordnung.

Die Issues und ihre Anhänge sind öffentlich. Ob die Datei später zusätzlich
als öffentlicher Testdatensatz ins Repository aufgenommen werden darf, kannst
du im Formular separat angeben.

[Kamerabeispiel einreichen](https://github.com/robertbuss85-stack/ThermoSuite/issues/new?template=01-kamera-kompatibilitaet.yml)

## Feature-Wünsche

Beschreibe, bei welcher Arbeit dir eine Funktion fehlt und wie der gewünschte
Ablauf aussehen soll. Beispiele aus der täglichen Prüfung, der Bildauswertung
oder der Berichterstellung helfen dabei, den Vorschlag einzuordnen.

[Feature vorschlagen](https://github.com/robertbuss85-stack/ThermoSuite/issues/new?template=02-feature-wunsch.yml)
