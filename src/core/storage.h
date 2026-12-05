#pragma once

#include "medication.h"

#include <QDate>
#include <QList>
#include <QSet>
#include <QString>

namespace med {

// Keeps the medicines and the "taken" doses in one JSON file on the device.
class Storage
{
public:
    explicit Storage(QString filePath);

    // A missing file is not an error: it means a fresh install.
    bool load(QString *error = nullptr);
    bool save(QString *error = nullptr) const;

    // Forget "taken" marks older than keepDays.
    void pruneTaken(const QDate &today, int keepDays = 14);

    QString filePath() const { return m_filePath; }

    QList<Medication> medications;
    QSet<QString> taken; // dose keys, see doseKey()

private:
    QString m_filePath;
};

} // namespace med
