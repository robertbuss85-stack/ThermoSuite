#include "rendering.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>

namespace thermo {
QRectF referenceCropRect(QSize photo, QSize thermal, qreal zoom, QPointF position)
{
    if (photo.isEmpty() || thermal.isEmpty())
        return {};
    const auto fitted = QSizeF(thermal).scaled(QSizeF(photo), Qt::KeepAspectRatio) / zoom;
    const QSizeF size(fitted.width() / photo.width(), fitted.height() / photo.height());
    return {QPointF((1 - size.width()) * position.x(), (1 - size.height()) * position.y()), size};
}

QImage cropReferencePhoto(const QImage &photo, QSize thermal, const std::optional<QRectF> &crop)
{
    if (photo.isNull() || thermal.isEmpty())
        return {};
    const auto rect = crop.value_or(referenceCropRect(photo.size(), thermal));
    const QRectF pixels(rect.x() * photo.width(), rect.y() * photo.height(),
                        rect.width() * photo.width(), rect.height() * photo.height());
    const auto size = QSizeF(thermal).scaled(pixels.size(), Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1));
    QImage output(size, QImage::Format_RGB32);
    output.fill(Qt::black);
    QPainter painter(&output);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(QPointF(), QSizeF(size)), photo, pixels);
    return output;
}

namespace {
QString tr(const char *text) { return QCoreApplication::translate("ThermoRendering", text); }

QString temperature(double value)
{
    return tr("%1 °C").arg(QLocale().toString(value, 'f', 2));
}

QRgb color(double t, Palette palette)
{
    // Original color ramps based on the characteristics of common thermal palette families.
    static constexpr std::array ramps{
        std::array{0x100d24, 0x46146d, 0xae315d, 0xe8733c, 0xf9bb5e, 0xfff6cc},
        std::array{0x000000, 0x333333, 0x666666, 0x999999, 0xcccccc, 0xffffff},
        std::array{0x162258, 0x125fc3, 0x08b3bc, 0x74cf54, 0xffd93d, 0xf23b2e},
        std::array{0xffffff, 0xcccccc, 0x999999, 0x666666, 0x333333, 0x000000},
        std::array{0x000027, 0x6320df, 0x00a7ff, 0x00ed55, 0xfff900, 0xd50024},
        std::array{0x0a1b45, 0x264d79, 0x608aa6, 0xb4c4c5, 0xf0c46e, 0xfff6d4},
        std::array{0x080914, 0x22172d, 0x751527, 0xc93617, 0xff812c, 0xffe9a0},
        std::array{0x131331, 0x493068, 0x4768a8, 0x44a8bf, 0x7ddfc9, 0xeefff1},
        std::array{0x1b100d, 0x542318, 0x9b482d, 0xcb7744, 0xf0b777, 0xfff5cf},
    };
    const auto &stops = ramps.at(size_t(palette));
    const double position = std::clamp(t, 0.0, 1.0) * (stops.size() - 1);
    const int index = qMin(int(position), int(stops.size()) - 2);
    const auto channel = [&](int shift) {
        return qRound(std::lerp(double((stops[index] >> shift) & 255),
                                double((stops[index + 1] >> shift) & 255), position - index));
    };
    return qRgb(channel(16), channel(8), channel(0));
}

void applyFont(QPainter &painter, qreal size)
{
    auto font = painter.font();
    font.setPixelSize(qMax(1, qRound(size)));
    painter.setFont(font);
}

void drawLabel(QPainter &painter, QRectF bounds, QPointF anchor, const QString &title, qreal size,
               const QString &detail = {})
{
    const qreal pad = size * 0.3;
    const auto maxWidth = qMax(1, int(std::floor(qMin(bounds.width() * 0.75, bounds.width() - 2 * pad))));
    const auto metrics = painter.fontMetrics();
    const auto heading = metrics.elidedText(title.simplified(), Qt::ElideRight, maxWidth);
    const auto value = metrics.elidedText(detail.simplified(), Qt::ElideRight, maxWidth);
    if (heading.isEmpty())
        return;
    const qreal spacing = value.isEmpty() ? 0 : size * 0.12;
    const qreal lineHeight = metrics.height();
    const qreal textHeight = value.isEmpty() ? lineHeight : 2 * lineHeight + spacing;
    const qreal textWidth = qMax(metrics.horizontalAdvance(heading), metrics.horizontalAdvance(value));
    const QSizeF dimensions(textWidth + 2 * pad, textHeight + 2 * pad);
    const qreal x = anchor.x() + dimensions.width() > bounds.right() ?
        anchor.x() - dimensions.width() - size : anchor.x();
    const QPointF position(qBound(bounds.left(), x, qMax(bounds.left(), bounds.right() - dimensions.width())),
                           qBound(bounds.top(), anchor.y(), qMax(bounds.top(), bounds.bottom() - dimensions.height())));
    const QRectF rectangle(position, dimensions);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(14, 22, 33, 235));
    painter.drawRoundedRect(rectangle, pad, pad);
    const QRectF firstLine(position + QPointF(pad, pad), QSizeF(textWidth, lineHeight));
    painter.setPen(value.isEmpty() ? QColor(Qt::white) : QColor("#c7d5e3"));
    painter.drawText(firstLine, Qt::AlignLeft | Qt::AlignVCenter, heading);
    if (!value.isEmpty()) {
        painter.setPen(Qt::white);
        painter.drawText(firstLine.translated(0, lineHeight + spacing), Qt::AlignLeft | Qt::AlignVCenter, value);
    }
}

