#pragma once

#include "measurements.h"
#include <QImage>

class QPainter;

namespace thermo {
enum class Palette { Iron, Gray, Spectrum, BlackHot, RainbowHighContrast, Arctic, Lava, Cool, Warm };
struct Scale { double minimum; double maximum; };

QString paletteName(Palette palette);
QList<Palette> palettes();
Scale automaticScale(const Frame &frame);
QImage renderThermal(const Frame &frame, Palette palette, Scale scale,
                     const std::optional<TemperatureBand> &isotherm = {});
QList<MarkResult> evaluateMarks(const Frame &frame, const ImageEdits &edits);
void paintMarks(QPainter &painter, QRectF picture, QSize grid, const ImageEdits &edits,
                const QList<MarkResult> &results, qreal textSize, int selected = -1);
QImage renderPresentation(const Frame &frame, Palette palette, Scale scale, const ImageEdits &edits);
QRectF referenceCropRect(QSize photo, QSize thermal, qreal zoom = 1, QPointF position = {0.5, 0.5});
QImage cropReferencePhoto(const QImage &photo, QSize thermal, const std::optional<QRectF> &crop);
QImage renderProfile(const MarkResult &result);
QImage renderHistogram(const HistogramData &histogram);
void exportJpeg(const QString &path, const QImage &image);
}
