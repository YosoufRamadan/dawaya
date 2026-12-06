#include "appcontroller.h"

#include "arabictext.h"
#include "schedule.h"

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QUuid>

#include <utility>

using namespace med;

namespace {

// How long "taken" marks are kept, so the calendar can show past months.
constexpr int kKeepHistoryDays = 400;

QString dayStateName(DayState state)
{
    switch (state) {
    case DayState::NoDoses: return QStringLiteral("none");
    case DayState::Future: return QStringLiteral("future");
    case DayState::InProgress: return QStringLiteral("progress");
    case DayState::AllTaken: return QStringLiteral("all");
    case DayState::SomeTaken: return QStringLiteral("some");
    case DayState::NoneTaken: return QStringLiteral("missed");
    }
    return {};
}

} // namespace

AppController::AppController(const QString &dataFile, std::unique_ptr<AlarmPlatform> alarms, QObject *parent)
    : QObject(parent)
    , m_storage(dataFile)
    , m_alarms(std::move(alarms))
{
    QString error;
    if (!m_storage.load(&error))
        qWarning("Could not read %s: %s", qPrintable(dataFile), qPrintable(error));

    // Files from before the calendar have no schedule history: start it at the oldest
    // day that has a "taken" mark for the medicine, or today.
    bool migrated = false;
    for (Medication &m : m_storage.medications) {
        if (!m.history.isEmpty())
            continue;
        QDate start = QDate::currentDate();
        for (const QString &key : std::as_const(m_storage.taken)) {
            if (key.section(u'|', 0, 0) != m.id)
                continue;
            const QDate date = QDate::fromString(key.section(u'|', 1, 1), Qt::ISODate);
            if (date.isValid() && date < start)
                start = date;
        }
        m.recordSchedule(start);
        migrated = true;
    }
    if (migrated)
        persist();

    connect(m_alarms.get(), &AlarmPlatform::inAppAlarm, this, &AppController::alarmRaised);
    connect(m_alarms.get(), &AlarmPlatform::statusChanged, this, &AppController::permissionsChanged);

    // Status labels ("جاية" -> "دلوقتي" -> "فاتت") move with the clock.
    m_tick.setInterval(30 * 1000);
    connect(&m_tick, &QTimer::timeout, this, &AppController::rebuildToday);
    m_tick.start();

    refresh();
    reschedule();
}

AppController::~AppController() = default;

AppController *AppController::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance, QJSEngine::CppOwnership);
    return instance;
}

QVariantList AppController::medications() const
{
    QVariantList list;
    for (const Medication &m : m_storage.medications) {
        if (m.deleted)
            continue;
        QVariantMap item = m.toVariant();
        QStringList times;
        for (const QTime &t : m.times)
            times.append(ar::time12(t));
        item[QStringLiteral("timesText")] = times;
        item[QStringLiteral("daysText")] = ar::daysText(m.days);

        const QDate today = QDate::currentDate();
        const Supply supply = supplyOf(m, today);
        QString stockText;
        if (supply.tracked) {
            stockText = QStringLiteral("فاضل %1 في العلبة").arg(ar::amount(m.stock));
            if (supply.daysLeft >= 0 && m.active)
                stockText += QStringLiteral("، يكفّي ") + ar::daysCount(supply.daysLeft);
        }
        item[QStringLiteral("stockText")] = stockText;
        item[QStringLiteral("stockLow")] = supply.low;

        QString courseText;
        bool courseDone = false;
        if (m.endDate.isValid()) {
            const qint64 left = today.daysTo(m.endDate);
            if (left < 0) {
                courseText = QStringLiteral("العلاج خلص");
                courseDone = true;
            } else if (left == 0) {
                courseText = QStringLiteral("النهارده آخر يوم في العلاج");
            } else {
                courseText = QStringLiteral("باقي %1 في العلاج").arg(ar::daysCount(int(left) + 1));
            }
        }
        item[QStringLiteral("courseText")] = courseText;
        item[QStringLiteral("courseDone")] = courseDone;
        const QDate start = m.startDate().isValid() ? m.startDate() : today;
        item[QStringLiteral("courseDays")] = m.endDate.isValid() ? int(start.daysTo(m.endDate)) + 1 : 0;
        list.append(item);
    }
    return list;
}

QString AppController::todayTitle() const
{
    return ar::dateTitle(m_todayDate);
}

