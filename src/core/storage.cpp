#include "storage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>

namespace med {

Storage::Storage(QString filePath)
    : m_filePath(std::move(filePath))
{
}

bool Storage::load(QString *error)
{
    medications.clear();
    taken.clear();

    QFile file(m_filePath);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = parseError.errorString();
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray meds = root.value(QStringLiteral("medications")).toArray();
    for (const QJsonValue &v : meds)
        medications.append(Medication::fromJson(v.toObject()));
    const QJsonArray takenKeys = root.value(QStringLiteral("taken")).toArray();
    for (const QJsonValue &v : takenKeys)
        taken.insert(v.toString());
    return true;
}

bool Storage::save(QString *error) const
{
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());

    QJsonArray meds;
    for (const Medication &m : medications)
        meds.append(m.toJson());

    QStringList sortedTaken(taken.begin(), taken.end());
    std::sort(sortedTaken.begin(), sortedTaken.end());

    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("medications")] = meds;
    root[QStringLiteral("taken")] = QJsonArray::fromStringList(sortedTaken);

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

void Storage::pruneTaken(const QDate &today, int keepDays)
{
    const QDate oldest = today.addDays(-keepDays);
    for (auto it = taken.begin(); it != taken.end();) {
        const QDate date = QDate::fromString(it->section(u'|', 1, 1), Qt::ISODate);
        if (!date.isValid() || date < oldest)
            it = taken.erase(it);
        else
            ++it;
    }
}

} // namespace med
