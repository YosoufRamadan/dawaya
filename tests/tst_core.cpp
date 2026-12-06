#include "arabictext.h"
#include "medication.h"
#include "schedule.h"
#include "sharelist.h"
#include "storage.h"

#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using namespace med;

namespace {

Medication makeMed(const QString &id, QList<QTime> times, int days = kEveryDay, bool active = true)
{
    Medication m;
    m.id = id;
    m.name = QStringLiteral("بنادول");
    m.dosage = QStringLiteral("قرص واحد");
    m.times = std::move(times);
    m.days = days;
    m.active = active;
    m.normalize();
    m.recordSchedule(QDate(2026, 1, 1));
    return m;
}

int bit(int qtDay) { return 1 << (qtDay - 1); }

} // namespace

class TestCore : public QObject
{
    Q_OBJECT

private slots:
    void normalizeSortsAndDropsDuplicates()
    {
        Medication m = makeMed(QStringLiteral("a"), {QTime(21, 0, 30), QTime(8, 0), QTime(21, 0), QTime()});
        QCOMPARE(m.times, (QList<QTime>{QTime(8, 0), QTime(21, 0)}));
    }

    void doseKeyFormat()
    {
        QCOMPARE(doseKey(QStringLiteral("m1"), QDate(2026, 12, 4), QTime(8, 5)),
                 QStringLiteral("m1|2026-12-04|08:05"));
    }

    void dosesOnRespectsDaysAndActive()
    {
        const QDate thursday(2026, 12, 3);
        QCOMPARE(thursday.dayOfWeek(), int(Qt::Thursday));

        const QList<Medication> meds = {
            makeMed(QStringLiteral("every"), {QTime(21, 0), QTime(8, 0)}),
            makeMed(QStringLiteral("sat-only"), {QTime(9, 0)}, bit(Qt::Saturday)),
            makeMed(QStringLiteral("paused"), {QTime(10, 0)}, kEveryDay, false),
        };
        const QList<Dose> doses = dosesOn(meds, thursday);
        QCOMPARE(doses.size(), 2);
        QCOMPARE(doses[0].when, QDateTime(thursday, QTime(8, 0)));
        QCOMPARE(doses[1].when, QDateTime(thursday, QTime(21, 0)));

        QCOMPARE(dosesOn(meds, QDate(2026, 12, 5)).size(), 3); // Saturday
    }

    void alarmsFiveMinutesBeforeAndAfter()
    {
        const QDate day(2026, 12, 4);
        const QList<Medication> meds = {makeMed(QStringLiteral("m"), {QTime(8, 0)})};
        const QList<Alarm> alarms = alarmsBetween(meds, QDateTime(day, QTime(7, 0)), QDateTime(day, QTime(9, 0)));
        QCOMPARE(alarms.size(), 2);
        QCOMPARE(alarms[0].kind, AlarmKind::Before);
        QCOMPARE(alarms[0].trigger, QDateTime(day, QTime(7, 55)));
        QCOMPARE(alarms[1].kind, AlarmKind::After);
        QCOMPARE(alarms[1].trigger, QDateTime(day, QTime(8, 5)));
        QCOMPARE(alarms[1].dose.key, QStringLiteral("m|2026-12-04|08:00"));
    }

    void alarmWindowIsExclusiveAtStart()
    {
        const QDate day(2026, 12, 4);
        const QList<Medication> meds = {makeMed(QStringLiteral("m"), {QTime(8, 0)})};
        // (07:55, 08:05] contains only the "after" alarm.
        const QList<Alarm> alarms = alarmsBetween(meds, QDateTime(day, QTime(7, 55)), QDateTime(day, QTime(8, 5)));
        QCOMPARE(alarms.size(), 1);
        QCOMPARE(alarms[0].kind, AlarmKind::After);
    }

