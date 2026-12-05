#include "medication.h"

#include <QJsonArray>
#include <QStringList>

#include <algorithm>

namespace med {

QString timeToString(const QTime &time)
{
    return time.toString(QStringLiteral("HH:mm"));
}

QTime timeFromString(const QString &text)
{
    return QTime::fromString(text.trimmed(), QStringLiteral("HH:mm"));
}

namespace {

QList<QTime> cleanTimes(const QList<QTime> &times)
{
    QList<QTime> clean;
    for (const QTime &t : times) {
        if (t.isValid())
            clean.append(QTime(t.hour(), t.minute()));
    }
    std::sort(clean.begin(), clean.end());
    clean.erase(std::unique(clean.begin(), clean.end()), clean.end());
    return clean;
}

QJsonArray timesToJson(const QList<QTime> &times)
{
    QJsonArray array;
    for (const QTime &t : times)
        array.append(timeToString(t));
    return array;
}

QList<QTime> timesFromJson(const QJsonArray &array)
{
    QList<QTime> times;
    for (const QJsonValue &v : array)
        times.append(timeFromString(v.toString()));
    return times;
}

} // namespace

const ScheduleVersion *Medication::scheduleOn(const QDate &date) const
{
    const ScheduleVersion *found = nullptr;
    for (const ScheduleVersion &v : history) {
        if (v.from <= date)
            found = &v;
        else
            break;
    }
    return found;
}

void Medication::recordSchedule(const QDate &today)
{
    const ScheduleVersion current{today, times, days, active};
    if (!history.isEmpty()) {
        ScheduleVersion &last = history.last();
        if (last.times == times && last.days == days && last.active == active)
            return;
        if (last.from >= today) {
            last = current;
            return;
        }
    }
    history.append(current);
}

void Medication::useDose(bool taken)
{
    if (!tracksStock())
        return;
    stock = std::max(0.0, stock + (taken ? -perDose : perDose));
}

void Medication::normalize()
{
    name = name.trimmed();
    dosage = dosage.trimmed();
    notes = notes.trimmed();
    days &= kEveryDay;
    times = cleanTimes(times);
    if (perDose <= 0)
        perDose = 1;
    if (stock < 0)
        stock = -1;

    history.erase(std::remove_if(history.begin(), history.end(),
                                 [](const ScheduleVersion &v) { return !v.from.isValid(); }),
                  history.end());
    for (ScheduleVersion &v : history) {
        v.times = cleanTimes(v.times);
        v.days &= kEveryDay;
    }
    std::stable_sort(history.begin(), history.end(),
                     [](const ScheduleVersion &a, const ScheduleVersion &b) { return a.from < b.from; });
}

QJsonObject Medication::toJson() const
{
    QJsonArray jsonHistory;
    for (const ScheduleVersion &v : history) {
        QJsonObject version;
        version[QStringLiteral("from")] = v.from.toString(Qt::ISODate);
        version[QStringLiteral("times")] = timesToJson(v.times);
        version[QStringLiteral("days")] = v.days;
        version[QStringLiteral("active")] = v.active;
        jsonHistory.append(version);
    }

    QJsonObject o;
    o[QStringLiteral("id")] = id;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("dosage")] = dosage;
    o[QStringLiteral("notes")] = notes;
    o[QStringLiteral("times")] = timesToJson(times);
    o[QStringLiteral("days")] = days;
    o[QStringLiteral("active")] = active;
    o[QStringLiteral("deleted")] = deleted;
    o[QStringLiteral("stock")] = stock;
    o[QStringLiteral("perDose")] = perDose;
    if (endDate.isValid())
        o[QStringLiteral("endDate")] = endDate.toString(Qt::ISODate);
    o[QStringLiteral("history")] = jsonHistory;
    return o;
}

Medication Medication::fromJson(const QJsonObject &object)
{
    Medication m;
    m.id = object.value(QStringLiteral("id")).toString();
    m.name = object.value(QStringLiteral("name")).toString();
    m.dosage = object.value(QStringLiteral("dosage")).toString();
    m.notes = object.value(QStringLiteral("notes")).toString();
    m.times = timesFromJson(object.value(QStringLiteral("times")).toArray());
    m.days = object.value(QStringLiteral("days")).toInt(kEveryDay);
    m.active = object.value(QStringLiteral("active")).toBool(true);
    m.deleted = object.value(QStringLiteral("deleted")).toBool(false);
    m.stock = object.value(QStringLiteral("stock")).toDouble(-1);
    m.perDose = object.value(QStringLiteral("perDose")).toDouble(1);
    m.endDate = QDate::fromString(object.value(QStringLiteral("endDate")).toString(), Qt::ISODate);

    const QJsonArray jsonHistory = object.value(QStringLiteral("history")).toArray();
    for (const QJsonValue &value : jsonHistory) {
        const QJsonObject version = value.toObject();
        m.history.append({
            QDate::fromString(version.value(QStringLiteral("from")).toString(), Qt::ISODate),
            timesFromJson(version.value(QStringLiteral("times")).toArray()),
            version.value(QStringLiteral("days")).toInt(kEveryDay),
            version.value(QStringLiteral("active")).toBool(true),
        });
    }
    m.normalize();
    return m;
}

QVariantMap Medication::toVariant() const
{
    QStringList textTimes;
    for (const QTime &t : times)
        textTimes.append(timeToString(t));

    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("dosage"), dosage},
        {QStringLiteral("notes"), notes},
        {QStringLiteral("times"), textTimes},
        {QStringLiteral("days"), days},
        {QStringLiteral("active"), active},
        {QStringLiteral("stock"), stock},
        {QStringLiteral("perDose"), perDose},
        {QStringLiteral("startDate"), startDate().toString(Qt::ISODate)},
        {QStringLiteral("endDate"), endDate.toString(Qt::ISODate)},
    };
}

Medication Medication::fromVariant(const QVariantMap &map)
{
    Medication m;
    m.id = map.value(QStringLiteral("id")).toString();
    m.name = map.value(QStringLiteral("name")).toString();
    m.dosage = map.value(QStringLiteral("dosage")).toString();
    m.notes = map.value(QStringLiteral("notes")).toString();
    const QVariantList textTimes = map.value(QStringLiteral("times")).toList();
    for (const QVariant &v : textTimes)
        m.times.append(timeFromString(v.toString()));
    m.days = map.value(QStringLiteral("days"), kEveryDay).toInt();
    m.active = map.value(QStringLiteral("active"), true).toBool();
    m.stock = map.value(QStringLiteral("stock"), -1).toDouble();
    m.perDose = map.value(QStringLiteral("perDose"), 1).toDouble();
    m.endDate = QDate::fromString(map.value(QStringLiteral("endDate")).toString(), Qt::ISODate);
    m.normalize();
    return m;
}

} // namespace med
