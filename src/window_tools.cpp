#include "window.h"
#include "image_tab.h"
#include "report_dialogs.h"
#include "assessment_dialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QImageReader>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoWindowTools", text); }

QString withExtension(QString path, const QString &extension)
{
    if (!path.isEmpty() && QFileInfo(path).suffix().isEmpty())
        path += extension;
    return path;
}

QString number(double value) { return QLocale().toString(value, 'f', 2); }

QString metadataValue(const QJsonValue &value)
{
    if (value.isString())
        return value.toString();
    if (value.isDouble())
        return QLocale().toString(value.toDouble(), 'g', 8);
    return {};
}
}

void MainWindow::applyEdit(ImageTab *tab, const ImageEdits &updated)
{
    if (tab->edits == updated)
        return;
    try {
        archive_.saveImageEdits(tab->data.entry.id, tab->edits, updated);
        tab->undo.append(tab->edits);
        if (tab->undo.size() > 50)
            tab->undo.removeFirst();
        tab->redo.clear();
        tab->setEdits(updated);
        refreshDetails();
    } catch (const Error &error) {
        tab->setSelected(-1);
        showError(error.message);
    }
}

void MainWindow::restoreEdit(bool undo)
{
    auto *tab = activeImage();
    if (!tab)
        return;
    auto &from = undo ? tab->undo : tab->redo;
    auto &to = undo ? tab->redo : tab->undo;
    if (from.isEmpty())
        return;
    try {
        archive_.saveImageEdits(tab->data.entry.id, tab->edits, from.last());
        to.append(tab->edits);
        tab->setEdits(from.takeLast());
        refreshDetails();
    } catch (const Error &error) {
        showError(error.message);
    }
}

void MainWindow::removeMark()
{
    auto *tab = activeImage();
    if (!tab || tab->selected < 0 || tab->selected >= tab->edits.marks.size())
        return;
    auto next = tab->edits;
    next.marks.removeAt(tab->selected);
    tab->setSelected(-1);
    applyEdit(tab, next);
}

void MainWindow::editNote()
{
    auto *tab = activeImage();
    if (!tab || tab->selected < 0 || tab->selected >= tab->edits.marks.size() ||
        tab->edits.marks[tab->selected].type != MarkType::Note) {
        showError(tr("Bitte zuerst eine Textnotiz auswählen."));
        return;
    }
    auto next = tab->edits;
    auto &mark = next.marks[tab->selected];
    bool accepted = false;
    const auto text = QInputDialog::getMultiLineText(this, tr("Textnotiz bearbeiten"), tr("Notiz"),
                                                    mark.text, &accepted).trimmed();
    if (accepted && !text.isEmpty())
        mark.text = text;
    if (validMark(mark, tab->data.frame))
        applyEdit(tab, next);
    else
        showError(tr("Die Textnotiz ist zu lang."));
}

void MainWindow::configureIsotherm()
{
    auto *tab = activeImage();
    if (!tab)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Isotherme"));
    QFormLayout layout(&dialog);
    QCheckBox enabled(tr("Temperaturbereich magenta markieren"), &dialog);
    enabled.setChecked(tab->edits.isotherm.has_value());
    QComboBox mode(&dialog);
    mode.addItems({tr("Temperaturintervall"), tr("Ab einer Temperatur"), tr("Bis zu einer Temperatur")});
    QDoubleSpinBox lower(&dialog), upper(&dialog);
    for (auto *input : {&lower, &upper}) {
        input->setRange(-273.15, 751.0);
        input->setDecimals(2);
        input->setSuffix(QStringLiteral(" °C"));
    }
    const auto range = tab->edits.isotherm.value_or(TemperatureBand{tab->scale().minimum, tab->scale().maximum});
    lower.setValue(range.minimum);
    upper.setValue(range.maximum);
    if (tab->edits.isotherm) {
        if (range.maximum >= 751)
            mode.setCurrentIndex(1);
        else if (range.minimum <= -273.15)
            mode.setCurrentIndex(2);
    }
    const auto updateFields = [&] {
        mode.setEnabled(enabled.isChecked());
        lower.setEnabled(enabled.isChecked() && mode.currentIndex() != 2);
        upper.setEnabled(enabled.isChecked() && mode.currentIndex() != 1);
    };
    connect(&enabled, &QCheckBox::toggled, &dialog, updateFields);
    connect(&mode, &QComboBox::currentIndexChanged, &dialog, updateFields);
    updateFields();
    layout.addRow(&enabled);
    layout.addRow(tr("Bedingung"), &mode);
    layout.addRow(tr("Von"), &lower);
    layout.addRow(tr("Bis"), &upper);
    QLabel error(&dialog);
    layout.addRow(&error);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout.addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (enabled.isChecked() && mode.currentIndex() == 0 && lower.value() > upper.value()) {
            error.setText(tr("Die Untergrenze darf die Obergrenze nicht überschreiten."));
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() == QDialog::Accepted) {
        auto next = tab->edits;
        if (enabled.isChecked())
            next.isotherm = TemperatureBand{mode.currentIndex() == 2 ? -273.15 : lower.value(),
                                            mode.currentIndex() == 1 ? 751.0 : upper.value()};
        else
            next.isotherm.reset();
        applyEdit(tab, next);
    }
}

