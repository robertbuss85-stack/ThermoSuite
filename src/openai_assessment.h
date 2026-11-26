#pragma once

#include "assessment.h"

class QWidget;

namespace thermo {
enum class AssessmentMode { Manual, Api, ChatGpt, Disabled };

struct AssessmentModel {
    QString id;
    QString label;
};

AssessmentMode assessmentMode();
QString configuredAssessmentModel(AssessmentMode mode);
QList<AssessmentModel> parseAssessmentModels(const QJsonObject &catalog, AssessmentMode mode);
AssessmentDraft parseAssessmentStream(QByteArrayView eventStream, AssessmentDraft draft);
QString connectedChatGptAccount();

bool hasAssessmentApiKey();
void saveAssessmentApiKey(const QString &key);
void clearAssessmentApiKey();
void connectChatGpt(QWidget *parent, bool newAccount);
bool disconnectChatGpt(QWidget *parent);
QList<AssessmentModel> loadAssessmentModels(AssessmentMode mode, QWidget *parent, const QString &enteredKey = {});
AssessmentDraft requestAssessment(AssessmentMode mode, const QString &model, const QImage &image,
                                  const QString &prompt, AssessmentDraft draft, QWidget *parent);
}
