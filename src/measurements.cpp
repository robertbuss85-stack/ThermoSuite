#include "measurements.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPolygonF>
#include <QRect>
#include <QSet>

#include <algorithm>

#include <cmath>

namespace thermo {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoMeasurements", text); }

QString temp(double value)
{
    return tr("%1 °C").arg(QLocale().toString(value, 'f', 2));
}

QString difference(double value)
{
    return tr("%1 K").arg(QLocale().toString(value, 'f', 2));
}

QList<QPoint> linePixels(QPoint a, QPoint b)
{
    QList<QPoint> pixels;
    const int dx = qAbs(b.x() - a.x());
    const int dy = -qAbs(b.y() - a.y());
    const int sx = a.x() < b.x() ? 1 : -1;
    const int sy = a.y() < b.y() ? 1 : -1;
    int error = dx + dy;
    while (true) {
        pixels.append(a);
        if (a == b)
            return pixels;
        const int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            a.rx() += sx;
        }
        if (twice <= dx) {
            error += dx;
            a.ry() += sy;
        }
    }
}


template<typename Visit>
void visitAreaPixels(const Frame &frame, const Mark &mark, const Visit &visit)
{
    const auto type = mark.type;
    const auto &vertices = mark.vertices;
    QRect bounds(QPoint(), frame.size());
    QPolygonF polygon;
    if (type == MarkType::Polygon) {
        for (const auto point : vertices)
            polygon.append(QPointF(point) + QPointF(0.5, 0.5));
        bounds = polygon.boundingRect().toAlignedRect().intersected(bounds);
    } else if (!vertices.isEmpty()) {
        bounds = QRect(vertices.first(), vertices.last()).normalized();
    }

    QSet<QPoint> border;
    if (type == MarkType::Polygon) {
        for (qsizetype i = 0; i < vertices.size(); ++i)
            for (const auto point : linePixels(vertices[i], vertices[(i + 1) % vertices.size()]))
                border.insert(point);
    }
    const auto ellipse = QRectF(bounds);
    for (int y = bounds.top(); y <= bounds.bottom(); ++y) {
        for (int x = bounds.left(); x <= bounds.right(); ++x) {
            const QPoint p(x, y);
            const QPointF center(x + 0.5, y + 0.5);
            if (type == MarkType::Polygon && !border.contains(p) &&
                !polygon.containsPoint(center, Qt::OddEvenFill))
                continue;
            if (type == MarkType::Ellipse) {
                const auto offset = center - ellipse.center();
                if (std::hypot(offset.x() * 2 / ellipse.width(), offset.y() * 2 / ellipse.height()) > 1)
                    continue;
            }
            visit(p);
        }
    }
}

QJsonArray encodePoint(QPoint point) { return {point.x(), point.y()}; }

std::optional<QPoint> readPoint(const QJsonValue &value)
{
    const auto coords = value.toArray();
    if (coords.size() != 2 || !coords[0].isDouble() || !coords[1].isDouble())
        return {};
    const int x = coords[0].toInt(-1), y = coords[1].toInt(-1);
    if (x < 0 || y < 0)
        return {};
    return QPoint(x, y);
}
}

bool isArea(MarkType type)
{
    return type == MarkType::Rectangle || type == MarkType::Ellipse || type == MarkType::Polygon ||
           type == MarkType::HotArea || type == MarkType::ColdArea;
}

bool isProfile(MarkType type) { return type == MarkType::Line || type == MarkType::Polyline; }

bool validMark(const Mark &mark, const Frame &frame)
{
    const auto count = mark.vertices.size();
    if (int(mark.type) < int(MarkType::Spot) || int(mark.type) > int(MarkType::ColdArea) ||
        count > (mark.type == MarkType::Freehand ? 4096 : 256) || mark.text.size() > 2000 || (mark.label && !frame.at(*mark.label)))
        return false;
    const auto type = mark.type;
    if (type == MarkType::Polygon) {
        if (count < 3)
            return false;
    } else if (type == MarkType::Polyline || type == MarkType::Freehand) {
        if (count < 2)
            return false;
    } else {
        const int expected = type == MarkType::Hot || type == MarkType::Cold ? 0 :
            type == MarkType::Spot || type == MarkType::Note ? 1 : 2;
        if (count != expected || (count == 2 && mark.vertices.first() == mark.vertices.last()))
            return false;
    }
    for (const auto point : mark.vertices)
        if (!frame.at(point))
            return false;
    return type != MarkType::Note || !mark.text.trimmed().isEmpty();
}