QImage chart(const QList<QPair<double, double>> &values, bool bars, QString xLabel, QString yLabel)
{
    if (values.isEmpty())
        return {};
    QImage image(720, 320, QImage::Format_RGB32);
    image.fill(QColor("#f7fafc"));
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    applyFont(painter, 15);
    const QRectF plot(85, 26, 605, 240);
    double low = bars ? 0 : values.first().second;
    double high = low;
    for (const auto &[x, y] : values) {
        Q_UNUSED(x);
        low = qMin(low, y);
        high = qMax(high, y);
    }
    if (low == high)
        high = low + 1;
    const double start = values.first().first;
    const double end = qMax(start + 0.0001, values.last().first);
    const auto position = [&](double x, double y) {
        return QPointF(plot.left() + (x - start) / (end - start) * plot.width(),
                       plot.bottom() - (y - low) / (high - low) * plot.height());
    };
    for (int i = 0; i <= 4; ++i) {
        const auto value = low + (high - low) * i / 4;
        const auto y = position(start, value).y();
        painter.setPen(QColor("#d4e0ea"));
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter.setPen(QColor("#254054"));
        painter.drawText(QRectF(1, y - 12, 76, 24), Qt::AlignVCenter | Qt::AlignRight,
                         QLocale().toString(value, 'f', bars ? 0 : 1));
    }
    painter.setPen(QColor("#254054"));
    painter.drawText(plot.left(), 20, yLabel);
    painter.drawText(QRectF(plot.left(), 271, plot.width(), 23), Qt::AlignCenter, xLabel);
    painter.drawText(QRectF(plot.left(), 270, 120, 23), Qt::AlignLeft,
                     QLocale().toString(start, 'f', 1));
    painter.drawText(QRectF(plot.right() - 120, 270, 120, 23), Qt::AlignRight,
                     QLocale().toString(end, 'f', 1));
    if (bars) {
        const auto width = plot.width() / values.size();
        for (qsizetype i = 0; i < values.size(); ++i) {
            const auto y = position(start, values[i].second).y();
            painter.fillRect(QRectF(plot.left() + i * width, y, qMax(1.0, width - 1), plot.bottom() - y),
                             QColor("#126e88"));
        }
    } else {
        QPainterPath path(position(values.first().first, values.first().second));
        for (const auto &[x, y] : values)
            path.lineTo(position(x, y));
        painter.setPen(QPen(QColor("#126e88"), 2.5));
        painter.drawPath(path);
    }
    painter.end();
    return image;
}
}

QString paletteName(Palette palette)
{
    switch (palette) {
    case Palette::Iron: return tr("Eisen / Ironbow");
    case Palette::Gray: return tr("Weiß heiß");
    case Palette::Spectrum: return tr("Regenbogen");
    case Palette::BlackHot: return tr("Schwarz heiß");
    case Palette::RainbowHighContrast: return tr("Regenbogen HC");
    case Palette::Arctic: return tr("Arktis");
    case Palette::Lava: return tr("Lava");
    case Palette::Cool: return tr("Kühl");
    case Palette::Warm: return tr("Warm");
    }
    return {};
}

