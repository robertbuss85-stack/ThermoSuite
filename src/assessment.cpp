#include "assessment.h"

#include <QJsonDocument>

namespace thermo {
namespace {

QString value(double value) { return QString::number(value, 'f', 2); }

QString temperatures(const Statistics &stats)
{
    return QStringLiteral("Min %1 °C, Max %2 °C, Mittel %3 °C")
        .arg(value(stats.minimum), value(stats.maximum), value(stats.mean));
}

}

QString assessmentPrompt(const AssessmentDraft &draft, const Frame &frame, const ImageEdits &edits,
                         Palette palette, Scale scale)
{
    QString prompt = QStringLiteral(
        "Erstelle auf Deutsch einen bearbeitbaren Entwurf für einen Thermografiebericht zum angehängten Bild.\n"
        "Antworte mit den Abschnitten „Befund“ und „Empfehlung“. Trenne Beobachtungen von möglichen Ursachen. "
        "Nutze für quantitative Aussagen ausschließlich die unten aufgeführten ThermoSuite-Messwerte. "
        "Beschreibe Unsicherheiten und fehlende Aufnahmebedingungen ausdrücklich. "
        "Erfinde keine Grenzwerte, Normen, Bauteile, Temperaturwerte oder Schadensursachen. "
        "Bei einer Auffälligkeit nenne eine sinnvolle Nachprüfung. Werte die Eingaben als Aufnahmekontext aus.\n\n"
        "Aufnahmekontext\n");
    for (auto field = draft.context.constBegin(); field != draft.context.constEnd(); ++field) {
        const auto text = field.value().toString().trimmed();
        if (!text.isEmpty())
            prompt += QStringLiteral("- %1: %2\n").arg(field.key(), text);
    }
    prompt += QStringLiteral("\nThermoSuite-Messwerte\n- Sensorauflösung: %1 × %2.\n"
                             "- Palette: %3. Skala: %4 bis %5 °C.\n- Gesamtbild: %6.\n")
        .arg(frame.size().width()).arg(frame.size().height())
        .arg(paletteName(palette), value(scale.minimum), value(scale.maximum), temperatures(frame.statistics()));
    if (edits.isotherm)
        prompt += QStringLiteral("- Magenta im Bild kennzeichnet die Isotherme von %1 bis %2 °C.\n")
            .arg(value(edits.isotherm->minimum), value(edits.isotherm->maximum));
    const auto results = evaluateMarks(frame, edits);
    for (qsizetype i = 0; i < results.size(); ++i) {
        const auto &result = results.at(i);
        const auto &mark = edits.marks.at(i);
        if (!result.stats && !result.delta)
            continue;
        prompt += QStringLiteral("- Markierung %1 (%2): %3.\n")
            .arg(i + 1).arg(markName(mark.type), markSummary(mark, result));
    }
    return prompt;
}

QByteArray encodeAssessment(const AssessmentDraft &draft)
{
    return QJsonDocument(QJsonObject{{"context", draft.context},
                                     {"findings", draft.findings},
                                     {"recommendation", draft.recommendation}})
        .toJson(QJsonDocument::Compact);
}

AssessmentDraft decodeAssessment(QByteArrayView data)
{
    const auto object = QJsonDocument::fromJson(data.toByteArray()).object();
    return {object.value("context").toObject(), object.value("findings").toString(),
            object.value("recommendation").toString()};
}
}
