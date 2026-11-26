# ThermoSuite

ThermoSuite ist eine Desktopanwendung zum Auswerten von Wärmebildern und
Erstellen von PDF-Prüfberichten. Archiv, Messwerkzeuge und Berichtsexport
funktionieren offline. Die KI-Bildbewertung ist optional.

## Einstieg

1. ThermoSuite nach der [Build-Anleitung](BUILD.md) für Windows, Linux oder
   macOS bauen. Für den Import wird [ExifTool](https://exiftool.org/install.html)
   benötigt.
2. Unter Windows `dist/ThermoSuite/bin/ThermoSuite.exe` starten, unter Linux
   `dist/ThermoSuite/bin/ThermoSuite` und unter macOS das App-Bundle.
3. Über **JPG importieren** eine Originalaufnahme öffnen. Für eine Serie
   **Ordner importieren** verwenden.

## Kamera-Kompatibilität und Mitmachen

Der radiometrische Import ist für InfiRay P2 / P2 Pro mit Original-JPEGs
der Android-App im Format IJPEG 0.2.2.0 geprüft. Weitere Kameramodelle und
Hersteller sind willkommen. Mit einer neutralen radiometrischen Originaldatei
und Referenzwerten aus der Herstellersoftware lässt sich ein neuer Decoder
prüfen. Bitte die Originaldatei als ZIP an das öffentliche GitHub-Issue anhängen.

[Kamerabeispiel einreichen](https://github.com/robertbuss85-stack/ThermoSuite/issues/new?template=01-kamera-kompatibilitaet.yml) ·
[Feature vorschlagen](https://github.com/robertbuss85-stack/ThermoSuite/issues/new?template=02-feature-wunsch.yml) ·
[Hinweise zum Einreichen](CONTRIBUTING.md)

## Wärmebilder auswerten

1. Ein Projekt auswählen oder anlegen. JPGs über die Werkzeugleiste, per
   Drag-and-drop oder über den Ordnerimport einlesen.
2. Ein Bild im Projektarchiv doppelt anklicken. Oben zwischen Original-JPEG und
   radiometrischer Ansicht wechseln, eine von neun Paletten wählen und die
   Temperaturskala automatisch oder manuell einstellen.
3. Unter dem Bildmodus das Werkzeug wählen. Für Punkte oder Textnotizen klicken.
   Für Linien, Rechtecke, Ellipsen, Bereichsextrema, ΔT, Pfeile und Freihand ziehen.
   Bei Polygonen und Mehrsegmentprofilen die Eckpunkte anklicken und mit Enter
   oder Doppelklick abschließen. Esc bricht die Eingabe ab.
4. **Messung** enthält das bildweite Maximum und Minimum, die Isotherme sowie
   Befehle zum Verschieben von Markierungen und Beschriftungen. Die Messliste
   zeigt die Ergebnisse. Linienprofile und Histogramme für das Gesamtbild
   oder den ausgewählten Bereich lassen sich als CSV ausgeben. Ein Doppelklick auf eine Textnotiz öffnet deren Bearbeitung.
5. Das Mausrad zoomt. Rechte oder mittlere Maustaste verschiebt den Ausschnitt.
   „Einpassen“ zeigt das vollständige Bild. Dunkelmodus und Docks liegen im Menü
   **Ansicht**.

![Radiometrische Ansicht einer echten Kettenzug-Aufnahme mit Messpunkten, Extremwerten und Linienprofil](docs/screenshots/waermebild.png)

## Berichte einrichten und exportieren

- Unter **Bericht → Berichtsvorlagen** eine Vorlage laden, einen Namen vergeben,
  Firmenlogo, Berichtstitel, Kopf- und Fußzeile einstellen und die Freitextfelder
  mit optionalen Vorgabewerten definieren. Die Reihenfolge der Felder ist
  einstellbar. Ein anderer Name speichert eine zusätzliche Vorlage.
- Unter **Bericht → Bericht erstellen** die Vorlage und ein Titelbild
  auswählen. Das Titelbild wird aus dem Sensorraster ohne Markierungen
  gerendert. Im Reiter **Bildseiten** die gewünschten Archivbilder links am
  Vorschaubild per Checkbox auswählen. Ein Klick auf das Vorschaubild schaltet
  die Auswahl ebenfalls um. Bildbeschreibung und Freitext können je Bild
  ergänzt werden.
- Dem Deckblatt folgt eine Seite je ausgewähltem Bild mit Messungen,
  Anmerkungen und ausgewählten Bilddaten. Umfangreiche Texte erhalten eigene
  Seiten. Befund und Empfehlung erscheinen am Schluss.
- Vorschau prüfen und PDF speichern. Der exportierte PDF-Stand wird zusätzlich im
  lokalen Archiv gespeichert und kann über **Archivierte Berichte** erneut
  ausgegeben werden. Spätere Änderungen an Bildern oder Vorlagen ändern diesen
  Stand nicht.

![Berichtsdialog mit separatem Titelbild und zwei ausgewählten Bildseiten aus echten Wärmeaufnahmen](docs/screenshots/bericht-auswahl.png)

## KI-Bildbewertung

Unter **Einstellungen → KI-Bewertung** wählst du den Bewertungsweg.

- **ChatGPT Free** übergibt den Prompt und das gerenderte Wärmebild manuell.
  Die Modellauswahl erfolgt in ChatGPT.
- **OpenAI-API** nutzt deinen eigenen Schlüssel. Schlüssel eingeben,
  **Modelle laden**, ein Bildmodell auswählen und speichern. Die Abrechnung
  erfolgt über das OpenAI-Projekt dieses Schlüssels.
- **ChatGPT-Konto** nutzt den berechtigten Tarif des angemeldeten Kontos.
  Anmeldung und Freigabe erfolgen im Systembrowser. Die App lädt die
  Bildmodelle aus dem Katalog des verbundenen Kontos.

**Bild bewerten** öffnet den Dialog mit Prüffrage, Betriebszustand,
Aufnahmebedingungen und eigenen Hinweisen. Übertragen werden das gerenderte
Wärmebild, die sichtbaren Messwerte und die freigegebenen Dialogangaben.
Befund und Empfehlung können nach Prüfung als Entwurf gespeichert und im
Abschluss eines Berichts übernommen werden.

Die Online-Modi benötigen eine Internetverbindung. Windows schützt die
lokalen Zugangsdaten mit DPAPI. Unter Linux und macOS liegen sie außerhalb
des Projektarchivs im lokalen Benutzerprofil mit Zugriffsrechten 0600.
Für die Anmeldung startet ThermoSuite vorübergehend einen OAuth-Callback
auf der lokalen Loopback-Adresse.
[OpenAI-Modellkatalog](https://developers.openai.com/api/reference/resources/models/methods/list) ·
[Sign in with ChatGPT](https://developers.openai.com/siwc/token-sharing-open-source).

Zum Archivimport wird [ExifTool](https://exiftool.org/install.html) benötigt.
Das portable Windows-Paket kann ExifTool enthalten. Die Anwendung sucht es
neben der ausführbaren Datei und im Suchpfad. THERMOSUITE_EXIFTOOL kann
einen absoluten Pfad vorgeben. Mit `ThermoSuite --archiv <Ordner>` lässt
sich ein bestimmtes Archiv öffnen.

[Build und Tests](BUILD.md) · [Architektur](ARCHITECTURE.md) ·
[IJPEG-Decoder](docs/IJPEG.md) · [Archivformat](docs/ARCHIV.md) ·
[Roadmap](ROADMAP.md) · [Fremdkomponenten](THIRD_PARTY_NOTICES.md)
