#include "core.h"

#include <QCoreApplication>
#include <QFile>
#include <QSaveFile>
#include <QtEndian>

#include <algorithm>
#include <numeric>
#include <utility>

namespace thermo {
namespace {
QString tr(const char *message) { return QCoreApplication::translate("ThermoCore", message); }

qsizetype pixelCount(QSize size)
{
    if (size.isEmpty() || size.width() > Frame::maxSide || size.height() > Frame::maxSide)
        throw Error(tr("Ungültige Sensorauflösung."));
    return qsizetype(size.width()) * size.height();
}
}

Error::Error(const QString &text) : std::runtime_error(text.toStdString()), message(text) {}

Frame::Frame(QSize size, std::vector<quint16> samples) : size_(size), samples_(std::move(samples))
{
    if (qsizetype(samples_.size()) != pixelCount(size_))
        throw Error(tr("Die Matrixgröße passt nicht zur Sensorauflösung."));
}

std::optional<double> Frame::at(QPoint point) const
{
    if (point.x() < 0 || point.y() < 0 || point.x() >= size_.width() || point.y() >= size_.height())
        return {};
    return celsius(samples_[qsizetype(point.y()) * size_.width() + point.x()]);
}

Statistics Frame::statistics() const
{
    const auto [low, high] = std::minmax_element(samples_.begin(), samples_.end());
    const auto sum = std::accumulate(samples_.begin(), samples_.end(), quint64{0});
    return {celsius(*low), celsius(*high), celsius(double(sum) / samples_.size())};
}

QByteArray Frame::serialize() const
{
    QByteArray data(16 + qsizetype(samples_.size()) * 2, Qt::Uninitialized);
    std::copy_n("TSMX", 4, data.data());
    qToLittleEndian<quint16>(1, data.data() + 4);
    qToLittleEndian<quint16>(1, data.data() + 6);
    qToLittleEndian<quint32>(size_.width(), data.data() + 8);
    qToLittleEndian<quint32>(size_.height(), data.data() + 12);
    for (qsizetype i = 0; i < qsizetype(samples_.size()); ++i)
        qToLittleEndian(samples_[i], data.data() + 16 + i * 2);
    return data;
}

Frame Frame::deserialize(QByteArrayView data)
{
    if (data.size() < 16 || data.first(4) != "TSMX" ||
        qFromLittleEndian<quint16>(data.data() + 4) != 1 ||
        qFromLittleEndian<quint16>(data.data() + 6) != 1)
        throw Error(tr("Unbekanntes Temperaturmatrixformat."));

    const auto width = qFromLittleEndian<quint32>(data.data() + 8);
    const auto height = qFromLittleEndian<quint32>(data.data() + 12);
    if (width > maxSide || height > maxSide)
        throw Error(tr("Ungültige Sensorauflösung."));
    const QSize size{int(width), int(height)};
    const auto count = pixelCount(size);
    if (data.size() != 16 + 2 * count)
        throw Error(tr("Unvollständige Temperaturmatrix."));
    std::vector<quint16> samples(count);
    for (qsizetype i = 0; i < count; ++i)
        samples[i] = qFromLittleEndian<quint16>(data.data() + 16 + i * 2);
    return Frame(size, std::move(samples));
}

QByteArray readBytes(const QString &path, qint64 limit)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw Error(tr("Datei nicht lesbar: %1 (%2)").arg(path, file.errorString()));
    const auto data = file.read(limit + 1);
    if (file.error() != QFileDevice::NoError || data.size() > limit || !file.atEnd())
        throw Error(tr("Datei zu groß oder nicht vollständig lesbar: %1").arg(path));
    return data;
}

void writeBytes(const QString &path, QByteArrayView bytes)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes.data(), bytes.size()) != bytes.size() ||
        !file.commit())
        throw Error(tr("Datei konnte nicht gespeichert werden: %1 (%2)").arg(path, file.errorString()));
}
}