QList<Palette> palettes()
{
    return {Palette::Iron, Palette::Gray, Palette::BlackHot, Palette::Spectrum,
            Palette::RainbowHighContrast, Palette::Arctic, Palette::Lava, Palette::Cool, Palette::Warm};
}

Scale automaticScale(const Frame &frame)
{
    const auto stats = frame.statistics();
    if (stats.minimum == stats.maximum)
        return {stats.minimum - 0.5, stats.maximum + 0.5};
    return {stats.minimum, stats.maximum};
}

QImage renderThermal(const Frame &frame, Palette palette, Scale scale,
                     const std::optional<TemperatureBand> &isotherm)
{
    if (!std::isfinite(scale.minimum) || !std::isfinite(scale.maximum) || scale.minimum >= scale.maximum)
        throw Error(tr("Die obere Temperaturgrenze muss größer sein als die untere."));
    std::vector<QRgb> lookup(65536);
    for (int i = 0; i < int(lookup.size()); ++i) {
        const auto value = Frame::celsius(i);
        const bool highlighted = isotherm && value >= isotherm->minimum && value <= isotherm->maximum;
        lookup[i] = highlighted ? qRgb(247, 20, 181) :
            color((value - scale.minimum) / (scale.maximum - scale.minimum), palette);
    }

    QImage image(frame.size(), QImage::Format_RGB32);
    if (image.isNull())
        throw Error(tr("Das Wärmebild konnte nicht gerendert werden."));
    for (int y = 0; y < image.height(); ++y) {
        auto *pixels = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
            pixels[x] = lookup[frame.samples()[qsizetype(y) * image.width() + x]];
    }
    return image;
}

QList<MarkResult> evaluateMarks(const Frame &frame, const ImageEdits &edits)
{
    QList<MarkResult> results;
    results.reserve(edits.marks.size());
    for (const auto &mark : edits.marks)
        results.append(evaluate(frame, mark));
    return results;
}

void paintMarks(QPainter &painter, QRectF picture, QSize grid, const ImageEdits &edits,
                const QList<MarkResult> &results, qreal textSize, int selected)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setClipRect(picture);
    applyFont(painter, textSize);
    const auto map = [&](QPointF p) {
        return picture.topLeft() + QPointF((p.x() + 0.5) * picture.width() / grid.width(),
                                           (p.y() + 0.5) * picture.height() / grid.height());
    };
    const auto dot = [&](QPointF p, QColor outline) {
        painter.setPen(QPen(outline, textSize * 0.11));
        painter.setBrush(QColor(15, 24, 35, 160));
        painter.drawEllipse(p, textSize * 0.28, textSize * 0.28);
    };

    for (qsizetype i = 0; i < edits.marks.size() && i < results.size(); ++i) {
        const auto &mark = edits.marks[i];
        const auto &result = results[i];
        const QColor accent = i == selected ? QColor("#57e3fd") : QColor("#ffffff");
        painter.setPen(QPen(accent, textSize * 0.10));
        painter.setBrush(Qt::NoBrush);
        QPolygonF geometry;
        for (const auto point : mark.vertices)
            geometry.append(map(point));
        const auto type = mark.type;
        QPointF anchor = geometry.isEmpty() ? picture.center() : geometry.first();
        const auto red = QColor("#ff625e");
        const auto blue = QColor("#68c9ff");
        if (isArea(type)) {
            if (type == MarkType::Polygon)
                painter.drawPolygon(geometry);
            else if (type == MarkType::Ellipse)
                painter.drawEllipse(QRectF(geometry.first(), geometry.last()).normalized());
            else
                painter.drawRect(QRectF(geometry.first(), geometry.last()).normalized());
            if (result.stats && type != MarkType::ColdArea)
                dot(map(result.maximumPoint), red);
            if (result.stats && type != MarkType::HotArea)
                dot(map(result.minimumPoint), blue);
        } else if (type == MarkType::Hot || type == MarkType::Cold) {
            anchor = map(type == MarkType::Hot ? result.maximumPoint : result.minimumPoint);
            dot(anchor, type == MarkType::Hot ? red : blue);
        } else if (type == MarkType::Spot || type == MarkType::Note) {
            dot(anchor, accent);
        } else {
            painter.drawPolyline(geometry);
            if (type == MarkType::Delta) {
                dot(geometry.first(), red);
                dot(geometry.last(), blue);
                drawLabel(painter, picture, geometry.last() + QPointF(2, 2), QStringLiteral("B"), textSize);
            } else if (type == MarkType::Arrow) {
                const auto tip = geometry.last();
                const double angle = std::atan2(tip.y() - anchor.y(), tip.x() - anchor.x());
                const auto wing = [&](double turn) {
                    return tip - QPointF(std::cos(angle + turn), std::sin(angle + turn)) * textSize;
                };
                painter.setBrush(accent);
                painter.drawPolygon(QPolygonF(QList<QPointF>{tip, wing(0.48), wing(-0.48)}));
            }
        }
        if (mark.label) {
            const auto target = map(*mark.label);
            painter.setPen(QPen(accent, textSize * 0.06, Qt::DashLine));
            painter.drawLine(anchor, target);
            anchor = target;
        }
        drawLabel(painter, picture, anchor + QPointF(textSize * 0.4, -textSize * 1.2),
                  tr("Nr. %1").arg(i + 1), textSize, markSummary(mark, result));
    }
    painter.restore();
}

