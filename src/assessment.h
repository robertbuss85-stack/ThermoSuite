#pragma once

#include "measurements.h"
#include "reports.h"
#include <QJsonObject>

namespace thermo {

struct AssessmentDraft {
    QJsonObject context;
    QString findings;
    QString recommendation;
};

QString assessmentPrompt(const AssessmentDraft &draft, const Frame &frame, const ImageEdits &edits,
                         Palette palette, Scale scale);
QByteArray encodeAssessment(const AssessmentDraft &draft);
AssessmentDraft decodeAssessment(QByteArrayView data);

}
