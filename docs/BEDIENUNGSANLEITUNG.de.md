# ThermoSuite 0.4.0 · Bedienungsanleitung

[English manual](USER-GUIDE.en.md) · [Windows-Download und Quellcode](https://github.com/robertbuss85-stack/ThermoSuite/releases/tag/v0.4.0)

ThermoSuite analysiert radiometrische Wärmebilder und erstellt PDF-Prüfberichte. Die Screenshots zeigen echte Aufnahmen. Alle Bildnamen in den Screenshots wurden für die Anleitung neu vergeben.

## 1. Starten und Bilder importieren

1. Unter Windows die ZIP vollständig entpacken und `ThermoSuite/bin/ThermoSuite.exe` starten. Das Windows-Paket enthält ExifTool. Wer die Anwendung selbst baut, findet die Schritte für Windows, Linux und macOS in der [Build-Anleitung](../BUILD.md).
2. Über **Datei → Neues Projekt** einen Namen und bei Bedarf Kunde, Prüfobjekt und Beschreibung eingeben. Das ausgewählte Projekt ist das Importziel.
3. Über **JPG importieren** Einzeldateien auswählen, über **Ordner importieren** die JPGs eines Ordners einlesen oder Dateien auf das Fenster ziehen. Einen Ordnerimport bei Bedarf je Unterordner wiederholen.
4. Ein Bild im Projektarchiv doppelt anklicken. Mehrere Bilder können als Tabs geöffnet, durch Ziehen umsortiert und einzeln geschlossen werden.

Unterstützt werden die geprüften radiometrischen InfiRay-P2-/P2-Pro-Original-JPEGs der Android-App mit IJPEG 0.2.2.0. Ein gewöhnliches Foto oder ein Präsentations-JPG enthält das dafür benötigte Temperaturraster nicht. ThermoSuite meldet Dateien, die beim Import abgelehnt wurden.

## 2. Projektarchiv und Bildansicht

- **Strg+F** setzt den Fokus auf die Archivsuche. Sie durchsucht Projektname, Kunde, Prüfobjekt, Beschreibung und Dateiname. Das **×** im Feld hebt den Filter auf.
- **Alt+←** und **Alt+→** wechseln zum vorherigen oder nächsten sichtbaren Bild im Projekt. Ein Doppelklick auf ein Suchergebnis öffnet dieses direkt.
- **Radiometrisch** berechnet die Ansicht aus dem Temperaturraster. **Original-JPEG** zeigt die von der Kamera gespeicherte Ansicht. Die Fußzeile zeigt Rastergröße, Minimum, Maximum und Mittelwert. Beim Überfahren des Wärmebilds stehen Sensorposition und Temperatur in der Statusleiste.
- Das Mausrad zoomt. Mit gedrückter rechter oder mittlerer Maustaste lässt sich der Ausschnitt verschieben. **Einpassen** stellt die Gesamtansicht wieder her.
- Unter **Ansicht** lässt sich das dunkle Design umschalten. Dort kannst du auch Projektarchiv, Messungen und Notizen oder Metadaten ein- und ausblenden.
- In der radiometrischen Ansicht stehen neun Paletten zur Wahl. **Eisen / Ironbow**, **Weiß heiß**, **Schwarz heiß**, **Regenbogen**, **Regenbogen HC**, **Arktis**, **Lava**, **Kühl** und **Warm**. Mit **Skala → Manuell** legst du Unter- und Obergrenze fest. Gleiche Grenzen erleichtern den visuellen Vergleich mehrerer Bilder. Die Anzeigeinstellungen ändern die gemessenen Werte nicht.

![Wärmebild eines Kettenzugs mit Temperaturpunkt, Extremwerten und Linienprofil](screenshots/waermebild.png)

## 3. Klarbild anzeigen und ausrichten

Ein erkanntes eingeblendetes InfiRay-Klarbild schaltet zusätzliche Bildmodi frei.

| Modus | Verwendung |
|---|---|
| **Klarbild** | Foto separat betrachten |
| **Nebeneinander** | Wärmebild links und Klarbild rechts vergleichen |
| **Überlagert** | Deckkraft des Klarbilds regeln. Anfangs bleibt das Klarbild an der Position der Kameraeinblendung. Nach einem gespeicherten Zuschnitt liegt der gewählte Ausschnitt über dem Wärmebild. |

**Klarbild zuschneiden** öffnet eine Vergleichsansicht. Ziehe das Klarbild rechts mit gedrückter linker Maustaste oder nutze die Regler **Horizontal** und **Vertikal**. Mit **Wärmebild über Klarbild einblenden** lassen sich markante Konturen direkt übereinander vergleichen. Nutze **Zoom**, um die Motivgröße anzupassen. Wenn beim Verschieben kein Rand frei ist, zoomt ThermoSuite leicht hinein. **Mittig zurücksetzen** stellt den mittigen Ausschnitt wieder her. **Zuschnitt speichern** speichert die Einstellung beim Bild. Der Ausschnitt hat das Seitenverhältnis des Wärmerasters. Durch Parallaxe können nahe und ferne Strukturen unterschiedlich versetzt bleiben. Temperaturwerte gehören immer zum IR-Raster.

![Vergleich von Wärmebild und Klarbild einer Fassade](screenshots/klarbild-zuschnitt.png)

## 4. Temperaturen messen und Bilder beschriften

Wähle das Messwerkzeug unterhalb des Bildmodus. **Esc** bricht eine laufende Eingabe ab.

| Werkzeug | Bedienung und Ergebnis |
|---|---|
| **Temperaturpunkt** | Klicken. Die Temperatur des Sensorpixels erscheint in der Messliste. |
| **Linienprofil** | Von Start zu Ende ziehen. Zeigt den Temperaturverlauf entlang der Linie. |
| **Mehrsegmentprofil** | Eckpunkte anklicken und mit **Enter** oder Doppelklick abschließen. |
| **Rechteck**, **Ellipse** | Bereich aufziehen. Zeigt Minimum, Maximum und Mittelwert. |
| **Polygon** | Eckpunkte anklicken und mit **Enter** oder Doppelklick abschließen. Die Statistik bezieht sich auf die eingeschlossene Fläche. |
| **Maximum / Minimum im Bereich** | Rechteck aufziehen. Der heißeste beziehungsweise kälteste Sensorpunkt darin wird markiert. |
| **Temperaturdifferenz (ΔT)** | Von Punkt A zu Punkt B ziehen. Ergebnis ist A minus B in Kelvin. |
| **Pfeil**, **Freihand** | Aufziehen beziehungsweise mit gedrückter Maustaste zeichnen. |
| **Textnotiz** | Position anklicken und Text eingeben. Ein Doppelklick auf den Eintrag in der Messliste bearbeitet ihn. |

Über **Messung** oder die Werkzeugleiste markierst du **Maximum im Bild** und **Minimum im Bild**. Unter **Isotherme einstellen** kannst du ein Intervall, eine untere oder eine obere Schwelle wählen. Passende Sensorpixel werden magenta hervorgehoben.

Zum Verschieben zuerst den Eintrag in **Messungen und Notizen** auswählen. **Markierung verschieben** versetzt die Geometrie, **Beschriftung verschieben** nur das Textfeld. Die neue Position im Wärmebild anklicken. **Markierung entfernen** löscht den gewählten Eintrag. **Strg+Z** und der Menübefehl **Wiederholen** nutzen den Änderungsverlauf des geöffneten Bilds.

- **Linienprofil…** zeigt die Kurve des ausgewählten Linien- oder Mehrsegmentprofils. Der Abstand ist in Sensorpixeln angegeben.
- **Histogramm…** zeigt bei gewählter Flächenmarkierung deren Temperaturverteilung, sonst die Verteilung im Gesamtbild.
- Beide Diagramme haben **CSV exportieren**. Profile liefern Abstand und Temperatur, Histogramme Temperaturklassen und Pixelanzahl.
- **Datei → Präsentations-JPG** speichert die radiometrische Darstellung mit Palette, Skala und Markierungen zum Ansehen und Weiterverwenden.

## 5. Berichtsvorlage anlegen

1. **Bericht → Berichtsvorlagen** öffnen und die Vorlage laden, die als Ausgangspunkt dienen soll.
2. Vorlagenname und Berichtstitel eintragen. Ein neuer Name speichert eine zusätzliche Vorlage.
3. Optional Firmenlogo auswählen oder entfernen. Die Kopfzeile erlaubt bis zu vier Zeilen und 250 Zeichen, die Fußzeile eine Zeile mit bis zu 140 Zeichen. Logo, Kopfzeile, Fußzeile und Seitennummer erscheinen auf den Berichtsseiten.
4. Freitextfelder hinzufügen, benennen, entfernen oder mit **Nach oben** und **Nach unten** sortieren. Vorgabewerte bleiben beim Erstellen eines konkreten Berichts editierbar. Die Felder **Befund** und **Empfehlung** stehen im Abschluss. Speichere die Vorlage.

![Editor für Berichtsvorlagen, Kopfzeile, Logo und Freitextfelder](screenshots/berichtsvorlage.png)

## 6. Mehrseitigen PDF-Bericht erstellen

1. **Bericht → Bericht erstellen** öffnen. Vorlage, Berichtstitel und optional ein **Titelbild** auswählen. Das Titelbild wird auf dem Deckblatt aus dem Wärmeraster ohne Messanmerkungen dargestellt. Die übrigen Deckblattfelder im Reiter **Deckblatt** ausfüllen.
2. Im Reiter **Bildseiten** die gewünschten Bilder über Checkbox oder Vorschaubild markieren. Der Namensfilter und **Sichtbare auswählen** beziehungsweise **Sichtbare abwählen** helfen bei Serien. Ausgefilterte Häkchen bleiben erhalten. Der Zähler umfasst alle ausgewählten Bilder.
3. Je Bild eine Bildbeschreibung und optional einen Freitext eingeben. Für zusätzliche Diagrammseiten die Option für Linienprofile und Histogramme einschalten.
4. Unter **Kamera-Metadaten** die benötigten Felder auswählen. GPS-Koordinaten sind auswählbar und sollten nur bei Bedarf in den Bericht. Unter **Abschluss** Befund und Empfehlung eingeben oder einen gespeicherten KI-Entwurf für das aktuelle Bild übernehmen.
5. Mit **OK → Vorschau** das Layout kontrollieren und mit **PDF speichern** exportieren.

![Berichtsfilter mit Sammelauswahl und getrenntem Titelbild](screenshots/bericht-auswahl.png)

Nach dem Deckblatt erhält jedes Bild eine eigene Bildseite. Ein erkanntes Klarbild steht verkleinert rechts neben dem Wärmebild. Die Seite enthält die Messwerttabelle sowie gegebenenfalls Metadaten und Bildtext. Inhalte, die nicht auf die DIN-A4-Seite passen, folgen auf eigenen Seiten. Befund und Empfehlung stehen am Ende und werden bei Bedarf getrennt.

![PDF-Bildseite mit Wärmebild, Messwerten und kleinerem Klarbild](screenshots/bericht-bildseite.png)

Der Export speichert außerdem einen festen PDF-Stand im Projektarchiv. Über **Bericht → Archivierte Berichte** kannst du ihn später erneut als PDF speichern. Änderungen an Vorlage oder Messungen wirken sich erst auf neue Berichte aus.

## 7. Optionale KI-Bildbewertung

Unter **Einstellungen → KI-Bewertung** den Bewertungsweg wählen. Mit **KI-Bewertung deaktiviert** bleibt der übrige Arbeitsablauf verfügbar.

| Weg | Einrichtung und Nutzung |
|---|---|
| **ChatGPT Free · manuelle Übergabe** | Im Bewertungsdialog unter **Übergabe** den Prompt kopieren und ChatGPT öffnen. Prompt einfügen, anschließend das Wärmebild aus der Zwischenablage einfügen oder als PNG hochladen. Das Modell wird in ChatGPT gewählt. Antwort im Reiter **Auswertung** in Befund und Empfehlung übernehmen. |
| **OpenAI-API · eigener Schlüssel** | Eigenen Schlüssel eingeben, **Modelle laden**, ein Bildmodell wählen und speichern. **Entfernen** löscht den gespeicherten Schlüssel. Die Abrechnung läuft über das zugehörige API-Projekt. |
| **ChatGPT-Konto · Tarif nutzen** | **Mit ChatGPT anmelden**, im Systembrowser freigeben, Modelle laden, Bildmodell wählen und speichern. Ein dafür berechtigtes Konto ist erforderlich. Über **Anderes Konto** oder **Abmelden** lässt sich die Verbindung wechseln oder trennen. |

Öffne das Wärmebild und wähle **Bild bewerten**. Der Reiter **Aufnahme** fragt Prüfobjekt, Fragestellung, Betrieb oder Last, Material, Abstand, Emissionsgrad, Umgebungs- und reflektierte Temperatur, Aufnahmebedingungen sowie Vergleichswerte oder Grenzwerte ab. Im Feld **Nutzerhinweise** ist Platz für Ergänzungen. Prüfe vorbelegte Kamerawerte.

In den Online-Modi prüfst du unter **Vorschau und Bewertung** die Eingaben und startest **Bild bewerten**. Übertragen werden die gerenderte Thermografieansicht, relevante Messwerte und deine Eingaben. Der Vorgang ist eine externe Übermittlung. Prüfe vorab, ob du Bild und Angaben dafür freigeben darfst. Prüfe die Antwort fachlich, bearbeite sie in **Auswertung** und speichere sie als Entwurf. Die Übernahme in den Bericht erfolgt im Reiter **Abschluss**.

![Manuelle KI-Übergabe mit echter Wärmebildvorschau](screenshots/ki-uebergabe.png)

## 8. Archiv sichern, Probleme lösen und beitragen

- Das Archiv enthält die Originaldateien, Messungen, Zuschnitte, Vorlagen, Entwürfe und gespeicherten PDFs. ThermoSuite vor einer Sicherung schließen und den gesamten Archivordner mit `archive.sqlite` und `originals/` kopieren. Ein verschobenes oder separates Archiv mit `ThermoSuite --archiv <Ordner>` öffnen. Beim Wechsel können absolute Pfade in Anführungszeichen stehen.
- Wenn der Import scheitert, zuerst das unveränderte Kamera-JPEG prüfen. Bei einem Eigenbau muss ExifTool neben der Programmdatei, im Suchpfad oder über `THERMOSUITE_EXIFTOOL` erreichbar sein.
- Das Klarbild-Menü erscheint nur für das erkannte InfiRay-Einblendungsformat. Für andere Formate sind echte Originale und Vergleichswerte aus der Herstellersoftware hilfreich.
- **Hilfe → Über ThermoSuite und Lizenzen** zeigt Programmversion und Lizenzinformationen. Über GitHub kannst du [Kamerabeispiele einreichen und Funktionen vorschlagen](../CONTRIBUTING.md).
