#pragma once

#include <QByteArray>
#include <QString>

namespace thermo {
QString credentialDirectory();
QByteArray readCredential(const QString &name);
void writeCredential(const QString &name, QByteArrayView value);
void removeCredential(const QString &name);
bool verifyRs256(QByteArrayView modulus, QByteArrayView exponent, QByteArrayView message, QByteArrayView signature);
}
