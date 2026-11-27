# ThermoSuite 0.4.0 · User guide

[Deutsche Anleitung](BEDIENUNGSANLEITUNG.de.md) · [Windows download and source code](https://github.com/robertbuss85-stack/ThermoSuite/releases/tag/v0.4.0)

ThermoSuite analyzes radiometric thermal images and produces PDF inspection reports. This guide shows real camera captures. File names were changed for the screenshots. The app currently uses German command labels, which appear alongside their English meaning in this guide.

## 1. Start the app and import images

1. On Windows, extract the entire ZIP file and run `ThermoSuite/bin/ThermoSuite.exe`. ExifTool is included. If you build your own copy, follow the [build instructions](../BUILD.md) for Windows, Linux or macOS.
2. Choose **Datei → Neues Projekt** (File → New project). Enter a project name and, optionally, a customer, inspection subject and description. Images are imported into the selected project.
3. Use **JPG importieren** (Import JPG) for individual files or **Ordner importieren** (Import folder) for a folder of JPEGs. You can also drag files onto the window. Import subfolders separately.
4. Double-click an image in the project archive to open it. Tabs can be rearranged by dragging or closed individually.

Radiometric support covers the tested InfiRay P2/P2 Pro original JPEGs from the Android app in IJPEG 0.2.2.0 format. Use the camera originals for temperature analysis. Photos and exported presentation JPEGs lack the required raster. ThermoSuite lists files it was unable to import.

## 2. Find images and control the view

- **Ctrl+F** focuses the archive search. It searches project names, customers, inspection subjects, descriptions and file names. Use **×** to clear the search.
- **Alt+←** and **Alt+→** move to the previous or next visible image in the project. Double-click a search result to open it directly.
- **Radiometrisch** (Radiometric) renders the sensor values. **Original-JPEG** displays the camera's stored view. The footer shows raster size, minimum, maximum and mean. Hover over a thermal image for the sensor coordinates and temperature in the status bar.
- Zoom with the mouse wheel. Pan with the right or middle mouse button. **Einpassen** (Fit) restores the full view.
- The **Ansicht** (View) menu controls the dark theme and the Project archive, Measurements and notes, and Metadata panels.
- The radiometric view offers Ironbow, White hot, Black hot, Rainbow, High-contrast rainbow, Arctic, Lava, Cool and Warm palettes. Choose **Skala → Manuell** (Scale → Manual) to enter temperature limits. Use the same limits for visual comparisons. Display settings leave the underlying measurements intact.

![Real thermal image of a chain hoist with a spot reading, extremes and a line profile](screenshots/waermebild.png)

## 3. View and align the visible-light reference

When ThermoSuite detects a supported InfiRay inset, it offers three additional modes.

| Mode | What it does |
|---|---|
| **Klarbild** (Visible image) | Shows the reference photo on its own |
| **Nebeneinander** (Side by side) | Shows the thermal image on the left and the reference on the right |
| **Überlagert** (Overlay) | Blends the visible image with adjustable opacity. Initially it uses the inset's original position. After saving a crop, it overlays that crop across the thermal image. |

Open **Klarbild zuschneiden** (Crop visible image). Drag the visible image on the right with the left mouse button or use the **Horizontal** and **Vertikal** sliders. Turn on **Wärmebild über Klarbild einblenden** to compare features directly in an overlay. Adjust **Zoom** to match their size. When there is no margin in the direction you move, ThermoSuite zooms in slightly. **Mittig zurücksetzen** resets the crop to the center. **Zuschnitt speichern** saves it with the image. The crop follows the thermal raster's aspect ratio. Features at different distances can still be offset because of parallax. Temperatures always refer to the thermal raster.

![Thermal and visible reference images of a facade in the crop dialog](screenshots/klarbild-zuschnitt.png)

## 4. Measure and annotate

Choose a tool below the image mode. Press **Esc** to cancel an operation in progress.

| Tool | How to use it |
|---|---|
| **Temperaturpunkt** (Spot) | Click a sensor pixel to read its temperature. |
| **Linienprofil** (Line profile) | Drag from start to end to sample the temperatures along a line. |
| **Mehrsegmentprofil** (Multi-segment profile) | Click the vertices, then press **Enter** or double-click to finish. |
| **Rechteck**, **Ellipse** (Rectangle, ellipse) | Drag to define a region and read its minimum, maximum and mean. |
| **Polygon** | Click the vertices, then press **Enter** or double-click. The statistics cover the enclosed region. |
| Local maximum or minimum | Draw a rectangle to mark its hottest or coldest sensor pixel. |
| Temperature difference (ΔT) | Drag from A to B. The result is A minus B in kelvin. |
| **Pfeil**, **Freihand** (Arrow, freehand) | Drag to draw an arrow or trace a freehand line. |
| **Textnotiz** (Text note) | Click a location and enter text. Double-click the entry in the measurement list to edit it. |

Use the **Messung** (Measurement) menu or toolbar to mark the global maximum or minimum. **Isotherme einstellen** (Set isotherm) highlights a range, values at or above a threshold, or values at or below a threshold in magenta.

To move a mark, select it in **Messungen und Notizen** and choose **Markierung verschieben**. To move just its label, choose **Beschriftung verschieben**. Click the new position. **Markierung entfernen** removes the selected mark. **Ctrl+Z** and **Wiederholen** (Redo) use the open image's edit history.

- **Linienprofil…** opens the graph for the selected line or multi-segment profile. Distance is measured in sensor pixels.
- **Histogramm…** plots the temperature distribution in the selected region or across the whole image.
- Both graphs offer **CSV exportieren** (Export CSV). Profiles provide distance and temperature. Histograms provide temperature bins and pixel counts.
- **Datei → Präsentations-JPG** exports a rendered JPEG with palette, scale and marks for viewing or sharing.

## 5. Create a report template

1. Open **Bericht → Berichtsvorlagen** (Report → Report templates) and load a starting template.
2. Enter a template name and report title. A new name creates an additional template.
3. Optionally add or remove a company logo. The header supports up to four lines and 250 characters. The footer supports one line and 140 characters. The logo, header, footer and page number appear on report pages.
4. Add, rename, remove or reorder text fields. Default values can be edited when creating a report. **Befund** (Findings) and **Empfehlung** (Recommendations) populate the closing section. Save the template.

![Report template editor showing header, logo and custom fields](screenshots/berichtsvorlage.png)

## 6. Create a multi-image PDF report

1. Open **Bericht → Bericht erstellen** (Report → Create report). Choose a template and title and select an optional **Titelbild** (Cover image). The cover image is rendered from the thermal raster without annotations. Complete the remaining cover fields on **Deckblatt** (Cover).
2. In **Bildseiten** (Image pages), select each image using its checkbox or thumbnail. The file-name filter and **Sichtbare auswählen** / **Sichtbare abwählen** select or clear the visible items. Selections hidden by the filter remain selected. The counter includes all selected items.
3. Enter an optional image description and note for each image. Enable the profile and histogram option to include additional chart pages.
4. Select fields under **Kamera-Metadaten** (Camera metadata) as needed. Include GPS only when appropriate. Enter findings and recommendations under **Abschluss** (Conclusion) or import a saved AI draft for the current image.
5. Choose **OK → Vorschau** (Preview) to check the layout, then **PDF speichern** (Save PDF).

![Report image filter and bulk selection with a separate cover image](screenshots/bericht-auswahl.png)

Each selected image has its own page after the cover. A detected reference photo appears at a smaller size to the right of the thermal image. Image pages include a measurement table and, when selected, metadata and notes. Content that exceeds the A4 page is placed on continuation pages. Findings and recommendations appear at the end and split across pages when needed.

![PDF image page with a thermal image, measurements and smaller visible reference](screenshots/bericht-bildseite.png)

Export also saves a fixed PDF copy in the archive. Use **Bericht → Archivierte Berichte** (Archived reports) to save that PDF again. Edits to a template or measurements affect subsequent reports.

## 7. Optional AI image assessment

Choose a workflow under **Einstellungen → KI-Bewertung** (Settings → AI assessment). **KI-Bewertung deaktiviert** turns off the AI feature. Image analysis and reporting can run offline.

| Mode | Setup and use |
|---|---|
| **ChatGPT Free · manuelle Übergabe** (Manual handoff) | In the **Übergabe** tab, copy the prompt and open ChatGPT. Paste the prompt, then paste the thermal image from the clipboard or upload its PNG. Choose the model in ChatGPT. Copy the results into the findings and recommendations fields under **Auswertung**. |
| **OpenAI-API · eigener Schlüssel** (Own API key) | Enter your key, click **Modelle laden** (Load models), select an image-capable model and save. **Entfernen** removes the stored key. Usage is billed through the API project tied to that key. |
| **ChatGPT-Konto · Tarif nutzen** (Use a ChatGPT account) | Click **Mit ChatGPT anmelden** (Sign in with ChatGPT), approve in your browser, load models, choose an image-capable model and save. An eligible account is required. Use **Anderes Konto** or **Abmelden** to switch or disconnect. |

Open a thermal image and select **Bild bewerten** (Assess image). The **Aufnahme** tab asks about the subject, inspection question, load or operating state, material, distance, emissivity, ambient and reflected temperature, capture conditions, and comparison or limit values. Use the **Nutzerhinweise** field for additional context. Verify prefilled camera values.

In an online mode, review the preview and start the assessment. ThermoSuite sends the rendered thermal image, relevant measurements and the details you entered. Make sure you have permission to share that material. Review and edit the response under **Auswertung**, then save it as a draft. Import the draft into **Abschluss** when creating a report.

![Manual handoff with a real thermal image preview](screenshots/ki-uebergabe.png)

## 8. Back up your archive, troubleshoot and contribute

- The archive contains camera originals, measurements, crops, templates, assessment drafts and saved PDFs. Close ThermoSuite before copying the complete archive folder, including `archive.sqlite` and `originals/`. Open a moved or separate archive with `ThermoSuite --archiv <folder>`. Put paths containing spaces in quotation marks.
- If an import fails, start with the unchanged camera JPEG. For self-built copies, ExifTool must be next to the executable, on the system path, or configured using `THERMOSUITE_EXIFTOOL`.
- Visible-image modes appear for the detected InfiRay inset layout. Original files and reference temperatures from the manufacturer's software help when adding a format.
- **Hilfe → Über ThermoSuite und Lizenzen** (Help → About ThermoSuite and licenses) displays the version and license information. See [Contributing](../CONTRIBUTING.md) to submit camera samples or request a feature.
