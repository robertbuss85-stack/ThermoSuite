#include "decoder.h"

#include <QCoreApplication>
#include <QtEndian>

#include <array>
#include <utility>

namespace thermo {
namespace {
QString tr(const char *message) { return QCoreApplication::translate("ThermoDecoders", message); }

struct Jpeg {
    QByteArrayView header;
    QList<QByteArrayView> segments;
    qsizetype bytes = 0;
    QSize size;
};

constexpr QByteArrayView version("\x00\x02\x02\x00", 4);
constexpr QByteArrayView identifier("IJPEG\0", 6);

Jpeg scan(QByteArrayView bytes)
{
    if (bytes.size() < 4 || bytes.first(2) != QByteArrayView("\xff\xd8", 2) ||
        bytes.last(2) != QByteArrayView("\xff\xd9", 2))
        throw Error(tr("Ungültige oder unvollständige JPEG-Datei."));

    Jpeg jpeg;
    qsizetype pos = 2;
    while (pos < bytes.size() - 2) {
        if (uchar(bytes[pos++]) != 0xff)
            break;
        while (pos < bytes.size() && uchar(bytes[pos]) == 0xff)
            ++pos;
        if (pos + 3 > bytes.size())
            break;
        const auto marker = uchar(bytes[pos++]);
        if (marker == 0 || marker == 0xd8 || marker == 0xd9 ||
            (marker >= 0xd0 && marker <= 0xd7))
            break;
        const auto length = qFromBigEndian<quint16>(bytes.data() + pos);
        if (length < 2 || length > bytes.size() - pos)
            break;
        const auto payload = bytes.sliced(pos + 2, length - 2);
        pos += length;
        if (marker == 0xda && payload.size() >= 6 && !jpeg.size.isEmpty())
            return jpeg;
        if ((marker == 0xc0 || marker == 0xc1 || marker == 0xc2) && payload.size() >= 6) {
            if (!jpeg.size.isEmpty())
                break;
            jpeg.size = {qFromBigEndian<quint16>(payload.data() + 3),
                         qFromBigEndian<quint16>(payload.data() + 1)};
        }
        if (marker == 0xe2 && payload.size() >= 10 && payload.sliced(4, 6) == identifier) {
            if (!jpeg.header.empty())
                throw Error(tr("Mehrere IJPEG-Header gefunden."));
            jpeg.header = payload;
        }
        if (marker == 0xe3) {
            jpeg.segments.append(payload);
            jpeg.bytes += payload.size();
        }
    }
    throw Error(tr("Die JPEG-Segmentstruktur ist beschädigt."));
}

template<class T> T field(QByteArrayView header, qsizetype offset)
{
    return qFromLittleEndian<T>(header.data() + offset);
}

Frame readFrame(const Jpeg &jpeg, bool &rotated)
{
    const auto header = jpeg.header;
    if (header.size() != 80 || header.first(4) != version ||
        uchar(header[0x0c]) != 4 || uchar(header[0x0f]) != 0 ||
        field<quint16>(header, 0x38) != 9 || uchar(header[0x3e]) != 16)
        throw Error(tr("Unbekanntes InfiRay-IJPEG- oder Temperaturformat."));

    const int width = field<quint16>(header, 0x3a);
    const int height = field<quint16>(header, 0x3c);
    const auto rotation = uchar(header[0x0e]);
    if (rotation != 3 && rotation != 0)
        throw Error(tr("Diese IJPEG-Bildorientierung wurde noch nicht verifiziert."));
    rotated = rotation == 3;
    if (width == 0 || height == 0 || width > Frame::maxSide || height > Frame::maxSide ||
        (rotated && jpeg.size.width() >= jpeg.size.height()) ||
        (!rotated && jpeg.size.width() < jpeg.size.height()))
        throw Error(tr("Widersprüchliche Bild- oder Sensorabmessungen."));

    const auto infrared = field<quint64>(header, 0x20);
    const auto thermal = field<quint64>(header, 0x30);
    const auto visible = field<quint64>(header, 0x40);
    const auto total = quint64(jpeg.bytes);
    if (thermal != quint64(width) * height * 2 || infrared > total ||
        thermal > total - infrared || visible != total - infrared - thermal)
        throw Error(tr("Die APP3-Daten stimmen nicht mit dem IJPEG-Header überein."));

    QByteArray temperatures;
    temperatures.reserve(qsizetype(thermal));
    qsizetype cursor = 0;
    const auto begin = qsizetype(infrared);
    const auto end = begin + qsizetype(thermal);
    for (const auto segment : jpeg.segments) {
        const auto first = qMax(cursor, begin);
        const auto last = qMin(cursor + segment.size(), end);
        if (first < last)
            temperatures.append(segment.sliced(first - cursor, last - first));
        cursor += segment.size();
    }

    std::vector<quint16> output(qsizetype(width) * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto input = qsizetype(y) * width + x;
            const auto target = rotated ? qsizetype(width - 1 - x) * height + y : input;
            output[target] = field<quint16>(temperatures, input * 2);
        }
    }
    return Frame(rotated ? QSize(height, width) : QSize(width, height), std::move(output));
}
}

QString InfiRayDecoder::name() const { return QStringLiteral("InfiRay IJPEG"); }

bool InfiRayDecoder::recognizes(QByteArrayView jpeg) const
{
    return !scan(jpeg).header.empty();
}

DecodedImage InfiRayDecoder::decode(QByteArrayView bytes) const
{
    const auto jpeg = scan(bytes);
    bool rotated = false;
    auto frame = readFrame(jpeg, rotated);
    return {std::move(frame), jpeg.size,
        {{QStringLiteral("Decoder"), name()},
         {QStringLiteral("DecoderVersion"), QStringLiteral("1.0")},
         {QStringLiteral("IJPEGVersion"), QStringLiteral("0.2.2.0")},
         {QStringLiteral("RotationCCW"), rotated ? 90 : 0},
         {QStringLiteral("APP3Bytes"), int(jpeg.bytes)}}};
}

DecodedImage decodeImage(QByteArrayView jpeg)
{
    const InfiRayDecoder infiray;
    const std::array<const CameraDecoder *, 1> decoders{&infiray};
    for (const auto *decoder : decoders)
        if (decoder->recognizes(jpeg))
            return decoder->decode(jpeg);
    throw Error(tr("Kein unterstützter radiometrischer JPEG-Decoder gefunden."));
}
}
