#include "arabictext.h"

#include <QStringList>

#include <cmath>

namespace ar {

QString time12(const QTime &time)
{
    int hour = time.hour() % 12;
    if (hour == 0)
        hour = 12;
    const QString suffix = time.hour() < 12 ? QStringLiteral("ص") : QStringLiteral("م");
    return QStringLiteral("%1:%2 %3").arg(hour).arg(time.minute(), 2, 10, QLatin1Char('0')).arg(suffix);
}

QString dayName(int qtDayOfWeek)
{
    static const QStringList names = {
        QStringLiteral("الإثنين"), QStringLiteral("الثلاثاء"), QStringLiteral("الأربعاء"),
        QStringLiteral("الخميس"), QStringLiteral("الجمعة"), QStringLiteral("السبت"),
        QStringLiteral("الأحد"),
    };
    return names.value(qtDayOfWeek - 1);
}

QString dayShort(int qtDayOfWeek)
{
    static const QStringList names = {
        QStringLiteral("إثنين"), QStringLiteral("ثلاثاء"), QStringLiteral("أربعاء"),
        QStringLiteral("خميس"), QStringLiteral("جمعة"), QStringLiteral("سبت"),
        QStringLiteral("أحد"),
    };
    return names.value(qtDayOfWeek - 1);
}

QString monthName(int month)
{
    static const QStringList names = {
        QStringLiteral("يناير"), QStringLiteral("فبراير"), QStringLiteral("مارس"),
        QStringLiteral("أبريل"), QStringLiteral("مايو"), QStringLiteral("يونيو"),
        QStringLiteral("يوليو"), QStringLiteral("أغسطس"), QStringLiteral("سبتمبر"),
        QStringLiteral("أكتوبر"), QStringLiteral("نوفمبر"), QStringLiteral("ديسمبر"),
    };
    return names.value(month - 1);
}

QString dateTitle(const QDate &date)
{
    return QStringLiteral("%1 %2 %3").arg(dayName(date.dayOfWeek())).arg(date.day()).arg(monthName(date.month()));
}

QList<int> weekOrder()
{
    return {Qt::Saturday, Qt::Sunday, Qt::Monday, Qt::Tuesday, Qt::Wednesday, Qt::Thursday, Qt::Friday};
}

QString daysText(int dayMask)
{
    dayMask &= 0x7F;
    if (dayMask == 0x7F)
        return QStringLiteral("كل يوم");
    if (dayMask == 0)
        return QStringLiteral("مفيش أيام متحددة");

    QStringList names;
    for (int day : weekOrder()) {
        if (dayMask & (1 << (day - 1)))
            names.append(dayName(day));
    }
    return names.join(QStringLiteral("، "));
}

namespace {

QString minutesText(qint64 minutes)
{
    if (minutes == 1)
        return QStringLiteral("دقيقة");
    if (minutes == 2)
        return QStringLiteral("دقيقتين");
    if (minutes <= 10)
        return QStringLiteral("%1 دقايق").arg(minutes);
    return QStringLiteral("%1 دقيقة").arg(minutes);
}

QString hoursText(qint64 hours)
{
    if (hours == 1)
        return QStringLiteral("ساعة");
    if (hours == 2)
        return QStringLiteral("ساعتين");
    if (hours <= 10)
        return QStringLiteral("%1 ساعات").arg(hours);
    return QStringLiteral("%1 ساعة").arg(hours);
}

} // namespace

QString inDuration(qint64 seconds)
{
    const qint64 totalMinutes = (seconds + 59) / 60; // round up: 30 s left reads as "بعد دقيقة"
    if (totalMinutes <= 0)
        return QStringLiteral("دلوقتي");
    const qint64 hours = totalMinutes / 60;
    const qint64 minutes = totalMinutes % 60;
    if (hours == 0)
        return QStringLiteral("بعد ") + minutesText(minutes);
    if (minutes == 0)
        return QStringLiteral("بعد ") + hoursText(hours);
    return QStringLiteral("بعد %1 و%2").arg(hoursText(hours), minutesText(minutes));
}

QString daysCount(int days)
{
    if (days <= 0)
        return QStringLiteral("أقل من يوم");
    if (days == 1)
        return QStringLiteral("يوم واحد");
    if (days == 2)
        return QStringLiteral("يومين");
    if (days <= 10)
        return QStringLiteral("%1 أيام").arg(days);
    return QStringLiteral("%1 يوم").arg(days);
}

QString amount(double value)
{
    if (qFuzzyCompare(value + 1, 1.5))
        return QStringLiteral("نص");
    const double rounded = std::round(value * 2) / 2;
    if (qFuzzyCompare(rounded, std::floor(rounded)) || rounded == 0)
        return QString::number(qint64(rounded));
    return QString::number(rounded, 'f', 1);
}

QString partOfDay(const QTime &time)
{
    if (time.hour() < 12)
        return QStringLiteral("الصبح");
    if (time.hour() < 17)
        return QStringLiteral("الضهر");
    return QStringLiteral("بالليل");
}

} // namespace ar