QString markName(MarkType type)
{
    switch (type) {
    case MarkType::Spot: return tr("Temperaturpunkt");
    case MarkType::Hot: return tr("Maximum im Bild");
    case MarkType::Cold: return tr("Minimum im Bild");
    case MarkType::Line: return tr("Linienprofil");
    case MarkType::Rectangle: return tr("Rechteck");
    case MarkType::Ellipse: return tr("Ellipse");
    case MarkType::Polygon: return tr("Polygon");
    case MarkType::Polyline: return tr("Mehrsegmentprofil");
    case MarkType::Delta: return tr("Temperaturdifferenz A − B");
    case MarkType::Arrow: return tr("Pfeil");
    case MarkType::Freehand: return tr("Freihand");
    case MarkType::Note: return tr("Textnotiz");
    case MarkType::HotArea: return tr("Maximum im Bereich");
    case MarkType::ColdArea: return tr("Minimum im Bereich");
    }
    return {};
}

QString markSummary(const Mark &mark, const MarkResult &result)
{
    if (result.delta)
        return tr("A − B: %1").arg(difference(*result.delta));
    if (!result.stats)
        return mark.text;
    const auto &stats = *result.stats;
    switch (mark.type) {
    case MarkType::Spot: return temp(stats.mean);
    case MarkType::Hot:
    case MarkType::HotArea: return temp(stats.maximum);
    case MarkType::Cold:
    case MarkType::ColdArea: return temp(stats.minimum);
    default:
        return tr("Min %1 · Max %2 · Mittel %3").arg(
            temp(stats.minimum), temp(stats.maximum), temp(stats.mean));
    }
}

MarkResult evaluate(const Frame &frame, const Mark &mark)
{
    MarkResult result;
    if (!validMark(mark, frame))
        return result;
    const auto type = mark.type;
    const auto &vertices = mark.vertices;
    if (type == MarkType::Delta) {
        result.delta = frame.at(vertices.first()).value() - frame.at(vertices.last()).value();
        return result;
    }
    if (type == MarkType::Note || type == MarkType::Arrow || type == MarkType::Freehand)
        return result;

    quint16 low = 65535, high = 0;
    quint64 sum = 0;
    const auto sample = [&](QPoint p) {
        const auto raw = frame.samples()[qsizetype(p.y()) * frame.size().width() + p.x()];
        if (!result.samples || raw < low) {
            low = raw;
            result.minimumPoint = p;
        }
        if (!result.samples || raw > high) {
            high = raw;
            result.maximumPoint = p;
        }
        sum += raw;
        ++result.samples;
        return Frame::celsius(raw);
    };

    if (type == MarkType::Spot) {
        sample(vertices.first());
    } else if (isProfile(type)) {
        const auto append = [&](QPoint current, QPoint previous, double &distance) {
            distance += std::hypot(double(current.x() - previous.x()), double(current.y() - previous.y()));
            result.profile.append({distance, sample(current)});
        };
        double distance = 0;
        result.profile.append({0.0, sample(vertices.first())});
        for (qsizetype i = 1; i < vertices.size(); ++i) {
            const auto pixels = linePixels(vertices[i - 1], vertices[i]);
            for (qsizetype j = 1; j < pixels.size(); ++j)
                append(pixels[j], pixels[j - 1], distance);
        }
    } else {
        visitAreaPixels(frame, mark, sample);
    }
    if (result.samples)
        result.stats = Statistics{Frame::celsius(low), Frame::celsius(high),
                                  Frame::celsius(double(sum) / result.samples)};
    return result;
}