QVariantList AppController::weekDays() const
{
    QVariantList days;
    for (int day : ar::weekOrder())
        days.append(QVariantMap{{QStringLiteral("day"), day}, {QStringLiteral("short"), ar::dayShort(day)}});
    return days;
}

QVariantList AppController::lowStock() const
{
    QVariantList list;
    const QDate today = QDate::currentDate();
    for (const Medication &m : m_storage.medications) {
        const Supply supply = supplyOf(m, today);
        if (!supply.low)
            continue;
        list.append(QVariantMap{
            {QStringLiteral("medId"), m.id},
            {QStringLiteral("title"), refillTitle(m)},
            {QStringLiteral("body"), refillBody(m, supply)},
        });
    }
    return list;
}

int AppController::snoozeMinutes() const { return kSnoozeMinutes; }
int AppController::beforeMinutes() const { return kBeforeMinutes; }
int AppController::afterMinutes() const { return kAfterMinutes; }
bool AppController::isMobile() const { return m_alarms->isMobile(); }
bool AppController::notificationsAllowed() const { return m_alarms->notificationsAllowed(); }
bool AppController::exactAlarmsAllowed() const { return m_alarms->exactAlarmsAllowed(); }
bool AppController::batteryUnrestricted() const { return m_alarms->batteryUnrestricted(); }

Medication *AppController::findMedication(const QString &id)
{
    for (Medication &m : m_storage.medications) {
        if (m.id == id && !m.deleted)
            return &m;
    }
    return nullptr;
}

QString AppController::saveMedication(const QVariantMap &data)
{
    const Medication edited = Medication::fromVariant(data);
    if (edited.name.isEmpty())
        return QStringLiteral("اكتب اسم الدوا.");
    if (edited.times.isEmpty())
        return QStringLiteral("ضيف ميعاد واحد على الأقل.");
    if (edited.days == 0)
        return QStringLiteral("اختار يوم واحد على الأقل.");

    const QDate today = QDate::currentDate();
    const int courseDays = data.value(QStringLiteral("courseDays"), 0).toInt();
    const auto courseEnd = [&](const QDate &start) {
        return courseDays > 0 ? start.addDays(courseDays - 1) : QDate();
    };

    if (Medication *existing = edited.id.isEmpty() ? nullptr : findMedication(edited.id)) {
        existing->name = edited.name;
        existing->dosage = edited.dosage;
        existing->notes = edited.notes;
        existing->times = edited.times;
        existing->days = edited.days;
        existing->active = edited.active;
        existing->stock = edited.stock;
        existing->perDose = edited.perDose;
        existing->endDate = courseEnd(existing->startDate().isValid() ? existing->startDate() : today);
        existing->recordSchedule(today); // earlier days keep their old times
    } else {
        Medication m = edited;
        m.id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
        m.endDate = courseEnd(today);
        m.recordSchedule(today);
        m_storage.medications.append(m);
    }

    persist();
    reschedule();
    emit medicationsChanged();
    rebuildToday();
    return {};
}

void AppController::deleteMedication(const QString &id)
{
    Medication *m = findMedication(id);
    if (!m)
        return;

    const QDate today = QDate::currentDate();
    if (m->history.size() == 1 && m->history.first().from >= today) {
        // Added today: nothing to keep for the calendar.
        m_storage.medications.removeIf([&](const Medication &x) { return x.id == id; });
    } else {
        // Keep it hidden so past days in the calendar still show it.
        m->deleted = true;
        m->active = false;
        m->recordSchedule(today);
    }

    persist();
    reschedule();
    emit medicationsChanged();
    rebuildToday();
}

void AppController::setMedicationActive(const QString &id, bool active)
{
    Medication *m = findMedication(id);
    if (!m || m->active == active)
        return;
    m->active = active;
    m->recordSchedule(QDate::currentDate());
    persist();
    reschedule();
    emit medicationsChanged();
    rebuildToday();
}

QVariantMap AppController::medication(const QString &id) const
{
    for (const Medication &m : m_storage.medications) {
        if (m.id == id && !m.deleted) {
            QVariantMap item = m.toVariant();
            const QDate start = m.startDate().isValid() ? m.startDate() : QDate::currentDate();
            item[QStringLiteral("courseDays")] = m.endDate.isValid() ? int(start.daysTo(m.endDate)) + 1 : 0;
            return item;
        }
    }
    return {};
}

