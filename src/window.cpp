#include "window.h"
#include "image_tab.h"
#include "report_dialogs.h"
#include "assessment_dialog.h"
#include "reports.h"

#include <QApplication>
#include <QDate>
#include <QDateTime>
#include <QInputDialog>
#include <QSignalBlocker>
#include <QStyle>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QImageReader>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenuBar>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>


namespace thermo {
namespace {
QString tr(const char *message) { return QCoreApplication::translate("ThermoDesktop", message); }
QString temp(double value) { return tr("%1 °C").arg(QLocale().toString(value, 'f', 2)); }

QPalette darkPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#222a34"));
    palette.setColor(QPalette::Base, QColor("#19212a"));
    palette.setColor(QPalette::AlternateBase, QColor("#273240"));
    palette.setColor(QPalette::Button, QColor("#354150"));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText,
                            QPalette::ToolTipText})
        palette.setColor(role, QColor("#eef2f6"));
    palette.setColor(QPalette::ToolTipBase, QColor("#222a34"));
    palette.setColor(QPalette::Highlight, QColor("#155578"));
    palette.setColor(QPalette::BrightText, Qt::white);
    palette.setColor(QPalette::PlaceholderText, QColor("#a6b4c3"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, QColor("#8693a3"));
    return palette;
}
}

