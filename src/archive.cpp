#include "archive.h"
#include "metadata.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDateTime>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoArchive", text); }

void require(bool ok, const QSqlQuery &query)
{
    if (!ok)
        throw Error(tr("SQLite: %1").arg(query.lastError().text()));
}

QSqlQuery sql(const QSqlDatabase &database, const QString &statement,
              const QVariantList &parameters = {})
{
    QSqlQuery query(database);
    require(query.prepare(statement), query);
    for (const auto &value : parameters)
        query.addBindValue(value);
    require(query.exec(), query);
    return query;
}

class Transaction {
public:
    explicit Transaction(QSqlDatabase database) : database_(database)
    {
        sql(database_, QStringLiteral("BEGIN IMMEDIATE"));
    }
    ~Transaction()
    {
        if (!committed_)
            QSqlQuery(database_).exec(QStringLiteral("ROLLBACK"));
    }
    void commit()
    {
        sql(database_, QStringLiteral("COMMIT"));
        committed_ = true;
    }
private:
    QSqlDatabase database_;
    bool committed_ = false;
};

QString hashOf(QByteArrayView bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

ImageEntry entry(const QSqlQuery &query)
{
    return {query.value(0).toLongLong(), query.value(1).toLongLong(),
            query.value(2).toString(), query.value(3).toString()};
}
}

Archive::Archive(QString root)
    : root_(QDir(root).absolutePath()), connection_(QUuid::createUuid().toString())
{
    if (!QDir().mkpath(QDir(root_).filePath(QStringLiteral("originals"))))
        throw Error(tr("Das Archivverzeichnis konnte nicht erstellt werden."));
    database_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection_);
    try {
        database_.setDatabaseName(QDir(root_).filePath(QStringLiteral("archive.sqlite")));
        database_.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
        if (!database_.open())
            throw Error(tr("Das SQLite-Archiv konnte nicht geöffnet werden: %1").arg(database_.lastError().text()));
        initialize();
    } catch (...) {
        database_ = {};
        QSqlDatabase::removeDatabase(connection_);
        throw;
    }
}

Archive::~Archive()
{
    database_.close();
    database_ = {};
    QSqlDatabase::removeDatabase(connection_);
}

void Archive::initialize()
{
    sql(database_, QStringLiteral("PRAGMA foreign_keys=ON"));
    Transaction transaction(database_);
    auto version = sql(database_, QStringLiteral("PRAGMA user_version"));
    if (!version.next())
        throw Error(tr("Archivversion nicht lesbar."));
    const int number = version.value(0).toInt();
    version.finish();
    if (number > 3)
        throw Error(tr("Dieses Archiv stammt aus einer neueren ThermoSuite-Version."));
    if (number == 0) {
        sql(database_, QStringLiteral("CREATE TABLE projects (id INTEGER PRIMARY KEY, name TEXT NOT NULL,"
                                      " customer TEXT NOT NULL, object TEXT NOT NULL, description TEXT NOT NULL)"));
        sql(database_, QStringLiteral("CREATE TABLE objects (hash TEXT PRIMARY KEY, relative_path TEXT NOT NULL,"
                                      " matrix BLOB NOT NULL, metadata BLOB NOT NULL)"));
        sql(database_, QStringLiteral("CREATE TABLE images (id INTEGER PRIMARY KEY, project INTEGER NOT NULL"
                                      " REFERENCES projects(id), name TEXT NOT NULL, hash TEXT NOT NULL"
                                      " REFERENCES objects(hash), UNIQUE(project,hash))"));
        sql(database_, QStringLiteral("CREATE TABLE points (image INTEGER NOT NULL REFERENCES images(id)"
                                      " ON DELETE CASCADE, position INTEGER NOT NULL, x INTEGER NOT NULL,"
                                      " y INTEGER NOT NULL, PRIMARY KEY(image,position))"));
        createProject(tr("Standardprojekt"), {}, {}, {});
    }
    if (number < 2) {
        sql(database_, QStringLiteral("CREATE TABLE image_edits (image INTEGER PRIMARY KEY REFERENCES images(id)"
                                      " ON DELETE CASCADE, value BLOB NOT NULL)"));
        sql(database_, QStringLiteral("CREATE TABLE reports (id INTEGER PRIMARY KEY, title TEXT NOT NULL,"
                                      " created TEXT NOT NULL, pdf BLOB NOT NULL)"));
        sql(database_, QStringLiteral("CREATE TABLE report_templates (name TEXT PRIMARY KEY, model BLOB NOT NULL)"));
    }
    if (number < 3) {
        sql(database_, QStringLiteral("CREATE TABLE assessment_drafts (image INTEGER PRIMARY KEY"
                                      " REFERENCES images(id) ON DELETE CASCADE, draft BLOB NOT NULL)"));
        sql(database_, QStringLiteral("PRAGMA user_version=3"));
    }
    transaction.commit();
}