    void alarmsCrossMidnight()
    {
        // A 00:02 dose rings at 23:57 the day before, and its "after" alarm at 00:07.
        const QList<Medication> meds = {makeMed(QStringLiteral("m"), {QTime(0, 2)})};
        const QList<Alarm> alarms = alarmsBetween(meds, QDateTime(QDate(2026, 12, 4), QTime(23, 0)),
                                                  QDateTime(QDate(2026, 12, 5), QTime(1, 0)));
        QCOMPARE(alarms.size(), 2);
        QCOMPARE(alarms[0].trigger, QDateTime(QDate(2026, 12, 4), QTime(23, 57)));
        QCOMPARE(alarms[0].dose.key, QStringLiteral("m|2026-12-05|00:02"));
        QCOMPARE(alarms[1].trigger, QDateTime(QDate(2026, 12, 5), QTime(0, 7)));
    }

    void alarmsSkipDaysNotSelected()
    {
        const QList<Medication> meds = {makeMed(QStringLiteral("m"), {QTime(8, 0)}, bit(Qt::Saturday))};
        // Thursday + Friday: nothing. Saturday: two alarms.
        QCOMPARE(alarmsBetween(meds, QDateTime(QDate(2026, 12, 3), QTime(0, 0)),
                               QDateTime(QDate(2026, 12, 4), QTime(23, 59))).size(), 0);
        QCOMPARE(alarmsBetween(meds, QDateTime(QDate(2026, 12, 5), QTime(0, 0)),
                               QDateTime(QDate(2026, 12, 5), QTime(23, 59))).size(), 2);
    }