MainWindow::MainWindow(QString root, QWidget *parent)
    : QMainWindow(parent), archive_(std::move(root)), tabs_(new QTabWidget(this)),
      tree_(new QTreeWidget(this)), archiveSearch_(new QLineEdit(this)), metadata_(new QPlainTextEdit(this)),
      points_(new QListWidget(this)), cursor_(new QLabel(this)), viewMenu_(nullptr)
{
    setWindowTitle(QStringLiteral("ThermoSuite"));
    resize(1270, 820);
    setAcceptDrops(true);
    setCentralWidget(tabs_);
    tabs_->setObjectName(QStringLiteral("imageTabs"));
    tabs_->setTabsClosable(true);
    tabs_->setMovable(true);
    connect(tabs_, &QTabWidget::tabCloseRequested, this, [this](int index) {
        auto *page = tabs_->widget(index);
        tabs_->removeTab(index);
        page->deleteLater();
    });
    connect(tabs_, &QTabWidget::currentChanged, this, [this] { refreshDetails(); });

    auto *file = menuBar()->addMenu(tr("Datei"));
    viewMenu_ = menuBar()->addMenu(tr("Ansicht"));
    auto *newProjectAction = file->addAction(tr("Neues Projekt…"), this, &MainWindow::newProject);
    auto *importFiles = file->addAction(tr("JPG importieren…"), this, [this] {
        importPaths(QFileDialog::getOpenFileNames(this, tr("Originalaufnahmen auswählen"), {},
                                               tr("JPEG-Bilder (*.jpg *.jpeg)")));
    });
    importFiles->setShortcut(QKeySequence::Open);
    auto *importFolder = file->addAction(tr("Ordner importieren…"), this, [this] {
        const auto folder = QFileDialog::getExistingDirectory(this, tr("Bildordner auswählen"));
        if (!folder.isEmpty())
            importPaths({folder});
    });
    file->addSeparator();
    auto *jpg = file->addAction(tr("Präsentations-JPG…"), this, &MainWindow::saveExport);
    auto *measureMenu = menuBar()->addMenu(tr("Messung"));
    auto *reportMenu = menuBar()->addMenu(tr("Bericht"));
    auto *settings = menuBar()->addMenu(tr("Einstellungen"));
    settings->addAction(tr("KI-Bewertung…"), this, [this] { configureAssessment(this); });
    auto *assessment = reportMenu->addAction(tr("Bild bewerten…"), this, &MainWindow::assessImage);
    auto *pdf = reportMenu->addAction(tr("Bericht erstellen…"), this, &MainWindow::createReport);
    pdf->setObjectName(QStringLiteral("createReport"));
    auto *templates = reportMenu->addAction(tr("Berichtsvorlagen…"), this, [this] {
        try { configureReportTemplates(archive_, this); }
        catch (const Error &failure) { showError(failure.message); }
    });
    templates->setObjectName(QStringLiteral("reportTemplates"));
    reportMenu->addAction(tr("Archivierte Berichte…"), this, &MainWindow::showReportArchive);
    auto *maximum = measureMenu->addAction(tr("Maximum im Bild markieren"), this, [this] {
        if (auto *tab = activeImage())
            tab->chooseTool(MarkType::Hot);
    });
    maximum->setObjectName(QStringLiteral("markMaximum"));
    auto *minimum = measureMenu->addAction(tr("Minimum im Bild markieren"), this, [this] {
        if (auto *tab = activeImage())
            tab->chooseTool(MarkType::Cold);
    });
    minimum->setObjectName(QStringLiteral("markMinimum"));
    measureMenu->addAction(tr("Isotherme einstellen…"), this, &MainWindow::configureIsotherm);
    measureMenu->addSeparator();
    measureMenu->addAction(tr("Markierung verschieben"), this, [this] {
        if (auto *tab = activeImage())
            tab->beginMove(false);
    });
    measureMenu->addAction(tr("Beschriftung verschieben"), this, [this] {
        if (auto *tab = activeImage())
            tab->beginMove(true);
    });
    measureMenu->addAction(tr("Textnotiz bearbeiten…"), this, &MainWindow::editNote);
    auto *undo = measureMenu->addAction(tr("Rückgängig"), this, [this] { restoreEdit(true); });
    undo->setShortcut(QKeySequence::Undo);
    auto *redo = measureMenu->addAction(tr("Wiederholen"), this, [this] { restoreEdit(false); });
    redo->setShortcut(QKeySequence::Redo);
    file->addSeparator();
    file->addAction(tr("Beenden"), this, &QWidget::close);

    auto *toolbar = addToolBar(tr("Datei"));
    toolbar->setObjectName(QStringLiteral("fileToolbar"));
    toolbar->addActions({newProjectAction, importFiles, importFolder});
    toolbar->addSeparator();
    toolbar->addActions({jpg, pdf, assessment});
    toolbar->addSeparator();
    toolbar->addActions({maximum, minimum});

    tree_->setObjectName(QStringLiteral("archiveTree"));
    tree_->setHeaderHidden(true);
    tree_->setIconSize(QSize(52, 52));
    tree_->setMinimumWidth(245);
    auto *archivePanel = new QWidget(this);
    auto *archiveLayout = new QVBoxLayout(archivePanel);
    archiveLayout->setContentsMargins(4, 4, 4, 4);
    archiveSearch_->setPlaceholderText(tr("Projekt oder Bild suchen"));
    archiveSearch_->setAccessibleName(tr("Projektarchiv durchsuchen"));
    archiveSearch_->setObjectName(QStringLiteral("archiveSearch"));
    archiveSearch_->setClearButtonEnabled(true);
    archiveLayout->addWidget(archiveSearch_);
    archiveLayout->addWidget(tree_);
    auto *archiveDock = dock(tr("Projektarchiv"), QStringLiteral("archiveDock"), archivePanel, Qt::LeftDockWidgetArea);
    auto *search = viewMenu_->addAction(tr("Projektarchiv durchsuchen"), this, [this, archiveDock] {
        archiveDock->show();
        archiveSearch_->setFocus(Qt::ShortcutFocusReason);
        archiveSearch_->selectAll();
    });
    search->setShortcut(QKeySequence::Find);
    connect(archiveSearch_, &QLineEdit::textChanged, this, &MainWindow::filterArchive);
    for (const int direction : {-1, 1}) {
        auto *browse = viewMenu_->addAction(direction < 0 ? tr("Vorheriges Archivbild") : tr("Nächstes Archivbild"),
                                           this, [this, direction] { browseArchive(direction); });
        browse->setObjectName(direction < 0 ? QStringLiteral("archivePrevious") : QStringLiteral("archiveNext"));
        browse->setShortcut(QKeySequence(QKeyCombination(Qt::AltModifier, direction < 0 ? Qt::Key_Left : Qt::Key_Right)));
    }
    connect(tree_, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) {
        const auto id = item->data(0, Qt::UserRole + 1).toLongLong();
        if (id)
            openImage(id);
    });

    auto *pointPanel = new QWidget(this);
    auto *pointLayout = new QVBoxLayout(pointPanel);
    auto *remove = new QPushButton(tr("Markierung entfernen"), pointPanel);
    auto *profile = new QPushButton(tr("Linienprofil…"), pointPanel);
    auto *histogram = new QPushButton(tr("Histogramm…"), pointPanel);
    auto *charts = new QHBoxLayout;
    charts->addWidget(profile);
    charts->addWidget(histogram);
    points_->setObjectName(QStringLiteral("measurementList"));
    points_->setWordWrap(true);
    pointLayout->addWidget(points_);
    pointLayout->addLayout(charts);
    pointLayout->addWidget(remove);
    connect(remove, &QPushButton::clicked, this, &MainWindow::removeMark);
    connect(profile, &QPushButton::clicked, this, [this] { showChart(true); });
    connect(histogram, &QPushButton::clicked, this, [this] { showChart(false); });
    connect(points_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (auto *tab = activeImage())
            tab->setSelected(row);
    });
    connect(points_, &QListWidget::itemDoubleClicked, this, [this] {
        if (const auto *tab = activeImage(); tab && tab->selected >= 0) {
            const auto type = tab->edits.marks.at(tab->selected).type;
            if (type == MarkType::Note)
                editNote();
            else if (isProfile(type))
                showChart(true);
        }
    });
    auto *measurements = dock(tr("Messungen und Notizen"), QStringLiteral("pointsDock"), pointPanel, Qt::RightDockWidgetArea);
    metadata_->setReadOnly(true);
    metadata_->setMinimumWidth(300);
    auto *meta = dock(tr("Metadaten"), QStringLiteral("metadataDock"), metadata_, Qt::RightDockWidgetArea);
    splitDockWidget(measurements, meta, Qt::Vertical);
    statusBar()->addPermanentWidget(cursor_);
    statusBar()->showMessage(tr("InfiRay-JPGs hierher ziehen oder über „JPG importieren“ öffnen."));

    viewMenu_->addSeparator();
    QApplication::setStyle(QStringLiteral("Fusion"));
    const auto light = QApplication::style()->standardPalette();
    auto *theme = viewMenu_->addAction(tr("Dunkles Design"));
    theme->setObjectName(QStringLiteral("darkDesign"));
    theme->setCheckable(true);
    const auto applyTheme = [light](bool dark) {
        QApplication::setPalette(dark ? darkPalette() : light);
        qApp->setStyleSheet(dark ? QStringLiteral(
            "QMenuBar, QMenu { background: #202a36; color: #f2f6fa; }"
            "QMenuBar::item { background: transparent; color: #f2f6fa; padding: 5px 10px; }"
            "QMenuBar::item:selected, QMenuBar::item:pressed, QMenu::item:selected "
            "{ background: #155578; color: #ffffff; }"
            "QMenu::item { color: #f2f6fa; padding: 5px 26px 5px 23px; }"
            "QMenu::item:disabled, QMenuBar::item:disabled { color: #a8b6c5; }"
            "QMenu::separator { height: 1px; background: #485669; margin: 4px 8px; }") : QString{});
    };
    connect(theme, &QAction::toggled, this, [applyTheme](bool dark) {
        applyTheme(dark);
        QSettings().setValue(QStringLiteral("dark"), dark);
    });
    const bool dark = QSettings().value(QStringLiteral("dark"), false).toBool();
    applyTheme(dark);
    theme->setChecked(dark);
    menuBar()->addMenu(tr("Hilfe"))->addAction(tr("Über ThermoSuite und Lizenzen"), this, &MainWindow::showLicenses);
    refreshArchive(0);
    refreshDetails();
}

