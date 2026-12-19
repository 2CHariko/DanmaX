#pragma once
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonObject>

// Version 1 is shared by lookup, persistence and directory maintenance.
namespace MetadataEnvelope {
inline constexpr qint64 maxJson = 16LL * 1024 * 1024;
inline constexpr qint64 maxCover = 8LL * 1024 * 1024;

inline QString digest(const QByteArray& value) {
    return QString::fromLatin1(QCryptographicHash::hash(value, QCryptographicHash::Sha256).toHex());
}
inline QString blobName(const QString& key, const QString& hash) {
    return digest(key.toUtf8()) + '-' + hash + ".img";
}
inline QJsonObject create(const QString& key, bool cover, QDateTime fetchedAt, QDateTime used) {
    return {{"version", 1}, {"key", key}, {"cover", cover},
            {"fetchedAt", fetchedAt.toUTC().toString(Qt::ISODateWithMs)}, {"lastUsed", used.toString(Qt::ISODateWithMs)}};
}
inline QDateTime validate(const QJsonObject& object, const QString& key, bool cover) {
    if (object.value("version").toInt() != 1 || object.value("key").toString() != key
        || object.value("cover").toBool() != cover) return {};
    if (cover) {
        const auto hash = object.value("contentHash").toString();
        const auto blob = object.value("blob").toString();
        if (hash.size() != 64 || blob.contains('/') || blob.contains('\\') || blob != blobName(key, hash)) return {};
    } else {
        const auto payload = object.value("payload");
        if (!payload.isArray() && !payload.isObject()) return {};
    }
    return QDateTime::fromString(object.value("fetchedAt").toString(), Qt::ISODateWithMs).toUTC();
}
}
