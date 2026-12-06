#pragma once

#include "medication.h"

#include <QDate>
#include <QList>
#include <QString>

namespace med {

// Marks the code inside a shared message. Change the number if the format ever changes.
inline constexpr char kShareMarker[] = "DAWAYA1:";

// The shared message ends with a link: this page + "#" + marker + code (docs/index.html,
// served by GitHub Pages). The page shows the list and opens the app, which adds it.
// The part after "#" never leaves the phone: browsers don't send it to the server.
inline constexpr char kShareLinkBase[] = "https://yosouframadan.github.io/dawaya/";

// One medicine as it travels in a shared list: the schedule, without the personal pill count.
struct SharedMedication
{
    Medication medication; // name, dosage, notes, times, days, perDose
    int courseDays = 0;    // 0 = no end
};

// A message people can send on WhatsApp and the like: a readable list for anyone,
// followed by a link that carries the list in code (see parseShareText).
QString makeShareText(const QList<Medication> &medications, const QDate &today);

struct ShareImport
{
    QList<SharedMedication> medications;
    QString error; // empty when it worked
};

// Finds the code anywhere in the text (chat names and dates around it are fine), also inside
// the link or a "dawaya://import?l=..." address, percent-encoded or not.
ShareImport parseShareText(const QString &text);

} // namespace med