QImage renderPresentation(const Frame &frame, Palette palette, Scale scale, const ImageEdits &edits)
{
    const auto thermal = renderThermal(frame, palette, scale, edits.isotherm);
    const auto size = thermal.size().scaled(QSize(960, 960), Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
    constexpr int margin = 24;
    const QRect picture(QPoint(margin, margin), size);
    const int legend = edits.isotherm ? 240 : 160;
    QImage image(size.width() + margin * 2 + legend, qMax(size.height(), 150) + 2 * margin, QImage::Format_RGB32);
    image.fill(QColor("#17232b"));
    QPainter painter(&image);
    painter.drawImage(picture, thermal);
    paintMarks(painter, picture, frame.size(), edits, evaluateMarks(frame, edits), 18);
    applyFont(painter, 18);
    const int barX = picture.right() + margin;
    for (int i = 0; i < picture.height(); ++i) {
        painter.setPen(QColor::fromRgb(color(1.0 - double(i) / qMax(1, picture.height() - 1), palette)));
        painter.drawLine(barX, margin + i, barX + 18, margin + i);
    }
    painter.setPen(Qt::white);
    painter.drawText(barX + 28, margin + 17, temperature(scale.maximum));
    painter.drawText(barX + 28, qMax(margin + 36, picture.bottom()), temperature(scale.minimum));
    if (edits.isotherm) {
        painter.fillRect(QRect(barX + 29, 75, 15, 15), QColor("#f714b5"));
        painter.drawText(barX + 52, 89, tr("Isotherme"));
        painter.drawText(barX + 28, 116, temperature(edits.isotherm->minimum));
        painter.drawText(barX + 28, 143, tr("bis %1").arg(temperature(edits.isotherm->maximum)));
    }
    painter.end();
    return image;
}

QImage renderProfile(const MarkResult &result)
{
    return chart(result.profile, false, tr("Abstand entlang der Linie in Sensorpixeln"), tr("Temperatur (°C)"));
}

QImage renderHistogram(const HistogramData &histogram)
{
    if (histogram.counts.isEmpty())
        return {};
    const double minimum = Frame::celsius(histogram.minimum);
    const double upper = Frame::celsius(histogram.upperExclusive);
    QList<QPair<double, double>> values;
    for (qsizetype i = 0; i < histogram.counts.size(); ++i)
        values.append({std::lerp(minimum, upper, double(i) / qMax(qsizetype(1), histogram.counts.size() - 1)),
                       histogram.counts[i]});
    return chart(values, true, tr("Temperatur (°C)"), tr("Sensorpixel"));
}

void exportJpeg(const QString &path, const QImage &image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "JPEG", 94))
        throw Error(tr("Das Präsentationsbild konnte nicht als JPEG kodiert werden."));
    writeBytes(path, bytes);
}
}
