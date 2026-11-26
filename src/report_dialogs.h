#pragma once
#include "archive.h"
#include "reports.h"

class QWidget;

namespace thermo {
struct ReportCandidate {
    qint64 id;
    QString name;
    QImage thumbnail;
};

struct ReportImageSelection {
    qint64 id;
    QString caption;
    QString freeText;
};

struct ReportSelection {
    ReportTemplate layout;
    QString title;
    QList<ReportField> fields;
    QList<ReportImageSelection> images;
    qint64 coverId = 0;
    QString findings;
    QString recommendation;
    QStringList metadataTags;
    bool diagrams = false;
};

void configureReportTemplates(Archive &archive, QWidget *parent);
std::optional<ReportSelection> chooseReport(const Archive &archive, const QList<ReportCandidate> &images,
                                            qint64 current, const Project &project, QWidget *parent);
void previewReport(const ReportData &report, QWidget *parent);
}
