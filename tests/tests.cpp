#include "archive.h"
#include "assessment.h"
#include "openai_assessment.h"
#include "assessment_credentials.h"
#include "image_tab.h"
#include "metadata.h"
#include "report_dialogs.h"
#include "reports.h"
#include "window.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QSettings>
#include <QSqlQuery>
#include <numeric>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QImageReader>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QSlider>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QtEndian>

using namespace thermo;

namespace {
void segment(QByteArray &jpeg, uchar marker, const QByteArray &bytes)
{
    jpeg.append('\xff');
    jpeg.append(char(marker));
    char length[2];
    qToBigEndian(quint16(bytes.size() + 2), length);
    jpeg.append(length, 2);
    jpeg.append(bytes);
}

QByteArray syntheticJpeg(bool gap = false, uchar format = 9)
{
    QByteArray jpeg("\xff\xd8", 2);
    QByteArray header(80, 0);
    header[1] = 2;
    header[2] = 2;
    header.replace(4, 5, "IJPEG");
    header[0x0c] = 4;
    header[0x0e] = 3;
    qToLittleEndian<quint64>(3, header.data() + 0x20);
    qToLittleEndian<quint64>(12, header.data() + 0x30);
    qToLittleEndian<quint16>(format, header.data() + 0x38);
    qToLittleEndian<quint16>(3, header.data() + 0x3a);
    qToLittleEndian<quint16>(2, header.data() + 0x3c);
    header[0x3e] = 16;
    qToLittleEndian<quint64>(4, header.data() + 0x40);
    segment(jpeg, 0xe1, "additional metadata");
    segment(jpeg, 0xe2, header);

    QByteArray payload(19, 'A');
    for (int i = 0; i < 6; ++i)
        qToLittleEndian(quint16(18000 + i), payload.data() + 3 + 2 * i);
    segment(jpeg, 0xe3, payload.first(8));
    segment(jpeg, 0xe3, gap ? payload.mid(9) : payload.mid(8));
    QByteArray sof(9, 0);
    sof[0] = 8;
    sof[2] = 30;
    sof[4] = 20;
    sof[5] = 1;
    segment(jpeg, 0xc0, sof);
    segment(jpeg, 0xda, QByteArray(6, 0));
    jpeg.append("\xff\xd9", 2);
    return jpeg;
}

QString reference()
{
    return QDir(qEnvironmentVariable("THERMOSUITE_FIXTURES_DIR"))
        .filePath(qEnvironmentVariable("THERMOSUITE_REFERENCE_NAME", "reference.jpg"));
}
}

class ThermoTests final : public QObject {
    Q_OBJECT
private slots:
    void reportSelectionFiltering()
    {
        QTemporaryDir files;
        QVERIFY(files.isValid());
        Archive archive(files.path());
        QWidget parent;
        bool correct = false;
        QTimer::singleShot(0, &parent, [&] {
            auto *dialog = parent.findChild<QDialog *>();
            if (!dialog)
                return;
            auto *tabs = dialog->findChild<QTabWidget *>();
            auto *search = dialog->findChild<QLineEdit *>("reportImageSearch");
            auto *select = dialog->findChild<QPushButton *>("reportSelectVisible");
            auto *clear = dialog->findChild<QPushButton *>("reportClearVisible");
            const auto boxes = dialog->findChildren<QCheckBox *>("reportImageCheck");
            if (!tabs || !search || !select || !clear || boxes.size() != 3) {
                dialog->reject();
                return;
            }
            tabs->setCurrentIndex(1);
            search->setText(QStringLiteral("DACH"));
            select->click();
            const bool keptFassade = boxes[0]->isChecked() && boxes[1]->isChecked() && boxes[2]->isChecked();
            search->setText(QStringLiteral("innen"));
            clear->click();
            correct = keptFassade && boxes[0]->isChecked() && !boxes[1]->isChecked() && boxes[2]->isChecked();
            dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        });
        const auto selected = chooseReport(archive, {{11, "Fassade.jpg", {}}, {15, "Dach innen.jpg", {}},
                                                       {17, "Dach außen.jpg", {}}},
                                           11, archive.projects().first(), &parent);
        QVERIFY(correct && selected);
        QCOMPARE(selected->images.size(), 2);
        QCOMPARE(selected->images[0].id, 11);
        QCOMPARE(selected->images[1].id, 17);
        QCOMPARE(selected->coverId, 11);
    }