qint64 Archive::createProject(const QString &name, const QString &customer,
                              const QString &object, const QString &description)
{
    if (name.trimmed().isEmpty())
        throw Error(tr("Ein Projekt braucht einen Namen."));
    return sql(database_, QStringLiteral("INSERT INTO projects(name,customer,object,description) VALUES(?,?,?,?)"),
               {name.trimmed(), QString(customer.isNull() ? QStringLiteral("") : customer),
                QString(object.isNull() ? QStringLiteral("") : object),
                QString(description.isNull() ? QStringLiteral("") : description)}).lastInsertId().toLongLong();
}

QList<Project> Archive::projects() const
{
    QList<Project> list;
    auto query = sql(database_, QStringLiteral("SELECT id,name,customer,object,description FROM projects ORDER BY id"));
    while (query.next())
        list.append({query.value(0).toLongLong(), query.value(1).toString(), query.value(2).toString(),
                     query.value(3).toString(), query.value(4).toString()});
    return list;
}

QList<ImageEntry> Archive::images() const
{
    QList<ImageEntry> list;
    auto query = sql(database_, QStringLiteral("SELECT id,project,name,hash FROM images ORDER BY id"));
    while (query.next())
        list.append(entry(query));
    return list;
}

QString Archive::originalPath(const QString &hash) const
{
    static const QRegularExpression sha256(QStringLiteral("\\A[0-9a-f]{64}\\z"));
    if (!sha256.match(hash).hasMatch())
        throw Error(tr("Ungültiger SHA-256-Fingerabdruck im Archiv."));
    return QDir(root_).filePath(QStringLiteral("originals/%1.jpg").arg(hash));
}

qint64 Archive::importImage(const QString &file, qint64 project)
{
    const auto bytes = readBytes(file);
    const auto hash = hashOf(bytes);
    const auto path = originalPath(hash);
    const auto relative = QDir(root_).relativeFilePath(path);

    auto existing = sql(database_, QStringLiteral("SELECT 1 FROM objects WHERE hash=?"), {hash});
    const bool known = existing.next();
    existing.finish();
    QByteArray matrix;
    QByteArray metadata;
    if (!known) {
        const auto decoded = decodeImage(bytes);
        matrix = decoded.frame.serialize();
        // Metadata and pixels must come from the exact byte sequence that was hashed.
        if (QFileInfo::exists(path)) {
            if (hashOf(readBytes(path)) != hash)
                throw Error(tr("Die Integritätsprüfung des Archivoriginals ist fehlgeschlagen."));
        } else {
            writeBytes(path, bytes);
        }
        QImageReader reader(path, "jpeg");
        if (reader.size() != decoded.jpegSize || reader.read().isNull())
            throw Error(tr("Das JPEG-Vorschaubild ist beschädigt."));
        auto tags = readMetadata(path);
        tags.insert(QStringLiteral("ThermoSuite"), decoded.metadata);
        metadata = QJsonDocument(tags).toJson(QJsonDocument::Compact);
    } else if (hashOf(readBytes(path)) != hash) {
        throw Error(tr("Die Integritätsprüfung des Archivoriginals ist fehlgeschlagen."));
    }

    Transaction transaction(database_);
    if (!known)
        sql(database_, QStringLiteral("INSERT INTO objects VALUES(?,?,?,?) ON CONFLICT(hash) DO NOTHING"),
            {hash, relative, matrix, metadata});
    sql(database_, QStringLiteral("INSERT INTO images(project,name,hash) VALUES(?,?,?)"
                                  " ON CONFLICT(project,hash) DO NOTHING"),
        {project, QFileInfo(file).fileName(), hash});
    auto query = sql(database_, QStringLiteral("SELECT id FROM images WHERE project=? AND hash=?"), {project, hash});
    if (!query.next())
        throw Error(tr("Das importierte Bild wurde nicht im Archiv gefunden."));
    const auto id = query.value(0).toLongLong();
    query.finish();
    transaction.commit();
    return id;
}

