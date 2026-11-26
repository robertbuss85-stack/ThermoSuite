#pragma once

#include "core.h"
#include <QJsonObject>

namespace thermo {

struct DecodedImage {
    Frame frame;
    QSize jpegSize;
    QJsonObject metadata;
};

class CameraDecoder {
public:
    virtual ~CameraDecoder() = default;
    virtual QString name() const = 0;
    virtual bool recognizes(QByteArrayView jpeg) const = 0;
    virtual DecodedImage decode(QByteArrayView jpeg) const = 0;
};

class InfiRayDecoder final : public CameraDecoder {
public:
    QString name() const override;
    bool recognizes(QByteArrayView jpeg) const override;
    DecodedImage decode(QByteArrayView jpeg) const override;
};

DecodedImage decodeImage(QByteArrayView jpeg);

}