    void archiveNavigation()
    {
        const QDir source(qEnvironmentVariable("THERMOSUITE_FIXTURES_DIR"));
        const auto names = source.entryList({QStringLiteral("Xinf_*.jpg")}, QDir::Files);
        QVERIFY(names.size() >= 3);
        QTemporaryDir files;
        QVERIFY(files.isValid());
        MainWindow window(files.path());
        window.show();
        window.importPaths({source.filePath(names[0]), source.filePath(names[1]), source.filePath(names[2])});
        auto *search = window.findChild<QLineEdit *>("archiveSearch");
        auto *next = window.findChild<QAction *>("archiveNext");
        auto *previous = window.findChild<QAction *>("archivePrevious");
        auto *tabs = window.findChild<QTabWidget *>("imageTabs");
        auto *tree = window.findChild<QTreeWidget *>("archiveTree");
        QVERIFY(search && next && previous && tabs && tree);
        QCOMPARE(tabs->tabText(tabs->currentIndex()), names[0]);
        next->trigger();
        QCOMPARE(tabs->tabText(tabs->currentIndex()), names[1]);
        search->setText(names[2].toUpper());
        const auto *folder = tree->topLevelItem(0);
        QVERIFY(folder->child(0)->isHidden() && folder->child(1)->isHidden());
        QVERIFY(!folder->child(2)->isHidden());
        next->trigger();
        QCOMPARE(tabs->tabText(tabs->currentIndex()), names[2]);
        search->clear();
        previous->trigger();
        QCOMPARE(tabs->tabText(tabs->currentIndex()), names[1]);
    }

