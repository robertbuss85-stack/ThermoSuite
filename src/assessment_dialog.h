#pragma once

#include "archive.h"
#include "assessment.h"

class QWidget;

namespace thermo {
void configureAssessment(QWidget *parent);
void showAssessment(Archive &archive, const ArchivedImage &image, const ImageEdits &edits,
                         Palette palette, Scale scale, const QString &object, QWidget *parent);
}