void MainWindow::showChart(bool profile)
{
    const auto *tab = activeImage();
    if (!tab)
        return;
    const auto index = tab->selected;
    if (profile && (index < 0 || index >= tab->results.size() || tab->results.at(index).profile.isEmpty())) {
        showError(tr("Bitte ein Linien- oder Mehrsegmentprofil in der Messliste auswählen."));
        return;
    }
    const auto *area = !profile && index >= 0 && isArea(tab->edits.marks.at(index).type) ?
        &tab->edits.marks.at(index) : nullptr;
    const auto distribution = profile ? HistogramData{} : histogram(tab->data.frame, 40, area);
    const auto image = profile ? renderProfile(tab->results.at(index)) : renderHistogram(distribution);
    QDialog dialog(this);
    dialog.setWindowTitle(profile ? tr("Temperaturprofil") : area ?
        tr("Temperaturhistogramm · Bereich %1").arg(index + 1) : tr("Temperaturhistogramm · Gesamtbild"));
    QVBoxLayout layout(&dialog);
    QLabel chart(&dialog);
    chart.setPixmap(QPixmap::fromImage(image));
    layout.addWidget(&chart);
    QDialogButtonBox buttons(QDialogButtonBox::Close, &dialog);
    auto *csv = buttons.addButton(tr("CSV exportieren…"), QDialogButtonBox::ActionRole);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(csv, &QPushButton::clicked, &dialog, [&, index] {
        const auto path = withExtension(QFileDialog::getSaveFileName(&dialog, tr("CSV speichern"), {},
                                       tr("CSV (*.csv)")), QStringLiteral(".csv"));
        if (path.isEmpty())
            return;
        QString output;
        if (profile) {
            output = tr("Abstand (Sensorpixel);Temperatur (°C)\n");
            for (const auto &[distance, value] : tab->results.at(index).profile)
                output += number(distance) + QLatin1Char(';') + number(value) + QLatin1Char('\n');
        } else {
            output = tr("Von (°C);Bis exklusiv (°C);Sensorpixel\n");
            const auto span = double(distribution.upperExclusive - distribution.minimum);
            const auto &counts = distribution.counts;
            for (qsizetype i = 0; i < counts.size(); ++i) {
                const auto lower = Frame::celsius(distribution.minimum + std::ceil(span * i / counts.size()));
                const auto upper = Frame::celsius(distribution.minimum + std::ceil(span * (i + 1) / counts.size()));
                output += QLocale().toString(lower, 'f', 4) + QLatin1Char(';') +
                          QLocale().toString(upper, 'f', 4) + QLatin1Char(';') +
                          QString::number(counts[i]) + QLatin1Char('\n');
            }
        }
        try { writeBytes(path, QByteArray("\xef\xbb\xbf", 3) + output.toUtf8()); }
        catch (const Error &error) { showError(error.message); }
    });
    layout.addWidget(&buttons);
    dialog.exec();
}

