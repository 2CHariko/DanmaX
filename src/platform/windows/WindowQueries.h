#pragma once
#include <QVariantMap>

namespace WindowQueries {
bool targetForeground(const QString& applicationId);
bool windowMatchesSession(quintptr handle, const QString& id);
bool playerWindowForeground(const QString& id);
QString playerScreenName(const QString& id);
QVariantMap processMetrics();
bool windowOrOwnerForeground(quintptr handle);
QVariantMap windowMetrics(quintptr handle);
}
