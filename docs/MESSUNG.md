# Messung und Bericht

Alle Temperaturen werden aus dem orientierten Sensorfeld bestimmt.
Paletten, Zoom und Isothermen beeinflussen die Anzeige. Rechteckgrenzen
sind inklusive. Bei Ellipsen werden die Zentren der Sensorpixel geprüft.
Polygone schließen die rasterisierten Randlinien ein. Linien und
Mehrsegmentprofile tasten diskrete, aufeinanderfolgende Sensorpixel ab und
geben den kumulativen Abstand in Sensorpixeln an. Bei identischen
Extremwerten in Bild und Fläche gewinnt das erste Pixel in Zeilenreihenfolge.
Punkt-zu-Punkt-ΔT ist A minus B in Kelvin.

Die Paletten Eisen/Ironbow, Weiß heiß, Schwarz heiß, Regenbogen,
Regenbogen HC, Arktis, Lava, Kühl und Warm verwenden eigene Farbverläufe
für verbreitete Darstellungsfamilien:
[FLIR-Palettenübersicht](https://docs.flir.com/T810413/en-US/latest/s09.html)
und [FLIR Report Studio](https://support.flir.com/docdownload/assets/web/27eh/en-us/).
Als Funktionsreferenz für Messformen, Profile, Histogramme, Isothermen
und wiederholte Berichtsbereiche dient das
[Testo-IRSoft-Handbuch](https://static.testo.com/image/upload/Instruction-manual-and-Software/Instruction-manuals/testo-irsoft-bedienungsanleitung.pdf).

Die Berichtsseiten enthalten wahlweise mehrere Thermogramme mit
Bildbeschreibungen, Messwerttabellen, ausgewählten Kamera-Metadaten und
Diagrammen. Logo, Kopf-/Fußzeile und Seitennummer werden auf jeder
Seite ausgegeben. Die Freitextfelder stehen in der Vorlagenreihenfolge am
Berichtsanfang. Die Berichtsvorlagen und finalen PDFs wandern beim Kopieren
des gesamten Archivs mit.