ReportImage MainWindow::reportImage(const ArchivedImage &image, const ImageEdits &edits,
                                   Palette palette, Scale scale, const QString &caption,
                                   const QStringList &metadata, bool diagrams) const
{
    ReportImage report{image.entry.name, caption,
        renderPresentation(image.frame, palette, scale, edits), {}, {}, {}, {},
        cropReferencePhoto(referencePhoto(image).image, image.frame.size(), edits.referenceCrop)};
    const auto stats = image.frame.statistics();
    const auto results = evaluateMarks(image.frame, edits);
    report.measurements.append({tr("Bildstatistik"),
        tr("Min %1 °C · Max %2 °C · Mittel %3 °C").arg(number(stats.minimum), number(stats.maximum), number(stats.mean))});
    for (qsizetype i = 0; i < edits.marks.size(); ++i) {
        const auto &mark = edits.marks.at(i);
        const auto &result = results.at(i);
        const auto name = tr("%1  %2").arg(i + 1).arg(markName(mark.type));
        report.measurements.append({name, markSummary(mark, result)});
        if (diagrams && isProfile(mark.type))
            report.diagrams.append({name, renderProfile(result)});
        if (diagrams && isArea(mark.type))
            report.diagrams.append({tr("Histogramm · %1").arg(name), renderHistogram(histogram(image.frame, 40, &mark))});
    }
    if (edits.isotherm)
        report.measurements.append({tr("Isotherme"),
            tr("%1 °C bis %2 °C").arg(number(edits.isotherm->minimum), number(edits.isotherm->maximum))});
    if (diagrams)
        report.diagrams.append({tr("Temperaturhistogramm"), renderHistogram(histogram(image.frame, 40))});
    for (const auto &tag : metadata) {
        for (auto it = image.metadata.constBegin(); it != image.metadata.constEnd(); ++it) {
            if (it.key().section(QLatin1Char(':'), -1) != tag)
                continue;
            const auto value = metadataValue(it.value());
            if (!value.trimmed().isEmpty())
                report.metadata.append({it.key(), value});
        }
    }
    return report;
}

void MainWindow::exportCurrent(const QString &path, bool pdf) const
{
    const auto *tab = activeImage();
    if (!tab)
        throw Error(tr("Bitte zuerst ein Archivbild öffnen."));
    if (pdf) {
        const auto defaults = defaultReportTemplate();
        const auto &frame = tab->data.frame;
        const ReportData report{defaults, defaults.title, {},
            {reportImage(tab->data, tab->edits, tab->palette(), tab->scale(), {}, {}, false)},
            renderThermal(frame, tab->palette(), automaticScale(frame)), {}, {}};
        writeBytes(path, reportPdf(report));
    } else {
        exportJpeg(path, renderPresentation(tab->data.frame, tab->palette(), tab->scale(), tab->edits));
    }
}

void MainWindow::saveExport()
{
    const auto *tab = activeImage();
    if (!tab) {
        showError(tr("Bitte zuerst ein Archivbild öffnen."));
        return;
    }
    const auto suggestion = QFileInfo(tab->data.entry.name).completeBaseName() + QStringLiteral("-ThermoSuite.jpg");
    const auto path = withExtension(QFileDialog::getSaveFileName(this, tr("Präsentationsbild speichern"),
                                    suggestion, tr("JPEG (*.jpg *.jpeg)")), QStringLiteral(".jpg"));
    if (path.isEmpty())
        return;
    try {
        exportCurrent(path, false);
        statusBar()->showMessage(tr("Präsentationsbild gespeichert."), 6000);
    } catch (const Error &error) {
        showError(error.message);
    }
}

