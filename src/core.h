#pragma once

#include <QByteArray>
#include <QPoint>
#include <QSize>
#include <QString>

#include <optional>
#include <stdexcept>
#include <vector>

namespace thermo {

class Error : public std::runtime_error {
public:
    explicit Error(const QString &message);
    const QString message;
};

struct Statistics {
    double minimum;
    double maximum;
    double mean;
};

class Frame {
public:
    Frame(QSize size, std::vector<quint16> samples);
    QSize size() const { return size_; }
    const std::vector<quint16> &samples() const { return samples_; }
    static double celsius(double raw) { return raw / 64.0 - 273.15; }
    std::optional<double> at(QPoint point) const;
    Statistics statistics() const;
    QByteArray serialize() const;
    static Frame deserialize(QByteArrayView data);
    static constexpr int maxSide = 4096;

private:
    QSize size_;
    std::vector<quint16> samples_;
};

QByteArray readBytes(const QString &path, qint64 limit = 64 * 1024 * 1024);
void writeBytes(const QString &path, QByteArrayView bytes);

}