void AppController::setTaken(const QString &doseKey, bool taken)
{
    if (doseKey.isEmpty() || isTaken(doseKey) == taken)
        return;
    if (taken)
        m_storage.taken.insert(doseKey);
    else
        m_storage.taken.remove(doseKey);
    m_alarms->setTaken(doseKey, taken);
    useDose(doseKey, taken);
    persist();
    rebuildToday();
}

void AppController::useDose(const QString &doseKey, bool taken)
{
    Medication *m = findMedication(doseKey.section(u'|', 0, 0));
    if (!m || !m->tracksStock())
        return;
    const bool wasLow = supplyOf(*m, QDate::currentDate()).low;
    m->useDose(taken);
    emit medicationsChanged();
    // The refill reminder date moves with the box, so tell the system.
    if (wasLow != supplyOf(*m, QDate::currentDate()).low || m_alarms->isMobile())
        reschedule();
}

void AppController::snooze(const QString &doseKey, const QString &title, const QString &body)
{
    Q_UNUSED(title)
    QString name;
    QString time;
    if (const Medication *m = findMedication(doseKey.section(u'|', 0, 0))) {
        name = m->name;
        time = ar::time12(timeFromString(doseKey.section(u'|', 2, 2)));
    }
    if (name.isEmpty()) {
        m_alarms->snooze(doseKey, snoozeTitle(QStringLiteral("الدوا")), body);
        return;
    }
    m_alarms->snooze(doseKey, snoozeTitle(name),
                     QStringLiteral("ميعاده كان الساعة %1. دوس «أخدته» لما تاخده.").arg(time));
}

QString AppController::shareTextFor(const QStringList &ids) const
{
    QList<Medication> chosen;
    for (const Medication &m : m_storage.medications) {
        if (!m.deleted && ids.contains(m.id))
            chosen.append(m);
    }
    return makeShareText(chosen, QDate::currentDate());
}

bool AppController::shareMedications(const QStringList &ids)
{
    return m_alarms->shareText(shareTextFor(ids));
}

QString AppController::clipboardText() const
{
    return QGuiApplication::clipboard()->text();
}

bool AppController::looksLikeSharedList(const QString &text) const
{
    // "DAWAYA1%3A" when the link page passes it on inside an address.
    return text.contains(QLatin1String(kShareMarker))
        || text.contains(QStringLiteral("DAWAYA1%3A"), Qt::CaseInsensitive);
}

QVariantMap AppController::readSharedList(const QString &text)
{
    const ShareImport parsed = parseShareText(text);
    m_pendingImport = parsed.medications;

    QVariantList items;
    for (const SharedMedication &shared : parsed.medications) {
        const Medication &m = shared.medication;
        QStringList times;
        for (const QTime &t : m.times)
            times.append(ar::time12(t));
        QString when = times.join(QStringLiteral(" و ")) + QStringLiteral("، ") + ar::daysText(m.days);
        if (shared.courseDays > 0)
            when += QStringLiteral("، لمدة ") + ar::daysCount(shared.courseDays);

        const bool exists = hasMedicationNamed(m.name);

        items.append(QVariantMap{
            {QStringLiteral("name"), m.name},
            {QStringLiteral("details"), QStringList{m.dosage, m.notes}.filter(QRegularExpression(QStringLiteral("\\S"))).join(QStringLiteral("، "))},
            {QStringLiteral("when"), when},
            {QStringLiteral("exists"), exists},
        });
    }
    return {{QStringLiteral("error"), parsed.error}, {QStringLiteral("items"), items}};
}

QString AppController::addShared(const SharedMedication &shared)
{
    const QDate today = QDate::currentDate();
    Medication m = shared.medication;
    m.id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    m.stock = -1;
    m.active = true;
    m.endDate = shared.courseDays > 0 ? today.addDays(shared.courseDays - 1) : QDate();
    m.history.clear();
    m.recordSchedule(today);
    m_storage.medications.append(m);
    return m.id;
}

