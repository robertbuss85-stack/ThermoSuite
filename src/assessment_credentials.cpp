#include "assessment_credentials.h"
#include "core.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <cstring>
#else
#include <openssl/evp.h>
#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/param_build.h>
#include <memory>
#endif

namespace thermo {
namespace {
QString tr(const char *message) { return QCoreApplication::translate("ThermoCredentials", message); }
QString path(const QString &name) { return QDir(credentialDirectory()).filePath(name); }

#ifdef Q_OS_WIN
QByteArray protect(QByteArrayView value, bool decrypt)
{
    DATA_BLOB input{DWORD(value.size()), reinterpret_cast<BYTE *>(const_cast<char *>(value.data()))}, output{};
    const BOOL success = decrypt ? CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                                                      CRYPTPROTECT_UI_FORBIDDEN, &output)
                                 : CryptProtectData(&input, L"ThermoSuite", nullptr, nullptr, nullptr,
                                                    CRYPTPROTECT_UI_FORBIDDEN, &output);
    if (!success)
        throw Error(tr("Die Zugangsdaten konnten nicht im Windows-Benutzerkonto geschützt gelesen oder gespeichert werden."));
    const QByteArray bytes(reinterpret_cast<const char *>(output.pbData), qsizetype(output.cbData));
    SecureZeroMemory(output.pbData, output.cbData);
    LocalFree(output.pbData);
    return bytes;
}
#endif
}

QString credentialDirectory()
{
    const auto base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (base.isEmpty())
        throw Error(tr("Kein lokales Benutzerverzeichnis für Zugangsdaten verfügbar."));
    return QDir(base).filePath(QStringLiteral("private"));
}

QByteArray readCredential(const QString &name)
{
    const auto fileName = path(name);
    const QFileInfo info(fileName);
    if (!info.exists() && !info.isSymLink())
        return {};
    if (info.isSymLink())
        throw Error(tr("Der Pfad zu den Zugangsdaten verweist auf eine andere Datei."));
#ifndef Q_OS_WIN
    const auto exposed = QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup |
        QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
    if (info.permissions() & exposed)
        throw Error(tr("Die Zugriffsrechte der lokalen Zugangsdaten sind zu weit gefasst."));
#endif
    const auto bytes = readBytes(fileName, 256 * 1024);
#ifdef Q_OS_WIN
    return protect(bytes, true);
#else
    return bytes;
#endif
}

void writeCredential(const QString &name, QByteArrayView value)
{
    const auto dir = credentialDirectory();
    const auto fileName = path(name);
    if (QFileInfo(dir).isSymLink() || QFileInfo(fileName).isSymLink() || !QDir().mkpath(dir))
        throw Error(tr("Das Verzeichnis für Zugangsdaten konnte nicht geschützt angelegt werden."));
#ifdef Q_OS_WIN
    writeBytes(fileName, protect(value, false));
#else
    if (!QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        throw Error(tr("Das private Verzeichnis konnte nicht geschützt werden."));
    QSaveFile file(fileName);
    if (!file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) ||
        file.write(value.data(), value.size()) != value.size() || !file.commit())
        throw Error(tr("Die Zugangsdaten konnten nicht geschützt gespeichert werden."));
#endif
}

void removeCredential(const QString &name)
{
    const auto fileName = path(name);
    if (QFileInfo::exists(fileName) && !QFile::remove(fileName))
        throw Error(tr("Die Zugangsdaten konnten nicht entfernt werden."));
}

bool verifyRs256(QByteArrayView modulus, QByteArrayView exponent, QByteArrayView message, QByteArrayView signature)
{
    if (modulus.size() < 256 || modulus.size() > 1024 || exponent.empty() || exponent.size() > 8 ||
        signature.size() != modulus.size())
        return false;
#ifdef Q_OS_WIN
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_RSA_ALGORITHM, nullptr, 0) < 0)
        return false;
    const BCRYPT_RSAKEY_BLOB header{BCRYPT_RSAPUBLIC_MAGIC, ULONG(modulus.size() * 8),
                                    ULONG(exponent.size()), ULONG(modulus.size()), 0, 0};
    QByteArray blob(reinterpret_cast<const char *>(&header), sizeof(header));
    blob.append(exponent);
    blob.append(modulus);
    BCRYPT_KEY_HANDLE key = nullptr;
    const auto imported = BCryptImportKeyPair(algorithm, nullptr, BCRYPT_RSAPUBLIC_BLOB, &key,
                                              reinterpret_cast<PUCHAR>(blob.data()), ULONG(blob.size()), 0);
    bool valid = false;
    if (imported >= 0) {
        auto hash = QCryptographicHash::hash(message, QCryptographicHash::Sha256);
        BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
        valid = BCryptVerifySignature(key, &padding, reinterpret_cast<PUCHAR>(hash.data()), ULONG(hash.size()),
            reinterpret_cast<PUCHAR>(const_cast<char *>(signature.data())), ULONG(signature.size()), BCRYPT_PAD_PKCS1) >= 0;
        BCryptDestroyKey(key);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return valid;
#else
    const auto bytes = [](QByteArrayView value) { return reinterpret_cast<const unsigned char *>(value.data()); };
    const auto n = std::unique_ptr<BIGNUM, decltype(&BN_free)>(BN_bin2bn(bytes(modulus), int(modulus.size()), nullptr), BN_free);
    const auto e = std::unique_ptr<BIGNUM, decltype(&BN_free)>(BN_bin2bn(bytes(exponent), int(exponent.size()), nullptr), BN_free);
    const auto builder = std::unique_ptr<OSSL_PARAM_BLD, decltype(&OSSL_PARAM_BLD_free)>(
        OSSL_PARAM_BLD_new(), OSSL_PARAM_BLD_free);
    if (!n || !e || !builder || !OSSL_PARAM_BLD_push_BN(builder.get(), OSSL_PKEY_PARAM_RSA_N, n.get()) ||
        !OSSL_PARAM_BLD_push_BN(builder.get(), OSSL_PKEY_PARAM_RSA_E, e.get()))
        return false;
    const auto params = std::unique_ptr<OSSL_PARAM, decltype(&OSSL_PARAM_free)>(
        OSSL_PARAM_BLD_to_param(builder.get()), OSSL_PARAM_free);
    const auto loader = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>(
        EVP_PKEY_CTX_new_from_name(nullptr, "RSA", nullptr), EVP_PKEY_CTX_free);
    EVP_PKEY *loaded = nullptr;
    if (!params || !loader || EVP_PKEY_fromdata_init(loader.get()) <= 0 ||
        EVP_PKEY_fromdata(loader.get(), &loaded, EVP_PKEY_PUBLIC_KEY, params.get()) <= 0)
        return false;
    const auto key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>(loaded, EVP_PKEY_free);
    const auto context = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    return context && EVP_DigestVerifyInit(context.get(), nullptr, EVP_sha256(), nullptr, key.get()) > 0 &&
        EVP_DigestVerify(context.get(), bytes(signature), signature.size(), bytes(message), message.size()) == 1;
#endif
}
}