ArchivedImage Archive::loadImage(qint64 image) const
{
    auto query = sql(database_, QStringLiteral("SELECT i.id,i.project,i.name,i.hash,o.matrix,o.metadata,o.relative_path"
                                               " FROM images i JOIN objects o USING(hash) WHERE i.id=?"), {image});
    if (!query.next())
        throw Error(tr("Bild im Archiv nicht vorhanden."));
    const auto row = entry(query);
    const auto path = originalPath(row.hash);
    if (QDir(root_).relativeFilePath(path) != query.value(6).toString() ||
        hashOf(readBytes(path)) != row.hash)
        throw Error(tr("Die Integritätsprüfung des Archivoriginals ist fehlgeschlagen."));
    return {row, path, Frame::deserialize(query.value(4).toByteArray()),
            QJsonDocument::fromJson(query.value(5).toByteArray()).object()};
}

ReferencePhoto referencePhoto(const ArchivedImage &capture, const QImage &jpeg)
{
    const auto decoder = capture.metadata.value(QStringLiteral("ThermoSuite")).toObject();
    if (decoder.value(QStringLiteral("Decoder")).toString() != QStringLiteral("InfiRay IJPEG") ||
        decoder.value(QStringLiteral("IJPEGVersion")).toString() != QStringLiteral("0.2.2.0") ||
        capture.frame.size() != QSize(192, 256))
        return {};

    const auto original = jpeg.isNull() ? QImageReader(capture.original, "jpeg").read() : jpeg;
    if (original.size() != QSize(1336, 1782))
        return {};

    // Verify both edges of the upper-left inset used by this camera app layout.
    const auto contrast = [&](int x1, int y1, int x2, int y2) {
        const auto a = original.pixelColor(x1, y1);
        const auto b = original.pixelColor(x2, y2);
        return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
    };
    const auto edge = [&contrast](bool vertical, int at, int end) {
        int strong = 0;
        int count = 0;
        for (int i = 16; i < end; i += 4) {
            const int jump = vertical ? contrast(at - 1, i, at, i) : contrast(i, at - 1, i, at);
            const int outside = vertical ? contrast(at + 6, i, at + 7, i)
                                         : contrast(i, at + 6, i, at + 7);
            strong += jump >= 45 && jump > 2 * outside;
            ++count;
        }
        return strong * 5 >= count * 4;
    };
    constexpr int width = 420, height = 499;
    if (!edge(true, width, height - 19) || !edge(false, height, width - 20))
        return {};
    return {original.copy(0, 0, width, height),
            {0, 0, qreal(width) / original.width(), qreal(height) / original.height()}};
}