bool AppController::hasMedicationNamed(const QString &name) const
{
    for (const Medication &mine : m_storage.medications) {
        if (!mine.deleted && mine.name.compare(name, Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

void AppController::medicationsEdited()
{
    persist();
    reschedule();
    emit medicationsChanged();
    rebuildToday();
}

int AppController::importSharedList(const QVariantList &indexes)
{
    int added = 0;
    m_lastImportIds.clear();
    for (const QVariant &v : indexes) {
        const int i = v.toInt();
        if (i < 0 || i >= m_pendingImport.size())
            continue;
        m_lastImportIds.append(addShared(m_pendingImport.at(i)));
        ++added;
    }
    m_pendingImport.clear();
    if (added > 0)
        medicationsEdited();
    return added;
}

QVariantMap AppController::addSharedListNow(const QString &text)
{
    const ShareImport parsed = parseShareText(text);
    QStringList added;
    QStringList skipped;
    m_lastImportIds.clear();
    for (const SharedMedication &shared : parsed.medications) {
        // Tapping the same link twice must not add everything twice.
        if (hasMedicationNamed(shared.medication.name)) {
            skipped.append(shared.medication.name);
            continue;
        }
        m_lastImportIds.append(addShared(shared));
        added.append(shared.medication.name);
    }
    if (!added.isEmpty())
        medicationsEdited();
    return {{QStringLiteral("error"), parsed.error},
            {QStringLiteral("added"), added},
            {QStringLiteral("skipped"), skipped}};
}

void AppController::undoLastImport()
{
    const QStringList ids = std::exchange(m_lastImportIds, {});
    if (ids.isEmpty())
        return;
    m_storage.medications.removeIf([&](const Medication &m) { return ids.contains(m.id); });
    medicationsEdited();
}

void AppController::openUrl(const QUrl &url)
{
    const QString text = url.toString(QUrl::FullyEncoded);
    if (!looksLikeSharedList(text))
        return;
    m_incomingShare = text;
    emit sharedListReceived();
}

QString AppController::takeIncomingShare()
{
    return std::exchange(m_incomingShare, QString());
}

QString AppController::courseEndText(int courseDays, const QString &startIso) const
{
    QDate start = QDate::fromString(startIso, Qt::ISODate);
    if (!start.isValid())
        start = QDate::currentDate();
    if (courseDays <= 0)
        return {};
    return QStringLiteral("آخر يوم: ") + ar::dateTitle(start.addDays(courseDays - 1));
}

QVariantList AppController::monthDays(int year, int month) const
{
    const QDate first(year, month, 1);
    if (!first.isValid())
        return {};

    // Weeks start on Saturday (Qt::Saturday = 6).
    const int offset = (first.dayOfWeek() - Qt::Saturday + 7) % 7;
    const int weeks = (offset + first.daysInMonth() + 6) / 7;
    const QDate start = first.addDays(-offset);
    const QDateTime now = QDateTime::currentDateTime();

    QVariantList cells;
    for (int i = 0; i < weeks * 7; ++i) {
        const QDate date = start.addDays(i);
        const DaySummary summary = summarizeDay(m_storage.medications, m_storage.taken, date, now);
        cells.append(QVariantMap{
            {QStringLiteral("date"), date.toString(Qt::ISODate)},
            {QStringLiteral("day"), date.day()},
            {QStringLiteral("inMonth"), date.month() == month},
            {QStringLiteral("isToday"), date == now.date()},
            {QStringLiteral("state"), dayStateName(summary.state)},
        });
    }
    return cells;
}

QVariantMap AppController::dayInfo(const QString &isoDate) const
{
    const QDate date = QDate::fromString(isoDate, Qt::ISODate);
    const QDateTime now = QDateTime::currentDateTime();
    const DaySummary summary = summarizeDay(m_storage.medications, m_storage.taken, date, now);

    QString title = ar::dateTitle(date);
    if (date == now.date())
        title = QStringLiteral("النهارده، ") + title;
    else if (date == now.date().addDays(-1))
        title = QStringLiteral("امبارح، ") + title;
    else if (date == now.date().addDays(1))
        title = QStringLiteral("بكرة، ") + title;

    QString text;
    switch (summary.state) {
    case DayState::NoDoses: text = QStringLiteral("مفيش أدوية اليوم ده."); break;
    case DayState::Future: text = QStringLiteral("%1 جرعات متسجلة.").arg(summary.total); break;
    case DayState::AllTaken: text = QStringLiteral("خدت كل الجرعات."); break;
    default: text = QStringLiteral("خدت %1 من %2.").arg(summary.taken).arg(summary.total); break;
    }
    if (summary.state == DayState::Future && summary.total == 1)
        text = QStringLiteral("جرعة واحدة متسجلة.");
    if (summary.state == DayState::Future && summary.total == 2)
        text = QStringLiteral("جرعتين متسجلين.");

    return {
        {QStringLiteral("title"), title},
        {QStringLiteral("summary"), text},
        {QStringLiteral("state"), dayStateName(summary.state)},
        {QStringLiteral("isFuture"), date > now.date()},
    };
}

QVariantList AppController::dosesFor(const QString &isoDate) const
{
    const QDate date = QDate::fromString(isoDate, Qt::ISODate);
    if (!date.isValid())
        return {};
    return doseItems(date, QDateTime::currentDateTime());
}

QString AppController::monthTitle(int year, int month) const
{
    return QStringLiteral("%1 %2").arg(ar::monthName(month)).arg(year);
}

QString AppController::formatTime(const QString &hhmm) const
{
    return ar::time12(timeFromString(hhmm));
}

QString AppController::daysText(int dayMask) const
{
    return ar::daysText(dayMask);
}

void AppController::requestNotificationPermission() { m_alarms->requestNotificationPermission(); }
void AppController::openExactAlarmSettings() { m_alarms->openExactAlarmSettings(); }
void AppController::openBatterySettings() { m_alarms->openBatterySettings(); }
void AppController::testAlarm() { m_alarms->testAlarm(10); }

void AppController::refresh()
{
    const QSet<QString> fromSystem = m_alarms->takenFromSystem();
    const qsizetype before = m_storage.taken.size();
    for (const QString &key : fromSystem) {
        if (!m_storage.taken.contains(key)) {
            m_storage.taken.insert(key);
            useDose(key, true);
        }
    }
    m_storage.pruneTaken(QDate::currentDate(), kKeepHistoryDays);
    if (m_storage.taken.size() != before)
        persist();
    rebuildToday();
    emit permissionsChanged();
    if (isIos())
        reschedule(); // iPhone keeps only the next 14 days of alarms: top them up

    // A list shared into the app from WhatsApp ("Share -> دوايا").
    const QString incoming = m_alarms->takeIncomingText();
    if (looksLikeSharedList(incoming)) {
        m_incomingShare = incoming;
        emit sharedListReceived();
    }
}

void AppController::persist()
{
    QString error;
    if (!m_storage.save(&error)) {
        qWarning("Could not save %s: %s", qPrintable(m_storage.filePath()), qPrintable(error));
        emit storageError(QStringLiteral("مقدرتش أحفظ البيانات: %1").arg(error));
    }
}

void AppController::reschedule()
{
    m_alarms->setSchedule(m_storage.medications);
}

QVariantList AppController::doseItems(const QDate &date, const QDateTime &now) const
{
    QVariantList list;
    for (const Dose &dose : dosesOn(m_storage.medications, date)) {
        const DoseStatus status = statusOf(dose, now, isTaken(dose.key));
        QString statusName;
        QString statusText;
        switch (status) {
        case DoseStatus::Taken:
            statusName = QStringLiteral("taken");
            statusText = QStringLiteral("اتاخد");
            break;
        case DoseStatus::Upcoming:
            statusName = QStringLiteral("upcoming");
            statusText = date == now.date() ? ar::inDuration(now.secsTo(dose.when)) : QString();
            break;
        case DoseStatus::Due:
            statusName = QStringLiteral("due");
            statusText = QStringLiteral("ميعاده دلوقتي");
            break;
        case DoseStatus::Missed:
            statusName = QStringLiteral("missed");
            statusText = QStringLiteral("فات ميعاده");
            break;
        }

        list.append(QVariantMap{
            {QStringLiteral("key"), dose.key},
            {QStringLiteral("medId"), dose.medId},
            {QStringLiteral("name"), dose.name},
            {QStringLiteral("dosage"), dose.dosage},
            {QStringLiteral("notes"), dose.notes},
            {QStringLiteral("time"), ar::time12(dose.when.time())},
            {QStringLiteral("part"), ar::partOfDay(dose.when.time())},
            {QStringLiteral("status"), statusName},
            {QStringLiteral("statusText"), statusText},
            {QStringLiteral("canToggle"), date <= now.date()},
        });
    }
    return list;
}

void AppController::rebuildToday()
{
    const QDateTime now = QDateTime::currentDateTime();
    m_todayDate = now.date();
    m_today = doseItems(m_todayDate, now);

    m_nextDose.clear();
    m_takenToday = 0;
    for (const QVariant &v : std::as_const(m_today)) {
        const QVariantMap item = v.toMap();
        const QString status = item.value(QStringLiteral("status")).toString();
        if (status == QLatin1String("taken"))
            ++m_takenToday;
        else if (m_nextDose.isEmpty() && (status == QLatin1String("due") || status == QLatin1String("upcoming")))
            m_nextDose = item;
    }
    emit todayChanged();
}

QDateTime AppController::loadDemoData(bool alarmsSoon)
{
    const QTime now = QTime::currentTime();
    const QDate today = QDate::currentDate();
    const auto roundTo5 = [](const QTime &t) { return QTime(t.hour(), t.minute() - t.minute() % 5); };

    Medication panadol;
    panadol.id = QStringLiteral("demo1");
    panadol.name = QStringLiteral("بنادول");
    panadol.dosage = QStringLiteral("قرص واحد");
    panadol.notes = QStringLiteral("بعد الأكل");
    panadol.times = {roundTo5(now.addSecs(-3 * 3600)), roundTo5(now.addSecs(25 * 60))};

    Medication omega;
    omega.id = QStringLiteral("demo2");
    omega.name = QStringLiteral("أوميجا 3");
    omega.dosage = QStringLiteral("كبسولة");
    omega.times = {QTime(9, 0), roundTo5(now.addSecs(-90 * 60))};

    Medication vitaminD;
    vitaminD.id = QStringLiteral("demo3");
    vitaminD.name = QStringLiteral("فيتامين د");
    vitaminD.dosage = QStringLiteral("10 نقط");
    vitaminD.times = {QTime(9, 0)};
    vitaminD.days = (1 << (Qt::Saturday - 1)) | (1 << (Qt::Tuesday - 1));

    m_storage.medications = {panadol, omega, vitaminD};
    for (Medication &m : m_storage.medications) {
        m.normalize();
        m.recordSchedule(today.addDays(-24)); // started 24 days ago
    }
    // Vitamin D paused since yesterday.
    m_storage.medications[2].active = false;
    m_storage.medications[2].recordSchedule(today.addDays(-1));

    // Past days: most doses taken, a few forgotten, so the calendar shows every color.
    m_storage.taken.clear();
    for (int back = 24; back >= 1; --back) {
        const QDate day = today.addDays(-back);
        int i = 0;
        for (const Dose &dose : dosesOn(m_storage.medications, day)) {
            const bool forgot = (back % 6 == 0) || ((back * 3 + i) % 11 == 0);
            if (!forgot)
                m_storage.taken.insert(dose.key);
            ++i;
        }
    }
    m_storage.taken.insert(doseKey(panadol.id, today, m_storage.medications[0].times.first()));
    m_storage.taken.insert(doseKey(omega.id, today, QTime(9, 0)));

    // Pill boxes: Panadol is running low, Omega 3 is a 10-day course with plenty left.
    m_storage.medications[0].stock = 5;
    m_storage.medications[0].perDose = 1;
    m_storage.medications[1].stock = 40;
    m_storage.medications[1].endDate = today.addDays(9);

    // "--tour": two medicines due 7 minutes from now. Their "before" alarm (5 minutes early)
    // rings 1-2 minutes after the app opens, and their "after" alarm 10 minutes later,
    // unless the dose was marked taken.
    QDateTime soon;
    if (alarmsSoon) {
        soon = QDateTime(today, QTime(now.hour(), now.minute())).addSecs(7 * 60);
        Medication antibiotic;
        antibiotic.id = QStringLiteral("tour1");
        antibiotic.name = QStringLiteral("مضاد حيوي");
        antibiotic.dosage = QStringLiteral("كبسولة");
        antibiotic.notes = QStringLiteral("بعد الأكل");
        Medication vitaminC;
        vitaminC.id = QStringLiteral("tour2");
        vitaminC.name = QStringLiteral("فيتامين سي");
        vitaminC.dosage = QStringLiteral("قرص فوار");
        for (Medication m : {antibiotic, vitaminC}) {
            m.times = {soon.time()};
            m.normalize();
            m.recordSchedule(today);
            m_storage.medications.append(m);
        }
    }

    persist();
    reschedule();
    emit medicationsChanged();
    rebuildToday();
    return soon;
}