QDockWidget *MainWindow::dock(const QString &title, const QString &name, QWidget *widget,
                              Qt::DockWidgetArea area)
{
    auto *result = new QDockWidget(title, this);
    result->setObjectName(name);
    result->setWidget(widget);
    addDockWidget(area, result);
    viewMenu_->addAction(result->toggleViewAction());
    return result;
}

ImageTab *MainWindow::activeImage() const { return static_cast<ImageTab *>(tabs_->currentWidget()); }

qint64 MainWindow::selectedProject() const
{
    const auto *current = tree_->currentItem();
    return current ? current->data(0, Qt::UserRole).toLongLong() :
        tree_->topLevelItem(0)->data(0, Qt::UserRole).toLongLong();
}

void MainWindow::refreshArchive(qint64 project)
{
    tree_->clear();
    QHash<qint64, QTreeWidgetItem *> folders;
    for (const auto &item : archive_.projects()) {
        auto *folder = new QTreeWidgetItem(tree_, {item.name});
        folder->setData(0, Qt::UserRole, item.id);
        folder->setToolTip(0, QStringList{item.customer, item.object, item.description}.join(QLatin1Char('\n')).trimmed());
        folders.insert(item.id, folder);
        if (item.id == project)
            tree_->setCurrentItem(folder);
    }
    for (const auto &item : archive_.images()) {
        auto *node = new QTreeWidgetItem(folders.value(item.project), {item.name});
        node->setData(0, Qt::UserRole, item.project);
        node->setToolTip(0, item.name);
        node->setData(0, Qt::UserRole + 1, item.id);
        QImageReader reader(archive_.originalPath(item.hash), "jpeg");
        reader.setScaledSize(reader.size().scaled(QSize(52, 52), Qt::KeepAspectRatio));
        node->setIcon(0, QIcon(QPixmap::fromImage(reader.read())));
    }
    tree_->expandAll();
    if (!tree_->currentItem())
        tree_->setCurrentItem(tree_->topLevelItem(0));
    filterArchive();
}

