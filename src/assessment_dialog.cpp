#include "assessment_dialog.h"
#include "openai_assessment.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QImageWriter>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QSettings>
#include <QTabWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoAssessment", text); }

QString cameraValue(const QJsonObject &tags, const QString &tag)
{
    for (auto item = tags.constBegin(); item != tags.constEnd(); ++item) {
        if (item.key().startsWith(QStringLiteral("InfiRay:")) &&
            item.key().section(QLatin1Char(':'), -1) == tag && item.value().isDouble())
            return QLocale().toString(item.value().toDouble(), 'g', 6);
    }
    return {};
}

void savePng(const QString &path, const QImage &image)
{
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || !QImageWriter(&output, "PNG").write(image) || !output.commit())
        throw Error(tr("Das vorbereitete Wärmebild konnte nicht gespeichert werden."));
}
}

void configureAssessment(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(tr("Einstellungen · KI-Bewertung"));
    dialog.resize(660, 380);
    QFormLayout form(&dialog);
    QComboBox mode(&dialog);
    mode.addItem(tr("ChatGPT Free · manuelle Übergabe"), QStringLiteral("manual"));
    mode.addItem(tr("OpenAI-API · eigener Schlüssel"), QStringLiteral("api"));
    mode.addItem(tr("ChatGPT-Konto · Tarif nutzen"), QStringLiteral("chatgpt"));
    mode.addItem(tr("KI-Bewertung deaktiviert"), QStringLiteral("disabled"));
    mode.setCurrentIndex(int(assessmentMode()));
    form.addRow(tr("Bewertungsweg"), &mode);

    QWidget apiRow(&dialog);
    QHBoxLayout apiButtons(&apiRow);
    apiButtons.setContentsMargins(0, 0, 0, 0);
    QLineEdit key(&apiRow);
    key.setEchoMode(QLineEdit::Password);
    key.setMaxLength(512);
    QPushButton clear(tr("Entfernen"), &apiRow);
    apiButtons.addWidget(&key, 1);
    apiButtons.addWidget(&clear);
    form.addRow(tr("OpenAI-API-Schlüssel"), &apiRow);

    QWidget accountRow(&dialog);
    QVBoxLayout accountLayout(&accountRow);
    accountLayout.setContentsMargins(0, 0, 0, 0);
    QLabel account(&accountRow);
    account.setTextFormat(Qt::PlainText);
    accountLayout.addWidget(&account);
    auto *accountButtons = new QHBoxLayout;
    QPushButton signIn(tr("Mit ChatGPT anmelden"), &accountRow);
    QPushButton other(tr("Anderes Konto…"), &accountRow);
    QPushButton signOut(tr("Abmelden"), &accountRow);
    accountButtons->addWidget(&signIn);
    accountButtons->addWidget(&other);
    accountButtons->addWidget(&signOut);
    accountButtons->addStretch();
    accountLayout.addLayout(accountButtons);
    form.addRow(tr("ChatGPT-Konto"), &accountRow);

    QWidget modelRow(&dialog);
    QHBoxLayout modelLayout(&modelRow);
    modelLayout.setContentsMargins(0, 0, 0, 0);
    QComboBox models(&modelRow);
    models.setMinimumWidth(210);
    QPushButton refresh(tr("Modelle laden"), &modelRow);
    modelLayout.addWidget(&models, 1);
    modelLayout.addWidget(&refresh);
    form.addRow(tr("Bildmodell"), &modelRow);

    QLabel hint(&dialog), feedback(&dialog);
    hint.setWordWrap(true);
    feedback.setWordWrap(true);
    feedback.setTextFormat(Qt::PlainText);
    form.addRow(&hint);
    form.addRow(&feedback);
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form.addRow(&buttons);
    const auto selectedMode = [&] { return static_cast<AssessmentMode>(mode.currentIndex()); };

    const auto refreshState = [&] {
        try {
            const bool hasKey = hasAssessmentApiKey();
            key.setPlaceholderText(hasKey ? tr("Schlüssel geschützt gespeichert · Eingabe ersetzt ihn")
                                         : tr("Eigenen Schlüssel eingeben"));
            clear.setEnabled(hasKey);
            const auto email = connectedChatGptAccount();
            account.setText(email.isEmpty() ? tr("Kein Konto verbunden") : tr("Verbunden: %1").arg(email));
            signOut.setEnabled(!email.isEmpty());
        } catch (const Error &error) {
            feedback.setText(error.message);
        }
    };
    const auto syncMode = [&] {
        const auto kind = selectedMode();
        const bool online = kind == AssessmentMode::Api || kind == AssessmentMode::ChatGpt;
        form.setRowVisible(&apiRow, kind == AssessmentMode::Api);
        form.setRowVisible(&accountRow, kind == AssessmentMode::ChatGpt);
        form.setRowVisible(&modelRow, online);
        if (kind == AssessmentMode::Manual)
            hint.setText(tr("Prompt und Wärmebild werden separat übergeben. Das Modell wählst du in ChatGPT."));
        else if (kind == AssessmentMode::Api)
            hint.setText(tr("OpenAI rechnet Bildbewertungen über das Projekt des hinterlegten Schlüssels ab."));
        else if (kind == AssessmentMode::ChatGpt)
            hint.setText(tr("Ein berechtigter ChatGPT-Tarif und die Freigabe im Browser sind erforderlich. "
                            "Die Anfrage verwendet das Kontingent dieses Kontos."));
        else
            hint.clear();
        models.clear();
        if (online) {
            const auto existing = configuredAssessmentModel(kind);
            if (!existing.isEmpty())
                models.addItem(existing, existing);
        }
        refreshState();
    };
    const auto fetch = [&] {
        const auto preferred = models.currentData().toString();
        try {
            const auto available = loadAssessmentModels(selectedMode(), &dialog, key.text());
            models.clear();
            for (const auto &item : available)
                models.addItem(item.label, item.id);
            const auto match = models.findData(preferred);
            if (match >= 0)
                models.setCurrentIndex(match);
            feedback.setText(available.isEmpty() ? tr("OpenAI meldet keine auswählbaren Bildmodelle.") :
                            tr("%1 verfügbare Bildmodelle geladen.").arg(available.size()));
        } catch (const Error &error) {
            feedback.setText(error.message);
        }
    };
    QObject::connect(&mode, &QComboBox::currentIndexChanged, &dialog, syncMode);
    QObject::connect(&refresh, &QPushButton::clicked, &dialog, fetch);
    QObject::connect(&clear, &QPushButton::clicked, &dialog, [&] {
        try {
            if (QMessageBox::question(&dialog, tr("API-Schlüssel entfernen"),
                tr("Den auf diesem Rechner gespeicherten API-Schlüssel entfernen?")) != QMessageBox::Yes)
                return;
            clearAssessmentApiKey();
            key.clear();
            refreshState();
            feedback.setText(tr("Der lokal gespeicherte Schlüssel wurde entfernt."));
        } catch (const Error &error) { feedback.setText(error.message); }
    });
    const auto login = [&](bool fresh) {
        try {
            connectChatGpt(&dialog, fresh);
            refreshState();
            fetch();
        } catch (const Error &error) { feedback.setText(error.message); }
    };
    QObject::connect(&signIn, &QPushButton::clicked, &dialog, [&] { login(false); });
    QObject::connect(&other, &QPushButton::clicked, &dialog, [&] { login(true); });
    QObject::connect(&signOut, &QPushButton::clicked, &dialog, [&] {
        try {
            const bool remote = disconnectChatGpt(&dialog);
            refreshState();
            feedback.setText(remote ? tr("ChatGPT-Konto abgemeldet.") :
                tr("Lokal abgemeldet. Die Freigabe kannst du in den ChatGPT-Kontoeinstellungen widerrufen."));
        } catch (const Error &error) { feedback.setText(error.message); }
    });
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            const auto kind = selectedMode();
            if ((kind == AssessmentMode::Api || kind == AssessmentMode::ChatGpt) &&
                models.currentData().toString().isEmpty()) {
                feedback.setText(tr("Lade zuerst die verfügbaren Modelle und wähle ein Bildmodell."));
                return;
            }
            if (kind == AssessmentMode::Api) {
                if (!key.text().trimmed().isEmpty())
                    saveAssessmentApiKey(key.text());
                if (!hasAssessmentApiKey()) {
                    feedback.setText(tr("Bitte einen OpenAI-API-Schlüssel eingeben."));
                    return;
                }
            }
            if (kind == AssessmentMode::ChatGpt && connectedChatGptAccount().isEmpty()) {
                feedback.setText(tr("Bitte zuerst ein ChatGPT-Konto verbinden."));
                return;
            }
            QSettings settings;
            settings.setValue(QStringLiteral("assessment/mode"), mode.currentData());
            if (kind == AssessmentMode::Api || kind == AssessmentMode::ChatGpt)
                settings.setValue(kind == AssessmentMode::Api ? QStringLiteral("assessment/apiModel") :
                    QStringLiteral("assessment/chatModel"), models.currentData());
            dialog.accept();
        } catch (const Error &error) { feedback.setText(error.message); }
    });
    syncMode();
    dialog.exec();
}