    void referencePhotoViews()
    {
        QTemporaryDir files;
        QVERIFY(files.isValid());
        QImage original(1336, 1782, QImage::Format_RGB32);
        original.fill(QColor("#102040"));
        const QRect inset(0, 0, 420, 499);
        {
            QPainter painter(&original);
            painter.fillRect(inset, QColor("#f5c470"));
        }
        const auto originalPath = files.filePath("inset.jpg");
        QVERIFY(original.save(originalPath, "JPEG", 95));
        const QJsonObject decoder{{"Decoder", "InfiRay IJPEG"}, {"IJPEGVersion", "0.2.2.0"}};
        const ArchivedImage capture{{}, originalPath,
            Frame(QSize(192, 256), std::vector<quint16>(192 * 256, 19000)), {{"ThermoSuite", decoder}}};
        QCOMPARE(referencePhoto(capture).image.size(), inset.size());
        const auto crop = referenceCropRect(inset.size(), capture.frame.size(), 1.35, {0.51, 0.23});
        QVERIFY(crop.width() < 0.7 && crop.height() < 0.8);
        QVERIFY(QRectF(0, 0, 1, 1).contains(crop));
        const auto cropped = cropReferencePhoto(referencePhoto(capture).image, capture.frame.size(), crop);
        QVERIFY(qAbs(qreal(cropped.width()) / cropped.height() - 0.75) < 0.004);
        ImageEdits croppedEdits;
        croppedEdits.referenceCrop = crop;
        QCOMPARE(decodeEdits(encodeEdits(croppedEdits), capture.frame), croppedEdits);
        QVERIFY(referencePhoto(capture, QImage(30, 40, QImage::Format_RGB32)).image.isNull());
        {
            QPainter painter(&original);
            painter.fillRect(QRect(0, 499, 420, 500), QColor("#f5c470"));
        }
        QVERIFY(referencePhoto(capture, original).image.isNull());

        ImageTab tab(capture, {}, nullptr);
        tab.resize(950, 700);
        tab.show();
        auto *mode = tab.findChild<QComboBox *>("imageMode");
        auto *view = tab.findChild<QGraphicsView *>("thermalView");
        auto *opacity = tab.findChild<QSlider *>();
        QVERIFY(mode && view && opacity);
        QCOMPARE(mode->count(), 5);
        const auto setView = [&](int index) {
            mode->setCurrentIndex(index);
            QApplication::processEvents();
        };
        tab.fitImage();
        int marks = 0;
        tab.commit = [&](const ImageEdits &edits) { marks = int(edits.marks.size()); };
        const auto click = [view](QPointF position) {
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, view->mapFromScene(position));
        };
        setView(2);
        QVERIFY(!tab.findChild<QComboBox *>("markTools")->isEnabled());
        click({45, 50});
        QCOMPARE(marks, 0);
        setView(3);
        QVERIFY(opacity->isVisible());
        QCOMPARE(view->sceneRect(), QRectF(0, 0, 192, 256));
        click({45, 50});
        QCOMPARE(marks, 1);
        setView(4);
        QVERIFY(!opacity->isVisible());
        QVERIFY(view->sceneRect().width() > 380);
        marks = 0;
        click({240, 100});
        QCOMPARE(marks, 0);
        click({45, 50});
        QCOMPARE(marks, 1);
        setView(0);
        QCOMPARE(view->sceneRect(), QRectF(0, 0, 192, 256));
        bool verticalMoved = false;
        bool dragged = false;
        std::optional<QRectF> savedCrop;
        tab.commit = [&](const ImageEdits &updated) { savedCrop = updated.referenceCrop; };
        QTimer::singleShot(0, &tab, [&] {
            auto *dialog = tab.findChild<QDialog *>();
            if (!dialog)
                return;
            const auto sliders = dialog->findChildren<QSlider *>();
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            auto *visible = dialog->findChild<QLabel *>("referenceCropPreview");
            auto *blend = dialog->findChild<QCheckBox *>("referenceCropBlend");
            if (sliders.size() != 3 || !buttons || !visible || !blend) {
                dialog->reject();
                return;
            }
            if (sliders[0]->value() != 100 || !sliders[2]->isEnabled()) {
                dialog->reject();
                return;
            }
            sliders[2]->setValue(78);
            verticalMoved = sliders[0]->value() > 100 && sliders[2]->value() == 78;
            buttons->button(QDialogButtonBox::RestoreDefaults)->click();
            verticalMoved = verticalMoved && sliders[0]->value() == 100 && sliders[2]->value() == 50;
            blend->setChecked(true);
            const auto center = visible->rect().center();
            QTest::mousePress(visible, Qt::LeftButton, Qt::NoModifier, center);
            QTest::mouseMove(visible, center + QPoint(12, -16));
            QTest::mouseRelease(visible, Qt::LeftButton, Qt::NoModifier, center + QPoint(12, -16));
            dragged = sliders[0]->value() == 115 && sliders[1]->value() < 50 && sliders[2]->value() > 50;
            buttons->button(QDialogButtonBox::Save)->click();
        });
        auto *cropButton = tab.findChild<QPushButton *>("cropReference");
        QVERIFY(cropButton);
        cropButton->click();
        QVERIFY(verticalMoved && dragged && savedCrop);
        const auto centered = referenceCropRect(inset.size(), capture.frame.size(), 1.15);
        QVERIFY(savedCrop->x() < centered.x() && savedCrop->y() > centered.y());
    }

    void synthetic()
    {
        const auto result = decodeImage(syntheticJpeg());
        QCOMPARE(result.jpegSize, QSize(20, 30));
        QCOMPARE(result.frame.size(), QSize(2, 3));
        QCOMPARE(result.frame.samples(), (std::vector<quint16>{18002, 18005, 18001, 18004, 18000, 18003}));
        QCOMPARE(Frame::deserialize(result.frame.serialize()).samples(), result.frame.samples());
        QVERIFY(!result.frame.at(QPoint(2, 0)));
        const auto image = renderThermal(result.frame, Palette::Gray, automaticScale(result.frame));
        QCOMPARE(image.size(), result.frame.size());
        QVERIFY(evaluate(result.frame, Mark{MarkType::Spot, {QPoint(0, 0)}, {}, {}}).stats);
        QVERIFY(!evaluate(result.frame, Mark{MarkType::Spot, {QPoint(-1, 0)}, {}, {}}).stats);
    }

    void rejectMalformed()
    {
        QVERIFY_THROWS_EXCEPTION(Error, decodeImage(syntheticJpeg(true)));
        QVERIFY_THROWS_EXCEPTION(Error, decodeImage(syntheticJpeg(false, 8)));
        QVERIFY_THROWS_EXCEPTION(Error, decodeImage(syntheticJpeg().chopped(2)));
        QVERIFY_THROWS_EXCEPTION(Error, Frame::deserialize(QByteArray("broken")));
    }

    void originals()
    {
        const QDir source(qEnvironmentVariable("THERMOSUITE_FIXTURES_DIR"));
        const auto files = source.entryList({QStringLiteral("Xinf_*.jpg")}, QDir::Files);
        QVERIFY2(files.size() >= 7, "At least seven private original JPGs are required.");
        QVERIFY(QFileInfo::exists(reference()));
        for (const auto &file : files) {
            const auto result = decodeImage(readBytes(source.filePath(file)));
            QCOMPARE(result.jpegSize, QSize(1336, 1782));
            QCOMPARE(result.frame.size(), QSize(192, 256));
            QCOMPARE(result.frame.samples().size(), size_t(49152));
            QVERIFY(result.frame.statistics().maximum > result.frame.statistics().minimum);
            qInfo().noquote() << file << "passed";
        }
        const auto known = decodeImage(readBytes(reference())).frame.statistics();
        QVERIFY(qAbs(known.minimum - 19.10) < 0.001);
        QVERIFY(qAbs(known.maximum - 56.85) < 0.001);
        QVERIFY(qAbs(known.mean - 27.723027) < 0.001);
    }

    void measurementTools()
    {
        const Frame frame(QSize(4, 3), {17500, 17600, 17700, 17800, 17900, 18000, 18100, 18200,
                                       18300, 18400, 18500, 18600});
        const Mark line{MarkType::Line, {QPoint(0, 1), QPoint(3, 1)}, {}, {}};
        const auto profile = evaluate(frame, line);
        QCOMPARE(profile.profile.size(), 4);
        QCOMPARE(profile.profile.last().first, 3.0);
        QCOMPARE(profile.minimumPoint, QPoint(0, 1));
        QCOMPARE(profile.maximumPoint, QPoint(3, 1));
        const Mark box{MarkType::Rectangle, {QPoint(1, 0), QPoint(3, 2)}, {}, {}};
        const auto area = evaluate(frame, box);
        QCOMPARE(area.samples, 9);
        QCOMPARE(area.minimumPoint, QPoint(1, 0));
        QCOMPARE(area.maximumPoint, QPoint(3, 2));
        const Mark ellipse{MarkType::Ellipse, {QPoint(0, 0), QPoint(2, 2)}, {}, {}};
        QCOMPARE(evaluate(frame, ellipse).samples, 9);
        const Mark polygon{MarkType::Polygon, {QPoint(0, 0), QPoint(2, 0), QPoint(0, 2)}, {}, {}};
        QCOMPARE(evaluate(frame, polygon).samples, 6);
        const Mark delta{MarkType::Delta, {QPoint(3, 2), QPoint(0, 0)}, {}, {}};
        QCOMPARE(evaluate(frame, delta).delta.value(), 1100 / 64.0);
        QCOMPARE(evaluate(frame, Mark{MarkType::Hot, {}, {}, {}}).maximumPoint, QPoint(3, 2));
        QCOMPARE(evaluate(frame, Mark{MarkType::Cold, {}, {}, {}}).minimumPoint, QPoint(0, 0));
        const TemperatureBand band{Frame::celsius(18000), Frame::celsius(18000)};
        const ImageEdits edits{{line, box, ellipse, polygon, delta}, band};
        QCOMPARE(decodeEdits(encodeEdits(edits), frame), edits);
        const auto bins = histogram(frame, 40);
        QCOMPARE(std::accumulate(bins.counts.begin(), bins.counts.end(), 0), 12);
        const auto region = histogram(frame, 12, &box);
        QCOMPARE(std::accumulate(region.counts.begin(), region.counts.end(), 0), 9);
        QCOMPARE(region.minimum, 17600);
        QCOMPARE(region.upperExclusive, 18601);
        QCOMPARE(palettes().size(), 9);
        for (const auto palette : palettes()) {
            const auto rendered = renderThermal(frame, palette, automaticScale(frame), band);
            QCOMPARE(rendered.pixel(1, 1), qRgb(247, 20, 181));
            QVERIFY(rendered.pixel(0, 0) != rendered.pixel(3, 2));
        }
    }

    void assessmentHandoff()
    {
        Frame frame(QSize(2, 2), {18400, 18600, 18800, 19000});
        AssessmentDraft original{{{"Prüfobjekt", "Lager"}, {"Nutzerhinweise", "Vergleich zur Antriebsseite"}},
                                 "Lokale Erwärmung sichtbar.", "Referenzmessung wiederholen."};
        const auto restored = decodeAssessment(encodeAssessment(original));
        QCOMPARE(restored.context, original.context);
        QCOMPARE(restored.findings, original.findings);
        QCOMPARE(restored.recommendation, original.recommendation);
        ImageEdits edits{{Mark{MarkType::Hot, {}, {}, {}}}, {}};
        const auto prompt = assessmentPrompt(restored, frame, edits, Palette::Iron, automaticScale(frame));
        QVERIFY(prompt.contains("Lager"));
        QVERIFY(prompt.contains("Vergleich zur Antriebsseite"));
        QVERIFY(prompt.contains("23.73"));
        QVERIFY(prompt.contains("Maximum im Bild"));
        QVERIFY(!prompt.contains("Referenzmessung wiederholen."));
    }

    void openAiProtocol()
    {
        const QJsonObject account{{"models", QJsonArray{
            QJsonObject{{"slug", "gpt-6-luna"}, {"display_name", "Luna"}, {"visibility", "list"}},
            QJsonObject{{"slug", "gpt-6.2-sol"}, {"visibility", "hidden"}},
            QJsonObject{{"slug", "gpt-image-2.5-flare"}, {"visibility", "list"}},
            QJsonObject{{"slug", "gpt-6-test"}, {"visibility", "list"},
                        {"input_modalities", QJsonArray{"text"}}}
        }}};
        const auto models = parseAssessmentModels(account, AssessmentMode::ChatGpt);
        QCOMPARE(models.size(), 1);
        QCOMPARE(models.first().id, QStringLiteral("gpt-6-luna"));
        QCOMPARE(models.first().label, QStringLiteral("Luna"));
        const QJsonObject api{{"data", QJsonArray{
            QJsonObject{{"id", "gpt-6.1-terra"}},
            QJsonObject{{"id", "text-embedding-3-small"}}
        }}};
        QCOMPARE(parseAssessmentModels(api, AssessmentMode::Api).size(), 1);

        const QByteArray sse = "event: response.output_text.delta\r\n"
            "data: {\"type\":\"response.output_text.delta\",\"delta\":\"{\\\"befund\\\":\\\"Auffällig\\\",\"}\r\n\r\n"
            "data: {\"type\":\"response.output_text.delta\",\"delta\":\"\\\"empfehlung\\\":\\\"Prüfen\\\"}\"}\n\n"
            "data: {\"type\":\"response.completed\"}\n\n";
        const auto result = parseAssessmentStream(sse, {});
        QCOMPARE(result.findings, QStringLiteral("Auffällig"));
        QCOMPARE(result.recommendation, QStringLiteral("Prüfen"));
        QVERIFY_THROWS_EXCEPTION(Error, parseAssessmentStream(sse.first(sse.indexOf("completed")), {}));
        QVERIFY_THROWS_EXCEPTION(Error,
            parseAssessmentStream("data: {\"type\":\"response.failed\",\"response\":{\"error\":{"
                                  "\"code\":\"subscription_sharing_usage_limit_exceeded\"}}}\n\n", {}));
    }

    void assessmentCredentials()
    {
        const auto modulus = QByteArray::fromHex(
            "bce4c5dc6975444339356a38fbbe450546887dd3379fe630a093e5f7307a79a6f9336fcdbe01b7a5a6b8e829b28ed502"
            "34f50dcfadc8ee62ce36bf0939e89cff9abfc22bebfab7e261ec37bbac0562446721cf1d05b3eab2ad2f2edebac16b6b"
            "a996e9f6cc175115cb0df97ff1f4c8cc0ee29916a31bb54b10dc5d8b511ba703198a3326a57edd142995addbbc9323b6"
            "377bd539e8e4057a89472f15f84fbb78472a55d9ceac3885d7999c13532d8b3458576ebde1925ed60afafc0fa4b9d096"
            "4734393a282686c4c2e5b5430dd5c2d63d904219619d515e9946e2daf3cb9d904432046d59e9806457302451567c80eb"
            "0944d34b6350b77b5a6a2bde4ead25b1");
        const auto signature = QByteArray::fromHex(
            "1fb659e4f9580e62ce3568028cb2d1aaf7be3d7215bb197fd357f0956cdd5ae5a69a7446359f8f304f3545832fc99cbb"
            "d7845bef4bebba4a9380ad0898743a19378be54de27665c47fb877ff8f2b845e35b388214abd6377be56b576de770683"
            "c4e58fd22e828a47da4c8fb3692a62f643f5a1631c645a43ca26ea56b3b1b5e37b11f21397d9c7f23495373fcbf3f539"
            "3dfa2a36d4a1a2d9849502784f624c6cbeaffaf609faf54565c69b1e5acf69cc7d180d43d534871d7b83dcfb5efd311f"
            "9839bbbfdd8f102078f3c8e00b83b5a63438c9eefd3b9427a2256b358b6d8245f7e599a43aa5441a046f3bc7bcaf2ae5"
            "560ef37883fd62d89b4ba24d5b4ed310");
        const auto exponent = QByteArray::fromHex("010001");
        QVERIFY(verifyRs256(modulus, exponent, "thermosuite-oidc-verification-test", signature));
        QVERIFY(!verifyRs256(modulus, exponent, "modified-test-message", signature));
        QVERIFY(!verifyRs256(modulus, exponent, "thermosuite-oidc-verification-test", signature.chopped(1)));
    }

    void archiveMigration()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        qint64 imageId = 0;
        {
            Archive archive(directory.path());
            imageId = archive.importImage(reference(), archive.projects().first().id);
        }
        const QString connection = QStringLiteral("v1-fixture");
        {
            auto database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
            database.setDatabaseName(directory.filePath("archive.sqlite"));
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec("DROP TABLE assessment_drafts"));
            QVERIFY(query.exec("DROP TABLE image_edits"));
            QVERIFY(query.exec("DROP TABLE reports"));
            QVERIFY(query.exec("DROP TABLE report_templates"));
            QVERIFY(query.exec("PRAGMA user_version=1"));
            QVERIFY(query.prepare("INSERT INTO points VALUES(?,0,20,30)"));
            query.addBindValue(imageId);
            QVERIFY(query.exec());
        }
        QSqlDatabase::removeDatabase(connection);
        Archive migrated(directory.path());
        const auto old = migrated.imageEdits(imageId);
        QCOMPARE(old.marks.size(), 1);
        QCOMPARE(old.marks.first().vertices.first(), QPoint(20, 30));
        auto edited = old;
        edited.marks.append(Mark{MarkType::Hot, {}, {}, {}});
        migrated.saveImageEdits(imageId, old, edited);
        QCOMPARE(migrated.imageEdits(imageId), edited);
    }

    void desktopWorkflow()
    {
        QTemporaryDir archive;
        QTemporaryDir exports;
        QVERIFY(archive.isValid());
        QVERIFY(exports.isValid());
        QVERIFY2(!exifToolPath().isEmpty(), "ExifTool not available");
        {
            MainWindow window(archive.path());
            window.show();
            QMimeData mime;
            mime.setUrls({QUrl::fromLocalFile(reference())});
            QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(&window, &enter);
            QVERIFY(enter.isAccepted());
            QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(&window, &drop);
            QVERIFY(drop.isAccepted());
            auto *tabs = window.findChild<QTabWidget *>("imageTabs");
            QVERIFY(tabs);
            QCOMPARE(tabs->count(), 1);
            auto *view = tabs->currentWidget()->findChild<QGraphicsView *>("thermalView");
            QVERIFY(view);
            auto *list = window.findChild<QListWidget *>("measurementList");
            QVERIFY(list);
            const auto click = view->mapFromScene(QPointF(20.5, 30.5));
            QVERIFY(view->viewport()->rect().contains(click));
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, click);
            QCOMPARE(list->count(), 1);
            auto *maximum = window.findChild<QAction *>("markMaximum");
            auto *minimum = window.findChild<QAction *>("markMinimum");
            QVERIFY(maximum && minimum);
            maximum->trigger();
            minimum->trigger();
            QCOMPARE(list->count(), 3);
            auto *tools = tabs->currentWidget()->findChild<QComboBox *>("markTools");
            QVERIFY(tools);
            tools->setCurrentIndex(tools->findData(int(MarkType::Line)));
            QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, click);
            const auto end = view->mapFromScene(QPointF(60.5, 75.5));
            QTest::mouseMove(view->viewport(), end);
            QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, end);
            QCOMPARE(list->count(), 4);

            window.exportCurrent(exports.filePath("test.jpg"), false);
            window.exportCurrent(exports.filePath("test.pdf"), true);
            QVERIFY(!QImageReader(exports.filePath("test.jpg")).read().isNull());
            QVERIFY(readBytes(exports.filePath("test.pdf")).startsWith("%PDF-"));
            if (const auto qa = qEnvironmentVariable("THERMOSUITE_QA_DIR"); !qa.isEmpty()) {
                QVERIFY(QDir().mkpath(qa));
                const QDir directory(qa);
                ReportTemplate layout = defaultReportTemplate();
                layout.header = QStringLiteral("Prüftechnik Musterbetrieb\nThermografische Anlagenprüfung");
                layout.footer = QStringLiteral("Musterbetrieb · Technische Prüfung");
                layout.logo = QImage(300, 95, QImage::Format_RGB32);
                layout.logo.fill(QColor("#155578"));
                { QPainter logo(&layout.logo); logo.setPen(Qt::white);
                  logo.drawText(layout.logo.rect(), Qt::AlignCenter, QStringLiteral("MUSTERLOGO")); }
                const auto frame = decodeImage(readBytes(reference())).frame;
                ImageEdits edits{{Mark{MarkType::Line, {QPoint(20, 30), QPoint(60, 75)}, {}, {}},
                    Mark{MarkType::Hot, {}, {}, {}}, Mark{MarkType::Cold, {}, {}, {}}}, {}};
                auto results = evaluateMarks(frame, edits);
                const auto thermal = renderPresentation(frame, Palette::Iron, automaticScale(frame), edits);
                const ReportImage figure{QStringLiteral("Antrieb · Thermografie"), QStringLiteral("Ansicht des Prüflings"),
                    thermal, {{QStringLiteral("Linienprofil"), markSummary(edits.marks.first(), results.first())}},
                    {{QStringLiteral("Kamera"), QStringLiteral("InfiRay P2 Pro")}},
                    {{QStringLiteral("Linienprofil"), renderProfile(results.first())}},
                    QStringLiteral("Der Bildkommentar bleibt mit dem Wärmebild auf einer Seite."), {}};
                auto nextFigure = figure;
                nextFigure.name = QStringLiteral("Zweite Aufnahme");
                nextFigure.diagrams.clear();
                nextFigure.freeText.clear();
                for (int i = 1; i <= 70; ++i)
                    nextFigure.freeText += QStringLiteral("Kommentarzeile %1 der zweiten Aufnahme.\n").arg(i);
                ReportData report{layout, QStringLiteral("Prüfbericht · Antrieb"),
                    {{QStringLiteral("Prüfer"), QStringLiteral("Musterperson")},
                     {QStringLiteral("Berichtsnummer"), QStringLiteral("THERMO-MUSTER-01")}},
                    {figure, nextFigure}, renderThermal(frame, Palette::Iron, automaticScale(frame)),
                    QStringLiteral("Freier Befundtext\nZweite Zeile des Prüfberichts."),
                    QStringLiteral("Vergleichsmessung vorbereiten.")};
                writeBytes(directory.filePath("report.pdf"), reportPdf(report));
                auto longConclusion = report;
                longConclusion.findings.clear();
                for (int i = 1; i <= 100; ++i)
                    longConclusion.findings += QStringLiteral("Befundzeile %1 mit einer beschriebenen Beobachtung.\n").arg(i);
                writeBytes(directory.filePath("report-long.pdf"), reportPdf(longConclusion));
                auto *theme = window.findChild<QAction *>("darkDesign");
                QVERIFY(theme);
                const bool prior = theme->isChecked();
                theme->setChecked(true);
                QVERIFY(window.grab().save(directory.filePath("desktop.png")));
                auto *menu = window.menuBar()->actions().first()->menu();
                menu->popup(window.mapToGlobal(QPoint(0, 30)));
                QTest::qWait(120);
                QVERIFY(menu->grab().save(directory.filePath("dark-menu.png")));
                menu->hide();
                theme->setChecked(prior);
            }
        }
        {
            Archive reopened(archive.path());
            QCOMPARE(reopened.images().size(), 1);
            const auto entry = reopened.images().first();
            const auto original = reopened.loadImage(entry.id);
            QCOMPARE(readBytes(original.original), readBytes(reference()));
            QCOMPARE(reopened.importImage(reference(), entry.project), entry.id);
            const auto edits = reopened.imageEdits(entry.id);
            QCOMPARE(edits.marks.size(), 4);
            QCOMPARE(edits.marks.first().vertices, (QList<QPoint>{QPoint(20, 30)}));
            auto layout = defaultReportTemplate();
            layout.name = "Werkstatt";
            layout.header = "Werkstatt-Muster";
            layout.fields.append(ReportField{QStringLiteral("Freitext"), QStringLiteral("Vorbelegt")});
            layout.logo = QImage(24, 24, QImage::Format_RGB32);
            layout.logo.fill(Qt::darkBlue);
            reopened.saveTemplate(layout.name, encodeTemplate(layout));
            const auto saved = decodeTemplate(reopened.templateData(layout.name));
            QCOMPARE(saved.header, layout.header);
            QCOMPARE(saved.fields, layout.fields);
            QCOMPARE(saved.logo.pixel(0, 0), layout.logo.pixel(0, 0));
            const auto pdf = readBytes(exports.filePath("test.pdf"));
            reopened.saveReport(QStringLiteral("P2"), pdf);
            QCOMPARE(reopened.reportPdf(reopened.reports().first().id), pdf);
            const AssessmentDraft draft{{{"Nutzerhinweise", "Testkontext"}}, "Befundentwurf", "Prüfen"};
            reopened.saveAssessment(entry.id, encodeAssessment(draft));
            const auto loadedDraft = decodeAssessment(reopened.assessment(entry.id));
            QCOMPARE(loadedDraft.findings, draft.findings);
            QCOMPARE(loadedDraft.recommendation, draft.recommendation);
            QVERIFY(original.metadata.contains(QStringLiteral("ThermoSuite")));
            QVERIFY(original.metadata.contains(QStringLiteral("InfiRay:IJPEGVersion")));
            auto invalid = edits;
            invalid.marks.append(Mark{MarkType::Spot, {QPoint(-1, 0)}, {}, {}});
            QVERIFY_THROWS_EXCEPTION(Error, reopened.saveImageEdits(entry.id, edits, invalid));
            QCOMPARE(reopened.imageEdits(entry.id), edits);
            QVERIFY_THROWS_EXCEPTION(Error, reopened.saveImageEdits(entry.id, ImageEdits{}, edits));
            writeBytes(original.original, "changed");
            QVERIFY_THROWS_EXCEPTION(Error, reopened.loadImage(entry.id));
        }
    }
};

QTEST_MAIN(ThermoTests)
#include "tests.moc"