void MainWindow::filterArchive()
{
    const auto query = archiveSearch_->text().trimmed();
    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        auto *folder = tree_->topLevelItem(i);
        const bool projectMatches = folder->text(0).contains(query, Qt::CaseInsensitive) ||
                                    folder->toolTip(0).contains(query, Qt::CaseInsensitive);
        bool visible = projectMatches;
        for (int j = 0; j < folder->childCount(); ++j) {
            auto *image = folder->child(j);
            const bool matches = projectMatches || image->text(0).contains(query, Qt::CaseInsensitive);
            image->setHidden(!matches);
            visible |= matches;
        }
        folder->setHidden(!visible);
        if (!query.isEmpty() && visible)
            folder->setExpanded(true);
    }
}

void MainWindow::browseArchive(int direction)
{
    const auto *tab = activeImage();
    const auto *selection = tree_->currentItem();
    const auto project = tab ? tab->data.entry.project : selectedProject();
    const auto current = tab ? tab->data.entry.id : selection ? selection->data(0, Qt::UserRole + 1).toLongLong() : 0;
    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        const auto *folder = tree_->topLevelItem(i);
        if (folder->isHidden() || folder->data(0, Qt::UserRole).toLongLong() != project)
            continue;
        QList<qint64> images;
        for (int j = 0; j < folder->childCount(); ++j) {
            const auto *image = folder->child(j);
            if (!image->isHidden())
                images.append(image->data(0, Qt::UserRole + 1).toLongLong());
        }
        const auto index = images.indexOf(current);
        const auto target = index < 0 ? (direction < 0 ? images.size() - 1 : 0) : index + direction;
        if (target >= 0 && target < images.size())
            openImage(images.at(target));
        return;
    }
}

void MainWindow::refreshDetails()
{
    const QSignalBlocker block(points_);
    points_->clear();
    metadata_->clear();
    cursor_->clear();
    if (const auto *tab = activeImage()) {
        for (qsizetype i = 0; i < tab->edits.marks.size(); ++i) {
            const auto &mark = tab->edits.marks.at(i);
            const auto summary = markSummary(mark, tab->results.at(i)).simplified();
            auto *item = new QListWidgetItem(tr("%1  %2").arg(i + 1).arg(markName(mark.type)) +
                (summary.isEmpty() ? QString{} : QString(QLatin1Char('\n')) + summary), points_);
            item->setToolTip(summary);
        }
        points_->setCurrentRow(tab->selected);
        metadata_->setPlainText(tr("Umgebungsparameter stammen aus der Kamera.\n\n") +
            QString::fromUtf8(QJsonDocument(tab->data.metadata).toJson(QJsonDocument::Indented)));
    }
}

