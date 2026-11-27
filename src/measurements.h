#pragma once

#include "core.h"

#include <QList>
#include <QPair>
#include <QRectF>

namespace thermo {

enum class MarkType {
    Spot, Hot, Cold, Line, Rectangle, Ellipse, Polygon, Polyline, Delta, Arrow, Freehand, Note,
    HotArea, ColdArea
};

struct Mark {
    MarkType type;
    QList<QPoint> vertices;
    QString text;
    std::optional<QPoint> label;
    bool operator==(const Mark &) const = default;
};

struct TemperatureBand {
    double minimum;
    double maximum;
    bool operator==(const TemperatureBand &) const = default;
};

struct ImageEdits {
    QList<Mark> marks;
    std::optional<TemperatureBand> isotherm;
    std::optional<QRectF> referenceCrop = {};
    bool operator==(const ImageEdits &) const = default;
};

struct MarkResult {
    std::optional<Statistics> stats;
    QPoint minimumPoint;
    QPoint maximumPoint;
    std::optional<double> delta;
    QList<QPair<double, double>> profile;
    qsizetype samples = 0;
};

bool isArea(MarkType type);
bool isProfile(MarkType type);
bool validMark(const Mark &mark, const Frame &frame);
QString markName(MarkType type);
QString markSummary(const Mark &mark, const MarkResult &result);
MarkResult evaluate(const Frame &frame, const Mark &mark);
struct HistogramData {
    int minimum = 0;
    int upperExclusive = 0;
    QList<int> counts;
};

HistogramData histogram(const Frame &frame, int bins, const Mark *area = nullptr);
QByteArray encodeEdits(const ImageEdits &edits);
ImageEdits decodeEdits(QByteArrayView data, const Frame &frame);

}