void MainWindow::createReport()
{
    const auto *tab = activeImage();
    const auto projectId = tab ? tab->data.entry.project : selectedProject();
    try {
        QList<ReportCandidate> candidates;
        for (const auto &entry : archive_.images()) {
            if (entry.project != projectId)
                continue;
            QImageReader reader(archive_.originalPath(entry.hash), "jpeg");
            reader.setScaledSize(reader.size().scaled(QSize(100, 88), Qt::KeepAspectRatio));
            candidates.append(ReportCandidate{entry.id, entry.name, reader.read()});
        }
        if (candidates.isEmpty()) {
            showError(tr("Das Projekt enthält noch keine Bilder."));
            return;
        }
        Project project{};
        for (const auto &candidate : archive_.projects())
            if (candidate.id == projectId)
                project = candidate;

        const auto selected = chooseReport(archive_, candidates, tab ? tab->data.entry.id : candidates.first().id,
                                           project, this);
        if (!selected)
            return;

        ReportData report{selected->layout, selected->title, selected->fields, {}, {},
                          selected->findings, selected->recommendation};
        if (selected->coverId) {
            const auto cover = archive_.loadImage(selected->coverId);
            report.cover = renderThermal(cover.frame, Palette::Iron, automaticScale(cover.frame));
        }
        for (const auto &picture : selected->images) {
            const auto image = archive_.loadImage(picture.id);
            const ImageTab *open = nullptr;
            for (int i = 0; i < tabs_->count(); ++i) {
                const auto *candidate = static_cast<ImageTab *>(tabs_->widget(i));
                if (candidate->data.entry.id == picture.id) {
                    open = candidate;
                    break;
                }
            }
            auto page = reportImage(image, open ? open->edits : archive_.imageEdits(picture.id),
                                    open ? open->palette() : Palette::Iron,
                                    open ? open->scale() : automaticScale(image.frame),
                                    picture.caption, selected->metadataTags, selected->diagrams);
            page.freeText = picture.freeText;
            report.images.append(std::move(page));
        }
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Bericht ausgeben"));
        QVBoxLayout layout(&dialog);
        QLabel title(&dialog);
        title.setTextFormat(Qt::PlainText);
        title.setText(report.title);
        QLabel error(&dialog);
        error.setWordWrap(true);
        QDialogButtonBox buttons(QDialogButtonBox::Close, &dialog);
        auto *preview = buttons.addButton(tr("Vorschau…"), QDialogButtonBox::ActionRole);
        auto *save = buttons.addButton(tr("PDF speichern…"), QDialogButtonBox::AcceptRole);
        layout.addWidget(&title);
        layout.addWidget(&error);
        layout.addWidget(&buttons);
        connect(preview, &QPushButton::clicked, &dialog, [&] { previewReport(report, &dialog); });
        connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(save, &QPushButton::clicked, &dialog, [&] {
            const auto path = withExtension(QFileDialog::getSaveFileName(&dialog, tr("Bericht speichern"),
                QStringLiteral("Thermografie-%1.pdf").arg(QDate::currentDate().toString(Qt::ISODate)),
                tr("PDF (*.pdf)")), QStringLiteral(".pdf"));
            if (path.isEmpty())
                return;
            try {
                const auto pdf = reportPdf(report);
                writeBytes(path, pdf);
                archive_.saveReport(report.title, pdf);
                dialog.accept();
                statusBar()->showMessage(tr("PDF gespeichert und als fester Bericht im Archiv abgelegt."), 8000);
            } catch (const Error &failure) {
                error.setText(failure.message);
            }
        });
        dialog.exec();
    } catch (const Error &error) {
        showError(error.message);
    }
}

void MainWindow::assessImage()
{
    const auto *tab = activeImage();
    if (!tab) {
        showError(tr("Bitte zuerst ein Archivbild öffnen."));
        return;
    }
    QString object;
    for (const auto &project : archive_.projects())
        if (project.id == tab->data.entry.project)
            object = project.object;
    try {
        showAssessment(archive_, tab->data, tab->edits, tab->palette(), tab->scale(), object, this);
    } catch (const Error &error) {
        showError(error.message);
    }
}

void MainWindow::showReportArchive()
{
    try {
        const auto reports = archive_.reports();
        if (reports.isEmpty()) {
            showError(tr("Es gibt noch keine archivierten PDF-Berichte."));
            return;
        }
        QStringList entries;
        for (const auto &item : reports) {
            const auto date = QDateTime::fromString(item.created, Qt::ISODate).toLocalTime();
            entries.append(tr("%1 · %2 · Nr. %3").arg(item.title,
                QLocale().toString(date, QLocale::ShortFormat)).arg(item.id));
        }
        bool ok = false;
        const auto entry = QInputDialog::getItem(this, tr("Archivierte Berichte"), tr("Bericht auswählen"),
                                                  entries, 0, false, &ok);
        if (!ok)
            return;
        const auto &report = reports.at(entries.indexOf(entry));
        const auto path = withExtension(QFileDialog::getSaveFileName(this, tr("Archiviertes PDF speichern"),
            QStringLiteral("Thermografie-%1.pdf").arg(report.id), tr("PDF (*.pdf)")), QStringLiteral(".pdf"));
        if (!path.isEmpty())
            writeBytes(path, archive_.reportPdf(report.id));
    } catch (const Error &error) {
        showError(error.message);
    }
}
}