void MainWindow::openImage(qint64 id)
{
    for (int i = 0; i < tabs_->count(); ++i) {
        if (static_cast<ImageTab *>(tabs_->widget(i))->data.entry.id == id) {
            tabs_->setCurrentIndex(i);
            return;
        }
    }
    try {
        auto *page = new ImageTab(archive_.loadImage(id), archive_.imageEdits(id), tabs_);
        page->hover = [this, page](QPoint position) {
            const auto value = page->data.frame.at(position);
            cursor_->setText(value ? tr("Sensor (%1, %2)    %3").arg(position.x()).arg(position.y()).arg(temp(*value))
                                   : QString{});
        };
        page->status = [this](const QString &message) { showError(message); };
        page->commit = [this, page](const ImageEdits &updated) { applyEdit(page, updated); };
        tabs_->setCurrentIndex(tabs_->addTab(page, page->data.entry.name));
        page->fitImage();
    } catch (const Error &error) {
        showError(error.message);
    }
}

void MainWindow::importPaths(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    const auto project = selectedProject();
    QStringList files;
    for (const auto &path : paths) {
        const QFileInfo info(path);
        if (info.isDir()) {
            for (const auto &file : QDir(path).entryInfoList(QDir::Files | QDir::Readable, QDir::Name)) {
                if (QStringList{QStringLiteral("jpg"), QStringLiteral("jpeg")}.contains(file.suffix().toLower()))
                    files.append(file.absoluteFilePath());
            }
        } else {
            files.append(info.absoluteFilePath());
        }
    }
    files.removeDuplicates();
    QStringList errors;
    QList<qint64> imported;
    for (const auto &file : files) {
        try {
            const auto id = archive_.importImage(file, project);
            if (!imported.contains(id))
                imported.append(id);
        } catch (const Error &error) {
            errors.append(tr("%1: %2").arg(QFileInfo(file).fileName(), error.message));
        }
    }
    if (!imported.isEmpty()) {
        refreshArchive(project);
        openImage(imported.first());
    }
    if (errors.isEmpty()) {
        statusBar()->showMessage(files.isEmpty() ? tr("Keine JPG-Dateien gefunden.")
                                                 : tr("%1 Bilder im Archiv verfügbar.").arg(imported.size()), 7000);
    } else {
        statusBar()->showMessage(tr("%1 Bilder verfügbar, %2 Dateien konnten nicht importiert werden.")
                                 .arg(imported.size()).arg(errors.size()), 10000);
        auto *details = new QDialog(this);
        details->setAttribute(Qt::WA_DeleteOnClose);
        details->setWindowTitle(tr("Importmeldungen"));
        auto *layout = new QVBoxLayout(details);
        auto *text = new QPlainTextEdit(errors.join(QStringLiteral("\n\n")), details);
        text->setReadOnly(true);
        layout->addWidget(text);
        details->resize(620, 260);
        details->show();
    }
}

void MainWindow::newProject()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Neues Projekt"));
    QFormLayout layout(&dialog);
    QLineEdit name, customer, object;
    QPlainTextEdit description;
    layout.addRow(tr("Name"), &name);
    layout.addRow(tr("Kunde"), &customer);
    layout.addRow(tr("Prüfobjekt"), &object);
    layout.addRow(tr("Beschreibung"), &description);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout.addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        try {
            refreshArchive(archive_.createProject(name.text(), customer.text(), object.text(), description.toPlainText()));
        } catch (const Error &error) {
            showError(error.message);
        }
    }
}

void MainWindow::showLicenses()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Über ThermoSuite und Lizenzen"));
    QVBoxLayout layout(&dialog);
    QLabel title(tr("ThermoSuite %1 · Qt %2").arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion())));
    QTabWidget texts;
    const auto show = [&](const QString &name, const QString &resource) {
        auto *display = new QPlainTextEdit;
        display->setReadOnly(true);
        QFile file(resource);
        if (file.open(QIODevice::ReadOnly))
            display->setPlainText(QString::fromUtf8(file.readAll()));
        texts.addTab(display, name);
    };
    show(tr("Komponenten"), QStringLiteral(":/notices/THIRD_PARTY_NOTICES.md"));
    for (const auto &source : QDir(QStringLiteral(":/notices/licenses")).entryList(QDir::Files))
        show(QFileInfo(source).completeBaseName(), QStringLiteral(":/notices/licenses/") + source);
    layout.addWidget(&title);
    layout.addWidget(&texts);
    dialog.resize(780, 520);
    dialog.exec();
}

void MainWindow::showError(const QString &message) { statusBar()->showMessage(message, 12000); }

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const auto &url : event->mimeData()->urls())
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    if (!paths.isEmpty()) {
        event->acceptProposedAction();
        importPaths(paths);
    }
}
}
