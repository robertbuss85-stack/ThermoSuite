# Arbeitsvereinbarung für ThermoSuite

- ThermoSuite verwendet C++20, Qt 6 Widgets, Qt SQL, QGraphicsView, QPainter,
  QImage, Qt Test und CTest. Prüfe die lokal verfügbare Toolchain vor dem Build.
- Originalaufnahmen bleiben schreibgeschützt in einem privaten Ordner außerhalb
  des Git-Repositorys. Verwende für lokale Tests THERMOSUITE_FIXTURES_DIR.
  Übernimm keine GPS-Daten, Seriennummern, Archive oder Fotos in Commits und CI.
- Temperaturmessungen erfolgen auf ganzzahligen Sensorpixelkoordinaten.
  Unbestätigte IJPEG-Versionen, Formate und Orientierungscodes brauchen
  dokumentierte Evidenz und passende Tests, bevor sie dekodiert werden.
- Prüfe Lizenz und Herkunft, bevor du Fremdcode übernimmst. Dokumentiere
  Laufzeitkomponenten und den tatsächlich getesteten Betriebssystemstand.