HistogramData histogram(const Frame &frame, int bins, const Mark *area)
{
    if (bins < 1 || bins > 256)
        return {};
    if (area && (!isArea(area->type) || !validMark(*area, frame)))
        return {};
    const auto visit = [&](const auto &getRaw) {
        if (!area) {
            for (const auto raw : frame.samples())
                getRaw(raw);
            return;
        }
        visitAreaPixels(frame, *area, [&](QPoint p) {
            getRaw(frame.samples()[qsizetype(p.y()) * frame.size().width() + p.x()]);
        });
    };
    int minimum = 65536, maximum = -1;
    visit([&](int raw) {
        minimum = qMin(minimum, raw);
        maximum = qMax(maximum, raw);
    });
    if (minimum > maximum)
        return {};
    const int span = maximum - minimum + 1;
    HistogramData result{minimum, maximum + 1, QList<int>(bins, 0)};
    visit([&](int raw) { ++result.counts[(raw - minimum) * bins / span]; });
    return result;
}

QByteArray encodeEdits(const ImageEdits &edits)
{
    QJsonArray marks;
    for (const auto &mark : edits.marks) {
        QJsonArray points;
        for (const auto point : mark.vertices)
            points.append(encodePoint(point));
        QJsonObject item{{"type", int(mark.type)}, {"points", points}, {"text", mark.text}};
        if (mark.label)
            item.insert("label", encodePoint(*mark.label));
        marks.append(item);
    }
    QJsonObject object{{"version", 1}, {"marks", marks}};
    if (edits.isotherm)
        object.insert("isotherm", QJsonArray{edits.isotherm->minimum, edits.isotherm->maximum});
    if (edits.referenceCrop) {
        const auto &crop = *edits.referenceCrop;
        object.insert("referenceCrop", QJsonArray{crop.x(), crop.y(), crop.width(), crop.height()});
    }
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

ImageEdits decodeEdits(QByteArrayView data, const Frame &frame)
{
    const auto object = QJsonDocument::fromJson(data.toByteArray()).object();
    const auto failure = tr("Bildmarkierungen haben ein ungültiges Format.");
    if (object.value("version").toInt() != 1 || !object.value("marks").isArray())
        throw Error(failure);
    ImageEdits result;
    const auto items = object.value("marks").toArray();
    if (items.size() > 2048)
        throw Error(failure);
    for (const auto &value : items) {
        const auto item = value.toObject();
        Mark mark{static_cast<MarkType>(item.value("type").toInt(-1)), {}, item.value("text").toString(), {}};
        const auto points = item.value("points").toArray();
        for (const auto &serialized : points) {
            const auto point = readPoint(serialized);
            if (!point)
                throw Error(failure);
            mark.vertices.append(*point);
        }
        if (item.contains("label")) {
            mark.label = readPoint(item.value("label"));
            if (!mark.label)
                throw Error(failure);
        }
        if (!item.value("points").isArray() || !validMark(mark, frame))
            throw Error(failure);
        result.marks.append(mark);
    }
    if (object.contains("isotherm")) {
        const auto range = object.value("isotherm").toArray();
        if (range.size() != 2 || !range[0].isDouble() || !range[1].isDouble() ||
            range[0].toDouble() > range[1].toDouble())
            throw Error(failure);
        result.isotherm = TemperatureBand{range[0].toDouble(), range[1].toDouble()};
    }
    if (object.contains("referenceCrop")) {
        const auto value = object.value("referenceCrop").toArray();
        if (value.size() != 4 || !value[0].isDouble() || !value[1].isDouble() ||
            !value[2].isDouble() || !value[3].isDouble())
            throw Error(failure);
        const QRectF crop(value[0].toDouble(), value[1].toDouble(), value[2].toDouble(), value[3].toDouble());
        if (crop.isEmpty() || !QRectF(0, 0, 1, 1).contains(crop))
            throw Error(failure);
        result.referenceCrop = crop;
    }
    return result;
}
}
