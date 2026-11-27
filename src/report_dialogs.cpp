#include "report_dialogs.h"
#include "assessment.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QPrintPreviewDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoReportDialogs", text); }

QStringList templateNames(const Archive &archive)
{
    auto names = archive.reportTemplates();
    const auto standard = defaultReportTemplate().name;
    if (!names.contains(standard))
        names.prepend(standard);
    return names;
}

ReportTemplate lookupTemplate(const Archive &archive, const QString &name)
{
    const auto stored = archive.templateData(name);
    return stored.isEmpty() ? defaultReportTemplate() : decodeTemplate(stored);
}

QPlainTextEdit *shortText(const QString &value, QWidget *parent)
{
    auto *input = new QPlainTextEdit(value, parent);
    input->setTabChangesFocus(true);
    input->setFixedHeight(input->fontMetrics().height() * 3 + 14);
    return input;
}

void fieldRow(QTableWidget &table, const ReportField &field)
{
    const auto row = table.rowCount();
    table.insertRow(row);
    table.setItem(row, 0, new QTableWidgetItem(field.label));
    table.setItem(row, 1, new QTableWidgetItem(field.value));
}

void positionTemplate(QComboBox &selector)
{
    const int preferred = selector.findText(QSettings().value(QStringLiteral("reportTemplate")).toString());
    if (preferred >= 0)
        selector.setCurrentIndex(preferred);
}

QString presetValue(const ReportField &field, const Project &project)
{
    if (!field.value.isEmpty())
        return field.value;
    if (field.label == tr("Kunde"))
        return project.customer;
    if (field.label == tr("Prüfobjekt"))
        return project.object;
    if (field.label == tr("Datum"))
        return QLocale().toString(QDate::currentDate(), QLocale::ShortFormat);
    return {};
}
}

