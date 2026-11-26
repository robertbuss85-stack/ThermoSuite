#include "metadata.h"
#include "core.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoArchive", text); }
}

QString exifToolPath()
{
    QString configured = qEnvironmentVariable("THERMOSUITE_EXIFTOOL");
    if (!configured.isEmpty()) {
        const QFileInfo file(configured);
        return file.isAbsolute() && file.isExecutable() ? file.absoluteFilePath() : QString{};
    }
    QStringList directories{QCoreApplication::applicationDirPath()};
    const auto path = QString::fromLocal8Bit(qgetenv("PATH")).split(QDir::listSeparator(), Qt::SkipEmptyParts);
    for (const auto &candidate : path)
        if (QDir::isAbsolutePath(candidate))
            directories.append(candidate);
    return QStandardPaths::findExecutable(QStringLiteral("exiftool"), directories);
}

QJsonObject readMetadata(const QString &path)
{
    const auto tool = exifToolPath();
    if (tool.isEmpty())
        throw Error(tr("ExifTool fehlt. Bitte installieren oder THERMOSUITE_EXIFTOOL setzen."));

    QProcess process;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(environment);
    process.setProgram(tool);
    process.setArguments({QStringLiteral("-config"), QString{}, QStringLiteral("-json"),
        QStringLiteral("-G1:4"), QStringLiteral("-a"), QStringLiteral("-u"),
        QStringLiteral("-n"), QFileInfo(path).absoluteFilePath()});
    process.start();
    if (!process.waitForStarted(2500))
        throw Error(tr("ExifTool konnte nicht gestartet werden."));

    constexpr qint64 limit = 4 * 1024 * 1024;
    QByteArray json;
    QElapsedTimer clock;
    clock.start();
    while (process.state() != QProcess::NotRunning && clock.elapsed() < 10000) {
        process.waitForReadyRead(100);
        json += process.readAllStandardOutput();
        process.readAllStandardError();
        if (json.size() > limit)
            break;
    }
    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(1500);
        throw Error(tr("ExifTool hat das Zeit- oder Ausgabelimit überschritten."));
    }
    json += process.readAllStandardOutput();
    if (json.size() > limit || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        throw Error(tr("ExifTool konnte die Metadaten nicht lesen."));
    const auto result = QJsonDocument::fromJson(json).array();
    if (result.size() != 1 || !result.first().isObject())
        throw Error(tr("ExifTool lieferte ungültige Metadaten."));
    auto tags = result.first().toObject();
    tags.remove(QStringLiteral("SourceFile"));
    for (auto it = tags.begin(); it != tags.end();) {
        if (it.key().startsWith(QStringLiteral("System:")))
            it = tags.erase(it);
        else
            ++it;
    }
    return tags;
}
}
