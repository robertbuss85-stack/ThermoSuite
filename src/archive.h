#pragma once
#include "decoder.h"
#include "measurements.h"
#include <QImage>
#include <QSqlDatabase>
#include <QVector>

namespace thermo {
struct Project {
    qint64 id;
    QString name;
    QString customer;
    QString object;
    QString description;
};

struct ImageEntry {
    qint64 id;
    qint64 project;
    QString name;
    QString hash;
};

struct ArchivedImage {
    ImageEntry entry;
    QString original;
    Frame frame;
    QJsonObject metadata;
};

struct ReferencePhoto {
    QImage image;
    QRectF relativePosition;
};

ReferencePhoto referencePhoto(const ArchivedImage &capture, const QImage &jpeg = {});

struct SavedReport {
    qint64 id;
    QString title;
    QString created;
};

class Archive {
public:
    explicit Archive(QString root);
    ~Archive();
    Archive(const Archive &) = delete;
    Archive &operator=(const Archive &) = delete;

    qint64 createProject(const QString &name, const QString &customer,
                         const QString &object, const QString &description);
    QList<Project> projects() const;
    QList<ImageEntry> images() const;
    qint64 importImage(const QString &file, qint64 project);
    ArchivedImage loadImage(qint64 image) const;
    ImageEdits imageEdits(qint64 image) const;
    void saveImageEdits(qint64 image, const ImageEdits &previous, const ImageEdits &updated);
    void saveReport(const QString &title, QByteArrayView pdf);
    QList<SavedReport> reports() const;
    QByteArray reportPdf(qint64 id) const;
    QStringList reportTemplates() const;
    QByteArray templateData(const QString &name) const;
    void saveTemplate(const QString &name, QByteArrayView data);
    QByteArray assessment(qint64 image) const;
    void saveAssessment(qint64 image, QByteArrayView draft);
    QString originalPath(const QString &hash) const;

private:
    void initialize();
    QString root_;
    QString connection_;
    QSqlDatabase database_;
};
}
