#pragma once
#include <QStringList>
#include <QRegularExpression>

// Client-owned entries only carry provider IDs. Never accept a command from metadata.
inline QStringList clientArgs(const QString &provider, const QString &id) {
    static const QRegularExpression numeric(R"(\A[0-9]{1,16}\z)");
    static const QRegularExpression epic(R"(\A[A-Za-z0-9_-]{1,128}\z)");
    if (provider == "Steam" && numeric.match(id).hasMatch())
        return {"-applaunch", id};
    if ((provider == "GOG" && numeric.match(id).hasMatch()) ||
        (provider == "Epic" && epic.match(id).hasMatch()))
        return {"heroic://launch?appName=" + id + "&runner=" + (provider == "Epic" ? "legendary" : "gog")};
    return {};
}
