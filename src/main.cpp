#include "window.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QLibraryInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QTranslator>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ThermoSuite"));
    app.setApplicationVersion(QStringLiteral(THERMOSUITE_VERSION));
    app.setOrganizationName(QStringLiteral("ThermoSuite"));

    QTranslator qtTranslator;
    if (qtTranslator.load(QLocale(), QStringLiteral("qt"), QStringLiteral("_"),
                          QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&qtTranslator);
    QTranslator translator;
    if (translator.load(QLocale(), QStringLiteral("thermosuite"), QStringLiteral("_"),
                        QCoreApplication::applicationDirPath() + QStringLiteral("/translations")))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate("ThermoSuite", "Radiometrische Thermografie"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption archive(QStringLiteral("archiv"),
        QCoreApplication::translate("ThermoSuite", "Lokales Archivverzeichnis verwenden."),
        QStringLiteral("ordner"));
    parser.addOption(archive);
    parser.addPositionalArgument(QStringLiteral("bilder"),
        QCoreApplication::translate("ThermoSuite", "Zu importierende JPG-Dateien oder Ordner."),
        QStringLiteral("[bilder…]"));
    parser.process(app);

    const QString defaultRoot = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath(QStringLiteral("Archiv"));
    const auto root = parser.isSet(archive) ? parser.value(archive) : defaultRoot;
    try {
        thermo::MainWindow window(root);
        QSettings settings;
        window.restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
        window.restoreState(settings.value(QStringLiteral("docks")).toByteArray());
        window.show();
        if (!parser.positionalArguments().isEmpty())
            window.importPaths(parser.positionalArguments());
        const auto status = app.exec();
        settings.setValue(QStringLiteral("geometry"), window.saveGeometry());
        settings.setValue(QStringLiteral("docks"), window.saveState());
        return status;
    } catch (const thermo::Error &error) {
        QMessageBox::critical(nullptr, app.applicationName(), error.message);
        return 1;
    }
}
