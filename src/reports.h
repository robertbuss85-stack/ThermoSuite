#pragma once

#include "rendering.h"

class QPagedPaintDevice;

namespace thermo {
struct ReportField {
    QString label;
    QString value;
    bool operator==(const ReportField &) const = default;
};

struct ReportTemplate {
    QString name;
    QString title;
    QString header;
    QString footer;
    QImage logo;
    QList<ReportField> fields;
};

struct ReportImage {
    QString name;
    QString caption;
    QImage presentation;
    QList<ReportField> measurements;
    QList<ReportField> metadata;
    QList<QPair<QString, QImage>> diagrams;
    QString freeText;
    QImage reference;
};

struct ReportData {
    ReportTemplate layout;
    QString title;
    QList<ReportField> fields;
    QList<ReportImage> images;
    QImage cover;
    QString findings;
    QString recommendation;
};

ReportTemplate defaultReportTemplate();
QByteArray encodeTemplate(const ReportTemplate &layout);
ReportTemplate decodeTemplate(QByteArrayView data);
bool paintReport(QPagedPaintDevice &device, const ReportData &report);
QByteArray reportPdf(const ReportData &report);
}
