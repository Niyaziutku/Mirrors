#pragma once
#include <QStringList>
#include <QRegularExpression>

// Client-owned entries only carry provider IDs. Never accept a command from metadata.
inline QStringList clientArgs(const QString &provider, const QString &id) {
    static const QRegularExpression numeric(R"(\A[0-9]{1,16}\z)");
    static const QRegularExpression word(R"(\A[A-Za-z0-9_-]{1,128}\z)");
    static const QRegularExpression dotted(R"(\A[A-Za-z0-9_.-]{1,128}\z)");
    if (provider == "Steam" && numeric.match(id).hasMatch())
        return {"-applaunch", id};
    if (provider == "Lutris" && numeric.match(id).hasMatch())
        return {"lutris:rungameid/" + id};
    QString runner;
    if (provider == "GOG" && numeric.match(id).hasMatch()) runner = "gog";
    if (provider == "Epic" && word.match(id).hasMatch()) runner = "legendary";
    if (provider == "Amazon" && dotted.match(id).hasMatch()) runner = "nile";
    if (provider == "Heroic" && word.match(id).hasMatch()) runner = "sideload";
    if (runner.isEmpty()) return {};
    return {"heroic://launch?appName=" + id + "&runner=" + runner};
}