void configureReportTemplates(Archive &archive, QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(tr("Berichtsvorlagen"));
    dialog.resize(720, 660);
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto *selector = new QComboBox(&dialog);
    selector->addItems(templateNames(archive));
    positionTemplate(*selector);
    auto *name = new QLineEdit(&dialog);
    auto *title = new QLineEdit(&dialog);
    name->setMaxLength(100);
    title->setMaxLength(180);
    auto *header = shortText({}, &dialog);
    auto *footer = shortText({}, &dialog);
    auto *preview = new QLabel(&dialog);
    preview->setMinimumWidth(160);
    preview->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    auto *chooseLogo = new QPushButton(tr("Logo auswählen…"), &dialog);
    auto *clearLogo = new QPushButton(tr("Logo entfernen"), &dialog);
    auto *logoTools = new QHBoxLayout;
    logoTools->addWidget(preview, 1);
    logoTools->addWidget(chooseLogo);
    logoTools->addWidget(clearLogo);
    form->addRow(tr("Vorlage laden"), selector);
    form->addRow(tr("Unter diesem Namen speichern"), name);
    form->addRow(tr("Berichtstitel"), title);
    form->addRow(tr("Kopfzeile"), header);
    form->addRow(tr("Fußzeile"), footer);
    form->addRow(tr("Firmenlogo"), logoTools);
    layout->addLayout(form);

    auto *table = new QTableWidget(0, 2, &dialog);
    table->setHorizontalHeaderLabels({tr("Freitextfeld"), tr("Vorgabewert")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    auto *fieldButtons = new QHBoxLayout;
    auto *addField = new QPushButton(tr("Feld hinzufügen"), &dialog);
    auto *removeField = new QPushButton(tr("Feld entfernen"), &dialog);
    auto *up = new QPushButton(tr("Nach oben"), &dialog);
    auto *down = new QPushButton(tr("Nach unten"), &dialog);
    fieldButtons->addWidget(addField);
    fieldButtons->addWidget(removeField);
    fieldButtons->addWidget(up);
    fieldButtons->addWidget(down);
    fieldButtons->addStretch();
    layout->addWidget(table, 1);
    layout->addLayout(fieldButtons);
    auto *error = new QLabel(&dialog);
    error->setWordWrap(true);
    layout->addWidget(error);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    QImage logo;
    const auto showLogo = [&] {
        if (logo.isNull()) {
            preview->setPixmap({});
            preview->setText(tr("Kein Logo"));
        } else {
            preview->setPixmap(QPixmap::fromImage(logo.scaled(156, 50, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        }
        clearLogo->setEnabled(!logo.isNull());
    };
    const auto load = [&] {
        const auto item = lookupTemplate(archive, selector->currentText());
        name->setText(item.name);
        title->setText(item.title);
        header->setPlainText(item.header);
        footer->setPlainText(item.footer);
        logo = item.logo;
        showLogo();
        table->setRowCount(0);
        for (const auto &field : item.fields)
            fieldRow(*table, field);
        error->clear();
    };
    load();
    QObject::connect(selector, &QComboBox::currentIndexChanged, &dialog, [&] {
        try { load(); } catch (const Error &failure) { error->setText(failure.message); }
    });
    QObject::connect(chooseLogo, &QPushButton::clicked, &dialog, [&] {
        const auto path = QFileDialog::getOpenFileName(&dialog, tr("Firmenlogo auswählen"), {},
                                                      tr("Grafiken (*.png *.jpg *.jpeg *.bmp)"));
        if (path.isEmpty())
            return;
        QImageReader reader(path);
        reader.setAutoTransform(true);
        if (reader.size().isValid())
            reader.setScaledSize(reader.size().scaled(QSize(640, 240), Qt::KeepAspectRatio));
        const auto image = reader.read();
        if (image.isNull()) {
            error->setText(tr("Das Logo konnte nicht geladen werden."));
        } else {
            logo = image;
            showLogo();
            error->clear();
        }
    });
    QObject::connect(clearLogo, &QPushButton::clicked, &dialog, [&] { logo = {}; showLogo(); });
    QObject::connect(addField, &QPushButton::clicked, &dialog, [&] {
        fieldRow(*table, {tr("Neues Feld"), {}});
        table->setCurrentCell(table->rowCount() - 1, 0);
        table->editItem(table->currentItem());
    });
    QObject::connect(removeField, &QPushButton::clicked, &dialog, [&] {
        if (table->currentRow() >= 0)
            table->removeRow(table->currentRow());
    });
    const auto shift = [&](int by) {
        const int from = table->currentRow();
        const int to = from + by;
        if (from < 0 || to < 0 || to >= table->rowCount())
            return;
        for (int column = 0; column < 2; ++column) {
            auto *first = table->takeItem(from, column);
            auto *second = table->takeItem(to, column);
            table->setItem(to, column, first);
            table->setItem(from, column, second);
        }
        table->selectRow(to);
    };
    QObject::connect(up, &QPushButton::clicked, &dialog, [&] { shift(-1); });
    QObject::connect(down, &QPushButton::clicked, &dialog, [&] { shift(1); });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        ReportTemplate next{name->text().trimmed(), title->text().trimmed(),
                            header->toPlainText().trimmed(), footer->toPlainText().trimmed(), logo, {}};
        if (next.name.isEmpty() || next.title.isEmpty()) {
            error->setText(tr("Vorlagenname und Berichtstitel sind erforderlich."));
            return;
        }
        if (next.header.size() > 250 || next.footer.size() > 140 ||
            next.header.count(QLatin1Char('\n')) > 3 || next.footer.contains(QLatin1Char('\n'))) {
            error->setText(tr("Kopfzeile: maximal 250 Zeichen und vier Zeilen. Fußzeile: maximal 140 Zeichen und eine Zeile."));
            return;
        }
        for (int row = 0; row < table->rowCount(); ++row) {
            const auto label = table->item(row, 0)->text().trimmed();
            if (!label.isEmpty())
                next.fields.append({label, table->item(row, 1)->text()});
        }
        try {
            archive.saveTemplate(next.name, encodeTemplate(next));
            QSettings().setValue(QStringLiteral("reportTemplate"), next.name);
            dialog.accept();
        } catch (const Error &failure) {
            error->setText(failure.message);
        }
    });
    dialog.exec();
}

std::optional<ReportSelection> chooseReport(const Archive &archive, const QList<ReportCandidate> &images,
                                            qint64 current, const Project &project, QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(tr("Thermografiebericht erstellen"));
    dialog.resize(790, 720);
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto *selector = new QComboBox(&dialog);
    selector->addItems(templateNames(archive));
    positionTemplate(*selector);
    auto *title = new QLineEdit(&dialog);
    title->setMaxLength(180);
    auto *cover = new QComboBox(&dialog);
    cover->setObjectName(QStringLiteral("reportCoverImage"));
    cover->setIconSize(QSize(54, 44));
    cover->addItem(tr("Deckblatt ohne Titelbild"), qint64{0});
    for (const auto &candidate : images) {
        cover->addItem(QIcon(QPixmap::fromImage(candidate.thumbnail)), candidate.name, candidate.id);
        if (candidate.id == current)
            cover->setCurrentIndex(cover->count() - 1);
    }
    cover->setToolTip(tr("Das Titelbild wird aus den Temperaturrohdaten ohne Anmerkungen gerendert."));
    form->addRow(tr("Vorlage"), selector);
    form->addRow(tr("Titel"), title);
    form->addRow(tr("Titelbild"), cover);
    layout->addLayout(form);

    auto *tabs = new QTabWidget(&dialog);
    auto *textScroll = new QScrollArea(tabs);
    textScroll->setWidgetResizable(true);
    auto *fieldsWidget = new QWidget(textScroll);
    textScroll->setWidget(fieldsWidget);
    auto *fieldsForm = new QFormLayout(fieldsWidget);
    tabs->addTab(textScroll, tr("Deckblatt"));

    auto *figures = new QWidget(tabs);
    auto *figureLayout = new QVBoxLayout(figures);
    auto *figureSearch = new QLineEdit(figures);
    figureSearch->setPlaceholderText(tr("Bildname filtern"));
    figureSearch->setAccessibleName(tr("Berichtsbilder filtern"));
    figureSearch->setObjectName(QStringLiteral("reportImageSearch"));
    figureSearch->setClearButtonEnabled(true);
    figureLayout->addWidget(figureSearch);
    auto *batch = new QHBoxLayout;
    auto *selectVisible = new QPushButton(tr("Sichtbare auswählen"), figures);
    auto *clearVisible = new QPushButton(tr("Sichtbare abwählen"), figures);
    selectVisible->setAutoDefault(false);
    clearVisible->setAutoDefault(false);
    auto *selectionCount = new QLabel(figures);
    selectVisible->setObjectName(QStringLiteral("reportSelectVisible"));
    clearVisible->setObjectName(QStringLiteral("reportClearVisible"));
    selectionCount->setObjectName(QStringLiteral("reportSelectionCount"));
    batch->addWidget(selectVisible);
    batch->addWidget(clearVisible);
    batch->addStretch();
    batch->addWidget(selectionCount);
    figureLayout->addLayout(batch);
    auto *scroll = new QScrollArea(figures);
    scroll->setWidgetResizable(true);
    auto *imageList = new QWidget(scroll);
    auto *rows = new QVBoxLayout(imageList);
    scroll->setWidget(imageList);
    figureLayout->addWidget(scroll, 1);
    struct PictureInput {
        qint64 id;
        QString name;
        QWidget *row;
        QCheckBox *include;
        QLineEdit *caption;
        QPlainTextEdit *note;
    };
    QList<PictureInput> pictures;
    for (const auto &image : images) {
        auto *row = new QFrame(imageList);
        row->setFrameShape(QFrame::StyledPanel);
        auto *line = new QHBoxLayout(row);
        auto *check = new QCheckBox(row);
        check->setObjectName(QStringLiteral("reportImageCheck"));
        check->setAccessibleName(tr("%1 in den Bericht aufnehmen").arg(image.name));
        check->setChecked(image.id == current);
        auto *thumbnail = new QPushButton(QIcon(QPixmap::fromImage(image.thumbnail)), {}, row);
        thumbnail->setFlat(true);
        thumbnail->setIconSize({90, 86});
        thumbnail->setFixedSize(100, 90);
        thumbnail->setToolTip(image.name);
        QObject::connect(thumbnail, &QPushButton::clicked, check, &QAbstractButton::toggle);
        line->addWidget(check, 0, Qt::AlignVCenter);
        line->addWidget(thumbnail, 0, Qt::AlignVCenter);
        auto *imageFields = new QVBoxLayout;
        auto *name = new QLabel(row);
        name->setTextFormat(Qt::PlainText);
        name->setText(image.name);
        auto *caption = new QLineEdit(row);
        caption->setPlaceholderText(tr("Bildbeschreibung"));
        caption->setAccessibleName(tr("Bildbeschreibung"));
        auto *note = shortText({}, row);
        note->setPlaceholderText(tr("Freitext zum Bild"));
        note->setAccessibleName(tr("Freitext zum Bild"));
        imageFields->addWidget(name);
        imageFields->addWidget(caption);
        imageFields->addWidget(note);
        line->addLayout(imageFields, 1);
        rows->addWidget(row);
        pictures.append(PictureInput{image.id, image.name, row, check, caption, note});
    }
    const auto updateSelection = [&] {
        qsizetype selected = 0;
        bool visibleSelected = false;
        bool visibleUnselected = false;
        for (const auto &picture : pictures) {
            const bool included = picture.include->isChecked();
            selected += included;
            if (!picture.row->isHidden()) {
                visibleSelected |= included;
                visibleUnselected |= !included;
            }
        }
        selectionCount->setText(tr("%1 von %2 ausgewählt").arg(selected).arg(pictures.size()));
        selectVisible->setEnabled(visibleUnselected);
        clearVisible->setEnabled(visibleSelected);
    };
    const auto setVisibleSelection = [&](bool checked) {
        for (const auto &picture : pictures) {
            if (!picture.row->isHidden()) {
                const QSignalBlocker block(picture.include);
                picture.include->setChecked(checked);
            }
        }
        updateSelection();
    };
    QObject::connect(figureSearch, &QLineEdit::textChanged, &dialog, [&] {
        const auto query = figureSearch->text().trimmed();
        for (const auto &picture : pictures)
            picture.row->setHidden(!picture.name.contains(query, Qt::CaseInsensitive));
        updateSelection();
    });
    QObject::connect(selectVisible, &QPushButton::clicked, &dialog, [&] { setVisibleSelection(true); });
    QObject::connect(clearVisible, &QPushButton::clicked, &dialog, [&] { setVisibleSelection(false); });
    for (const auto &picture : pictures)
        QObject::connect(picture.include, &QCheckBox::toggled, &dialog, updateSelection);
    updateSelection();
    rows->addStretch();
    auto *diagrams = new QCheckBox(tr("Linienprofile und Temperaturhistogramme auf ergänzenden Seiten"), figures);
    figureLayout->addWidget(diagrams);
    tabs->addTab(figures, tr("Bildseiten"));

    auto *closing = new QWidget(tabs);
    auto *closingLayout = new QFormLayout(closing);
    auto *findings = new QPlainTextEdit(closing);
    findings->setObjectName(QStringLiteral("reportFindings"));
    auto *recommendation = new QPlainTextEdit(closing);
    recommendation->setObjectName(QStringLiteral("reportRecommendation"));
    closingLayout->addRow(tr("Befund"), findings);
    closingLayout->addRow(tr("Empfehlung"), recommendation);
    const auto draft = decodeAssessment(archive.assessment(current));
    if (!draft.findings.isEmpty() || !draft.recommendation.isEmpty()) {
        auto *takeDraft = new QPushButton(tr("Bildbewertung als Entwurf übernehmen"), closing);
        closingLayout->addRow(takeDraft);
        QObject::connect(takeDraft, &QPushButton::clicked, &dialog, [&, draft] {
            if (!draft.findings.isEmpty())
                findings->appendPlainText(draft.findings);
            if (!draft.recommendation.isEmpty())
                recommendation->appendPlainText(draft.recommendation);
        });
    }
    tabs->addTab(closing, tr("Abschluss"));

    auto *tags = new QListWidget(tabs);
    for (const auto &label : {QStringLiteral("DateTimeOriginal"), QStringLiteral("Make"), QStringLiteral("Model"),
                             QStringLiteral("IRSensorFirmware"), QStringLiteral("Emissivity"),
                             QStringLiteral("EnvironmentTemp"), QStringLiteral("Humidity"),
                             QStringLiteral("Distance"), QStringLiteral("ReferenceTemp"),
                             QStringLiteral("TempImageWidth"), QStringLiteral("TempImageHeight"),
                             QStringLiteral("GPSLatitude"), QStringLiteral("GPSLongitude")}) {
        auto *item = new QListWidgetItem(label, tags);
        item->setCheckState(Qt::Unchecked);
    }
    tabs->addTab(tags, tr("Kamera-Metadaten"));
    layout->addWidget(tabs, 1);
    auto *error = new QLabel(&dialog);
    layout->addWidget(error);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    QList<QPair<QString, QPlainTextEdit *>> inputs;
    ReportTemplate selected;
    const auto load = [&] {
        selected = lookupTemplate(archive, selector->currentText());
        title->setText(selected.title);
        while (fieldsForm->rowCount())
            fieldsForm->removeRow(0);
        inputs.clear();
        findings->clear();
        recommendation->clear();
        for (const auto &field : selected.fields) {
            if (field.label.trimmed().compare(tr("Befund"), Qt::CaseInsensitive) == 0) {
                findings->setPlainText(field.value);
            } else if (field.label.trimmed().compare(tr("Empfehlung"), Qt::CaseInsensitive) == 0) {
                recommendation->setPlainText(field.value);
            } else {
                auto *input = shortText(presetValue(field, project), fieldsWidget);
                fieldsForm->addRow(field.label, input);
                inputs.append({field.label, input});
            }
        }
    };
    load();
    QObject::connect(selector, &QComboBox::currentIndexChanged, &dialog, [&] {
        try { load(); } catch (const Error &failure) { error->setText(failure.message); }
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (title->text().trimmed().isEmpty()) {
            error->setText(tr("Bitte einen Berichtstitel eintragen."));
            return;
        }
        for (const auto &picture : pictures) {
            if (picture.include->isChecked()) {
                dialog.accept();
                return;
            }
        }
        error->setText(tr("Bitte mindestens ein Bild für die Bildseiten auswählen."));
    });
    if (dialog.exec() != QDialog::Accepted)
        return {};
    QSettings().setValue(QStringLiteral("reportTemplate"), selected.name);
    ReportSelection result;
    result.layout = selected;
    result.title = title->text().trimmed();
    result.coverId = cover->currentData().toLongLong();
    result.findings = findings->toPlainText().trimmed();
    result.recommendation = recommendation->toPlainText().trimmed();
    result.diagrams = diagrams->isChecked();
    for (const auto &[label, input] : inputs)
        result.fields.append({label, input->toPlainText().trimmed()});
    for (const auto &picture : pictures)
        if (picture.include->isChecked())
            result.images.append(ReportImageSelection{picture.id, picture.caption->text().trimmed(),
                                                        picture.note->toPlainText().trimmed()});
    for (int row = 0; row < tags->count(); ++row)
        if (tags->item(row)->checkState() == Qt::Checked)
            result.metadataTags.append(tags->item(row)->text());
    return result;
}

void previewReport(const ReportData &report, QWidget *parent)
{
    QPrinter printer(QPrinter::HighResolution);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageMargins(QMarginsF(15, 13, 15, 13), QPageLayout::Millimeter);
    QPrintPreviewDialog preview(&printer, parent);
    preview.setWindowTitle(tr("Berichtsvorschau"));
    preview.resize(950, 780);
    QObject::connect(&preview, &QPrintPreviewDialog::paintRequested, &preview,
                     [&](QPrinter *device) { paintReport(*device, report); });
    preview.exec();
}
}