ImageEdits Archive::imageEdits(qint64 image) const
{
    auto row = sql(database_, QStringLiteral("SELECT o.matrix,e.value FROM images i JOIN objects o USING(hash)"
                                             " LEFT JOIN image_edits e ON i.id=e.image WHERE i.id=?"), {image});
    if (!row.next())
        throw Error(tr("Bild im Archiv nicht vorhanden."));
    if (!row.value(1).isNull())
        return decodeEdits(row.value(1).toByteArray(), Frame::deserialize(row.value(0).toByteArray()));

    // Archives from 0.1.0 used the points table. Load it until a first edit is saved.
    ImageEdits result;
    auto legacy = sql(database_, QStringLiteral("SELECT x,y FROM points WHERE image=? ORDER BY position"), {image});
    while (legacy.next()) {
        const QPoint pixel(legacy.value(0).toInt(), legacy.value(1).toInt());
        result.marks.append(Mark{MarkType::Spot, {pixel}, {}, {}});
    }
    return result;
}

void Archive::saveImageEdits(qint64 image, const ImageEdits &previous, const ImageEdits &updated)
{
    Transaction transaction(database_);
    if (imageEdits(image) != previous)
        throw Error(tr("Die Markierungen wurden inzwischen geändert. Bitte Bild erneut öffnen."));
    auto matrix = sql(database_, QStringLiteral("SELECT o.matrix FROM images i JOIN objects o USING(hash) WHERE i.id=?"),
                      {image});
    if (!matrix.next())
        throw Error(tr("Bild im Archiv nicht vorhanden."));
    const auto frame = Frame::deserialize(matrix.value(0).toByteArray());
    matrix.finish();
    const auto bytes = encodeEdits(updated);
    decodeEdits(bytes, frame);
    sql(database_, QStringLiteral("INSERT INTO image_edits VALUES(?,?)"
                                  " ON CONFLICT(image) DO UPDATE SET value=excluded.value"), {image, bytes});
    transaction.commit();
}

void Archive::saveReport(const QString &title, QByteArrayView pdf)
{
    sql(database_, QStringLiteral("INSERT INTO reports(title,created,pdf) VALUES(?,?,?)"),
        {title, QDateTime::currentDateTimeUtc().toString(Qt::ISODate), pdf.toByteArray()});
}

QList<SavedReport> Archive::reports() const
{
    QList<SavedReport> result;
    auto query = sql(database_, QStringLiteral("SELECT id,title,created FROM reports ORDER BY id DESC"));
    while (query.next())
        result.append({query.value(0).toLongLong(), query.value(1).toString(), query.value(2).toString()});
    return result;
}

QByteArray Archive::reportPdf(qint64 id) const
{
    auto query = sql(database_, QStringLiteral("SELECT pdf FROM reports WHERE id=?"), {id});
    if (!query.next())
        throw Error(tr("Bericht im Archiv nicht vorhanden."));
    return query.value(0).toByteArray();
}

QStringList Archive::reportTemplates() const
{
    QStringList list;
    auto query = sql(database_, QStringLiteral("SELECT name FROM report_templates ORDER BY name"));
    while (query.next())
        list.append(query.value(0).toString());
    return list;
}

QByteArray Archive::templateData(const QString &name) const
{
    auto query = sql(database_, QStringLiteral("SELECT model FROM report_templates WHERE name=?"), {name});
    return query.next() ? query.value(0).toByteArray() : QByteArray{};
}

void Archive::saveTemplate(const QString &name, QByteArrayView data)
{
    sql(database_, QStringLiteral("INSERT INTO report_templates VALUES(?,?)"
                                  " ON CONFLICT(name) DO UPDATE SET model=excluded.model"), {name, data.toByteArray()});
}

QByteArray Archive::assessment(qint64 image) const
{
    auto query = sql(database_, QStringLiteral("SELECT draft FROM assessment_drafts WHERE image=?"), {image});
    return query.next() ? query.value(0).toByteArray() : QByteArray{};
}

void Archive::saveAssessment(qint64 image, QByteArrayView draft)
{
    sql(database_, QStringLiteral("INSERT INTO assessment_drafts VALUES(?,?)"
                                  " ON CONFLICT(image) DO UPDATE SET draft=excluded.draft"), {image, draft.toByteArray()});
}
}
