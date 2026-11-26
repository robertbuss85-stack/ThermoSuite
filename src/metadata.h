#pragma once
#include <QJsonObject>
#include <QString>

namespace thermo {
QJsonObject readMetadata(const QString &path);
QString exifToolPath();
}