void showAssessment(Archive &archive, const ArchivedImage &image, const ImageEdits &edits,
                         Palette palette, Scale scale, const QString &object, QWidget *parent)
{
    const auto mode = assessmentMode();
    if (mode == AssessmentMode::Disabled)
        throw Error(tr("Wähle in den Einstellungen zuerst einen Bewertungsweg."));
    const bool manual = mode == AssessmentMode::Manual;
    const auto preview = renderPresentation(image.frame, palette, scale, edits);
    auto saved = decodeAssessment(archive.assessment(image.entry.id));
    QDialog dialog(parent);
    dialog.setWindowTitle(manual ? tr("KI-Bewertung · ChatGPT Free") :
        mode == AssessmentMode::Api ? tr("KI-Bewertung · OpenAI-API") : tr("KI-Bewertung · ChatGPT-Konto"));
    dialog.resize(760, 710);
    auto *layout = new QVBoxLayout(&dialog);
    auto *tabs = new QTabWidget(&dialog);
    auto *scroll = new QScrollArea(tabs);
    scroll->setWidgetResizable(true);
    auto *details = new QWidget(scroll);
    auto *form = new QFormLayout(details);
    scroll->setWidget(details);
    QList<QPair<QString, QLineEdit *>> inputs;
    const auto input = [&](const QString &label, const QString &initial = {}, const QString &placeholder = {}) {
        auto *edit = new QLineEdit(saved.context.value(label).toString(initial), details);
        edit->setMaxLength(500);
        edit->setPlaceholderText(placeholder);
        form->addRow(label, edit);
        inputs.append({label, edit});
    };
    input(tr("Prüfobjekt / Bauteil"), object, tr("z. B. Motor, Lager, Fensteranschluss"));
    input(tr("Fragestellung"), {}, tr("Welche Auffälligkeit soll bewertet werden?"));
    input(tr("Betriebszustand / Last"), {}, tr("z. B. seit 30 Minuten unter Teillast"));
    input(tr("Oberfläche / Material"), {}, tr("z. B. lackiert, blank, feucht"));
    input(tr("Aufnahmeabstand (m)"), cameraValue(image.metadata, QStringLiteral("Distance")), tr("unbekannt, falls offen"));
    input(tr("Emissionsgrad"), cameraValue(image.metadata, QStringLiteral("Emissivity")));
    input(tr("Umgebungstemperatur (°C)"), cameraValue(image.metadata, QStringLiteral("EnvironmentTemp")));
    input(tr("Reflektierte Temperatur (°C)"));
    input(tr("Aufnahmebedingungen"), {}, tr("z. B. Sonne, Wind, Reflexionen, Blickwinkel"));
    input(tr("Vergleich / Grenzwert"), {}, tr("Quelle angeben, falls ein Grenzwert bekannt ist"));
    const auto notesKey = tr("Nutzerhinweise");
    auto *notes = new QPlainTextEdit(saved.context.value(notesKey).toString(), details);
    notes->setMinimumHeight(110);
    notes->setPlaceholderText(tr("Ergänzungen, Zweifel oder gewünschter Schwerpunkt der Bewertung"));
    form->addRow(notesKey, notes);
    auto *source = new QLabel(tr("Vorbelegte Werte können Kameraeinstellungen sein. Prüfe sie vor der Übergabe."), details);
    source->setWordWrap(true);
    form->addRow(source);
    tabs->addTab(scroll, tr("Aufnahme"));

    auto *transfer = new QWidget(tabs);
    auto *transferLayout = new QVBoxLayout(transfer);
    auto *imagePreview = new QLabel(transfer);
    imagePreview->setAlignment(Qt::AlignCenter);
    imagePreview->setPixmap(QPixmap::fromImage(preview.scaled(480, 410, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    const auto model = manual ? QString{} : configuredAssessmentModel(mode);
    auto *instructions = new QLabel(manual ?
        tr("Prompt kopieren und ChatGPT öffnen. Das Wärmebild dort einfügen. "
           "Die Antwort anschließend in ThermoSuite übernehmen.") :
        tr("Bewertung mit %1. Beim Start werden dieses Wärmebild, die eingegebenen Angaben und Messwerte "
           "an OpenAI gesendet. Originaldatei und eingebettete Kamerametadaten bleiben im Archiv.")
           .arg(model.isEmpty() ? tr("noch keinem gewählten Modell") : model), transfer);
    instructions->setTextFormat(Qt::PlainText);
    instructions->setWordWrap(true);
    transferLayout->addWidget(imagePreview, 1);
    transferLayout->addWidget(instructions);
    auto *actions = new QHBoxLayout;
    auto *open = new QPushButton(tr("Prompt kopieren und ChatGPT öffnen"), transfer);
    auto *copyImage = new QPushButton(tr("Wärmebild kopieren"), transfer);
    auto *saveImage = new QPushButton(tr("PNG speichern…"), transfer);
    auto *evaluate = new QPushButton(tr("Bild bewerten"), transfer);
    if (manual) {
        actions->addWidget(open);
        actions->addWidget(copyImage);
        actions->addWidget(saveImage);
        evaluate->hide();
    } else {
        open->hide();
        copyImage->hide();
        saveImage->hide();
        actions->addWidget(evaluate);
    }
    transferLayout->addLayout(actions);
    tabs->addTab(transfer, manual ? tr("Übergabe") : tr("Vorschau und Bewertung"));

    auto *result = new QWidget(tabs);
    auto *resultLayout = new QFormLayout(result);
    auto *findings = new QPlainTextEdit(saved.findings, result);
    auto *recommendation = new QPlainTextEdit(saved.recommendation, result);
    findings->setPlaceholderText(tr("Befund prüfen und bearbeiten."));
    recommendation->setPlaceholderText(tr("Empfehlung prüfen und bearbeiten."));
    resultLayout->addRow(tr("Befund"), findings);
    resultLayout->addRow(tr("Empfehlung"), recommendation);
    tabs->addTab(result, tr("Auswertung"));
    layout->addWidget(tabs, 1);
    auto *feedback = new QLabel(&dialog);
    feedback->setWordWrap(true);
    layout->addWidget(feedback);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);

    const auto draft = [&] {
        AssessmentDraft report;
        for (const auto &[label, edit] : inputs)
            report.context.insert(label, edit->text().trimmed());
        report.context.insert(notesKey, notes->toPlainText().trimmed());
        report.findings = findings->toPlainText().trimmed();
        report.recommendation = recommendation->toPlainText().trimmed();
        return report;
    };
    QObject::connect(evaluate, &QPushButton::clicked, &dialog, [&] {
        if (model.isEmpty()) {
            feedback->setText(tr("Bitte in den Einstellungen ein Bildmodell auswählen."));
            return;
        }
        try {
            auto context = draft();
            const auto prompt = assessmentPrompt(context, image.frame, edits, palette, scale);
            context = requestAssessment(mode, model, preview, prompt, context, &dialog);
            findings->setPlainText(context.findings);
            recommendation->setPlainText(context.recommendation);
            tabs->setCurrentWidget(result);
            feedback->setText(tr("Entwurf erstellt. Prüfe ihn vor dem Speichern."));
        } catch (const Error &error) {
            feedback->setText(error.message);
        }
    });
    QObject::connect(open, &QPushButton::clicked, &dialog, [&] {
        QApplication::clipboard()->setText(assessmentPrompt(draft(), image.frame, edits, palette, scale));
        if (QDesktopServices::openUrl(QUrl(QStringLiteral("https://chatgpt.com/"))))
            feedback->setText(tr("Der Prompt wurde kopiert. Füge ihn in ChatGPT ein und übergib dann das Wärmebild."));
        else
            feedback->setText(tr("Der Prompt wurde kopiert. Öffne ChatGPT in deinem Browser."));
    });
    QObject::connect(copyImage, &QPushButton::clicked, &dialog, [&] {
        QApplication::clipboard()->setImage(preview);
        feedback->setText(tr("Wärmebild kopiert. In ChatGPT einfügen."));
    });
    QObject::connect(saveImage, &QPushButton::clicked, &dialog, [&] {
        auto path = QFileDialog::getSaveFileName(&dialog, tr("Wärmebild für ChatGPT speichern"),
                                                 QStringLiteral("ThermoSuite-Waermebild.png"), tr("PNG (*.png)"));
        if (path.isEmpty())
            return;
        if (QFileInfo(path).suffix().isEmpty())
            path += QStringLiteral(".png");
        try {
            savePng(path, preview);
            feedback->setText(tr("PNG gespeichert. Du kannst es jetzt in ChatGPT hochladen."));
        } catch (const Error &error) {
            feedback->setText(error.message);
        }
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            archive.saveAssessment(image.entry.id, encodeAssessment(draft()));
            dialog.accept();
        } catch (const Error &error) {
            feedback->setText(error.message);
        }
    });
    dialog.exec();
}
}