    void historyKeepsOldScheduleForPastDays()
    {
        Medication m = makeMed(QStringLiteral("m"), {QTime(8, 0)});
        m.history.clear();
        m.recordSchedule(QDate(2026, 12, 1));      // added on Dec 1st

        m.times = {QTime(9, 0), QTime(21, 0)};
        m.recordSchedule(QDate(2026, 12, 3));      // times changed on Dec 3rd
        QCOMPARE(m.history.size(), 2);

        const QList<Medication> meds = {m};
        QCOMPARE(dosesOn(meds, QDate(2026, 11, 30)).size(), 0); // before it was added
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 2)).size(), 1);
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 2))[0].when.time(), QTime(8, 0));
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 3)).size(), 2);
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 10)).size(), 2);
    }

    void sameDayChangesMerge()
    {
        Medication m = makeMed(QStringLiteral("m"), {QTime(8, 0)});
        m.history.clear();
        m.recordSchedule(QDate(2026, 12, 4));
        m.times = {QTime(10, 0)};
        m.recordSchedule(QDate(2026, 12, 4));
        m.recordSchedule(QDate(2026, 12, 4)); // nothing changed: no new entry
        QCOMPARE(m.history.size(), 1);
        QCOMPARE(m.history[0].times, (QList<QTime>{QTime(10, 0)}));
    }

    void pausingKeepsEarlierDays()
    {
        Medication m = makeMed(QStringLiteral("m"), {QTime(8, 0)});
        m.active = false;
        m.recordSchedule(QDate(2026, 12, 4));
        const QList<Medication> meds = {m};
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 3)).size(), 1);
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 4)).size(), 0);
    }

    void daySummaryStates()
    {
        const QList<Medication> meds = {makeMed(QStringLiteral("m"), {QTime(8, 0), QTime(20, 0)})};
        const QDateTime now(QDate(2026, 12, 4), QTime(12, 0));
        const QString morning3 = doseKey(QStringLiteral("m"), QDate(2026, 12, 3), QTime(8, 0));
        const QString evening3 = doseKey(QStringLiteral("m"), QDate(2026, 12, 3), QTime(20, 0));
        const QString morning4 = doseKey(QStringLiteral("m"), QDate(2026, 12, 4), QTime(8, 0));

        QCOMPARE(summarizeDay(meds, {morning3, evening3}, QDate(2026, 12, 3), now).state, DayState::AllTaken);
        QCOMPARE(summarizeDay(meds, {morning3}, QDate(2026, 12, 3), now).state, DayState::SomeTaken);
        QCOMPARE(summarizeDay(meds, {}, QDate(2026, 12, 3), now).state, DayState::NoneTaken);
        QCOMPARE(summarizeDay(meds, {morning4}, QDate(2026, 12, 4), now).state, DayState::InProgress);
        QCOMPARE(summarizeDay(meds, {}, QDate(2026, 12, 4), now).state, DayState::NoneTaken); // 08:00 missed
        QCOMPARE(summarizeDay(meds, {}, QDate(2026, 12, 5), now).state, DayState::Future);
        QCOMPARE(summarizeDay(meds, {}, QDate(2025, 12, 5), now).state, DayState::NoDoses); // before added

        const DaySummary s = summarizeDay(meds, {morning3}, QDate(2026, 12, 3), now);
        QCOMPARE(s.total, 2);
        QCOMPARE(s.taken, 1);
    }

    void courseEndStopsDoses()
    {
        Medication m = makeMed(QStringLiteral("m"), {QTime(8, 0)});
        m.endDate = QDate(2026, 12, 6);
        const QList<Medication> meds = {m};
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 6)).size(), 1);
        QCOMPARE(dosesOn(meds, QDate(2026, 12, 7)).size(), 0);
        QCOMPARE(alarmsBetween(meds, QDateTime(QDate(2026, 12, 7), QTime(0, 0)),
                               QDateTime(QDate(2026, 12, 8), QTime(0, 0))).size(), 0);
    }

    void takingUsesTheBox()
    {
        Medication m = makeMed(QStringLiteral("m"), {QTime(8, 0)});
        m.useDose(true);
        QCOMPARE(m.stock, -1.0); // not tracked: unchanged

        m.stock = 2;
        m.perDose = 1.5;
        m.useDose(true);
        QCOMPARE(m.stock, 0.5);
        m.useDose(true);
        QCOMPARE(m.stock, 0.0); // never below zero
        m.useDose(false);
        QCOMPARE(m.stock, 1.5);
    }

    void supplyAndRefill()
    {
        const QDate today(2026, 12, 4);
        Medication m = makeMed(QStringLiteral("m"), {QTime(8, 0), QTime(20, 0)}); // 2 a day
        m.stock = 10;
        Supply s = supplyOf(m, today);
        QVERIFY(s.tracked);
        QCOMPARE(s.perDay, 2.0);
        QCOMPARE(s.daysLeft, 5);
        QVERIFY(!s.low);
        QCOMPARE(s.lowOn, QDate(2026, 12, 6));

        m.stock = 6; // 3 days
        s = supplyOf(m, today);
        QVERIFY(s.low);
        QCOMPARE(s.lowOn, today);

        m.endDate = today.addDays(1); // needs 4 more, has 6: the course ends first
        s = supplyOf(m, today);
        QVERIFY(!s.low);
        QVERIFY(!s.lowOn.isValid());

        Medication untracked = makeMed(QStringLiteral("u"), {QTime(8, 0)});
        QVERIFY(!supplyOf(untracked, today).tracked);

        Medication saturdays = makeMed(QStringLiteral("w"), {QTime(8, 0)}, bit(Qt::Saturday));
        saturdays.stock = 4; // one a week: lasts 28 days
        QCOMPARE(supplyOf(saturdays, today).daysLeft, 28);
    }

    void boxTexts()
    {
        QCOMPARE(ar::amount(12), QStringLiteral("12"));
        QCOMPARE(ar::amount(11.5), QStringLiteral("11.5"));
        QCOMPARE(ar::amount(0.5), QStringLiteral("نص"));
        QCOMPARE(ar::daysCount(1), QStringLiteral("يوم واحد"));
        QCOMPARE(ar::daysCount(2), QStringLiteral("يومين"));
        QCOMPARE(ar::daysCount(5), QStringLiteral("5 أيام"));

        Medication m = makeMed(QStringLiteral("m"), {QTime(8, 0), QTime(20, 0)});
        m.stock = 4;
        QCOMPARE(refillTitle(m), QStringLiteral("بنادول قرّب يخلص"));
        QCOMPARE(refillBody(m, supplyOf(m, QDate(2026, 12, 4))),
                 QStringLiteral("فاضل 4 في العلبة، يكفّي يومين. اشتري علبة جديدة."));
        m.stock = 0;
        QCOMPARE(refillTitle(m), QStringLiteral("بنادول خلص من العلبة"));
    }

    void shareRoundTrip()
    {
        const QDate today(2026, 12, 5);
        Medication a = makeMed(QStringLiteral("a"), {QTime(8, 0), QTime(20, 0)});
        a.notes = QStringLiteral("بعد الأكل");
        a.perDose = 0.5;
        a.stock = 30; // personal: must not travel
        Medication b = makeMed(QStringLiteral("b"), {QTime(9, 0)}, bit(Qt::Saturday) | bit(Qt::Tuesday));
        b.name = QStringLiteral("أوميجا 3");
        b.dosage = QString();
        b.history.clear();
        b.recordSchedule(today);
        b.endDate = today.addDays(9); // 10-day course
        Medication gone = makeMed(QStringLiteral("g"), {QTime(7, 0)});
        gone.deleted = true;

        const QString text = makeShareText({a, b, gone}, today);
        QVERIFY(text.contains(QStringLiteral("• بنادول (قرص واحد)، بعد الأكل")));
        QVERIFY(text.contains(QStringLiteral("8:00 ص و 8:00 م، كل يوم")));
        QVERIFY(text.contains(QStringLiteral("لمدة 10 أيام")));
        QVERIFY(!text.contains(QLatin1Char('_')));

        // Arrives with chat noise around it.
        const ShareImport in = parseShareText(QStringLiteral("[5/12 9:01 م] أحمد: ") + text + QStringLiteral("\n👍"));
        QVERIFY2(in.error.isEmpty(), qPrintable(in.error));
        QCOMPARE(in.medications.size(), 2);
        const Medication &a2 = in.medications[0].medication;
        QCOMPARE(a2.name, a.name);
        QCOMPARE(a2.dosage, a.dosage);
        QCOMPARE(a2.notes, a.notes);
        QCOMPARE(a2.times, a.times);
        QCOMPARE(a2.days, a.days);
        QCOMPARE(a2.perDose, 0.5);
        QCOMPARE(a2.stock, -1.0);
        QCOMPARE(in.medications[0].courseDays, 0);
        QCOMPARE(in.medications[1].medication.days, bit(Qt::Saturday) | bit(Qt::Tuesday));
        QCOMPARE(in.medications[1].courseDays, 10);
    }

    void shareRejectsBrokenText()
    {
        QVERIFY(!parseShareText(QStringLiteral("أهلاً")).error.isEmpty());
        QVERIFY(!parseShareText(QStringLiteral("DAWAYA1:abc")).error.isEmpty());

        const QString text = makeShareText({makeMed(QStringLiteral("a"), {QTime(8, 0)})}, QDate(2026, 12, 5));
        QString cut = text.left(text.size() - 6); // last characters lost
        QVERIFY(!parseShareText(cut).error.isEmpty());
    }

    void shareLink()
    {
        const QString text = makeShareText({makeMed(QStringLiteral("a"), {QTime(8, 0)})}, QDate(2026, 12, 5));
        // The message ends with one clickable link that holds the whole list.
        const QString link = text.section(u'\n', -1);
        const QString prefix = QLatin1String(kShareLinkBase) + u'#' + QLatin1String(kShareMarker);
        QVERIFY2(link.startsWith(prefix), qPrintable(link));
        QVERIFY(!link.contains(QLatin1Char(' ')));

        // The link alone (Android hands the app just the address)...
        QCOMPARE(parseShareText(link).medications.size(), 1);
        // ...or the page's "open in دوايا" address, percent-encoded.
        const QString code = link.mid(link.indexOf(u'#') + 1);
        const QString appUrl = QStringLiteral("dawaya://import?l=") + QString::fromLatin1(QUrl::toPercentEncoding(code));
        QVERIFY(appUrl.contains(QStringLiteral("%3A")));
        const ShareImport in = parseShareText(appUrl);
        QVERIFY2(in.error.isEmpty(), qPrintable(in.error));
        QCOMPARE(in.medications.first().medication.name, QStringLiteral("بنادول"));
    }

    void doseStatus()
    {
        Dose d;
        d.when = QDateTime(QDate(2026, 12, 4), QTime(8, 0));
        const auto at = [](int h, int m) { return QDateTime(QDate(2026, 12, 4), QTime(h, m)); };
        QCOMPARE(statusOf(d, at(7, 54), false), DoseStatus::Upcoming);
        QCOMPARE(statusOf(d, at(7, 55), false), DoseStatus::Due);
        QCOMPARE(statusOf(d, at(8, 30), false), DoseStatus::Due);
        QCOMPARE(statusOf(d, at(8, 31), false), DoseStatus::Missed);
        QCOMPARE(statusOf(d, at(8, 31), true), DoseStatus::Taken);
    }

    void storageRoundTripAndPrune()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("sub/data.json"));

        Storage out(path);
        out.medications = {makeMed(QStringLiteral("a"), {QTime(8, 0), QTime(20, 30)}, bit(Qt::Monday) | bit(Qt::Friday))};
        out.medications[0].notes = QStringLiteral("بعد الأكل");
        out.medications[0].stock = 11.5;
        out.medications[0].perDose = 0.5;
        out.medications[0].endDate = QDate(2026, 12, 20);
        out.taken = {QStringLiteral("a|2026-12-04|08:00"), QStringLiteral("a|2026-11-01|08:00")};
        QVERIFY(out.save());

        Storage in(path);
        QVERIFY(in.load());
        QCOMPARE(in.medications, out.medications);
        QCOMPARE(in.taken, out.taken);

        in.pruneTaken(QDate(2026, 12, 4), 14);
        QCOMPARE(in.taken, (QSet<QString>{QStringLiteral("a|2026-12-04|08:00")}));
    }

    void missingFileLoadsEmpty()
    {
        QTemporaryDir dir;
        Storage s(dir.filePath(QStringLiteral("nothing.json")));
        QVERIFY(s.load());
        QVERIFY(s.medications.isEmpty());
    }

    void arabicTexts()
    {
        QCOMPARE(ar::time12(QTime(0, 5)), QStringLiteral("12:05 ص"));
        QCOMPARE(ar::time12(QTime(12, 0)), QStringLiteral("12:00 م"));
        QCOMPARE(ar::time12(QTime(20, 30)), QStringLiteral("8:30 م"));
        QCOMPARE(ar::daysText(kEveryDay), QStringLiteral("كل يوم"));
        QCOMPARE(ar::daysText(bit(Qt::Monday) | bit(Qt::Saturday)), QStringLiteral("السبت، الإثنين"));
        QCOMPARE(ar::inDuration(25 * 60), QStringLiteral("بعد 25 دقيقة"));
        QCOMPARE(ar::inDuration(2 * 60), QStringLiteral("بعد دقيقتين"));
        QCOMPARE(ar::inDuration(30), QStringLiteral("بعد دقيقة"));
        QCOMPARE(ar::inDuration(3600 + 600), QStringLiteral("بعد ساعة و10 دقايق"));
        QCOMPARE(ar::inDuration(2 * 3600), QStringLiteral("بعد ساعتين"));
        QCOMPARE(ar::dateTitle(QDate(2026, 12, 4)), QStringLiteral("الجمعة 4 ديسمبر"));
    }

    void alarmTexts()
    {
        Alarm a;
        a.dose.name = QStringLiteral("بنادول");
        a.dose.dosage = QStringLiteral("قرص واحد");
        a.dose.when = QDateTime(QDate(2026, 12, 4), QTime(20, 0));
        a.kind = AlarmKind::Before;
        QCOMPARE(alarmTitle(a), QStringLiteral("ميعاد بنادول كمان 5 دقايق"));
        QCOMPARE(alarmBody(a), QStringLiteral("قرص واحد - الساعة 8:00 م"));
        a.kind = AlarmKind::After;
        QCOMPARE(alarmTitle(a), QStringLiteral("أخدت بنادول؟"));
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "tst_core.moc"
