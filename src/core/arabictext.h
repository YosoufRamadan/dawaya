#pragma once

#include <QDate>
#include <QList>
#include <QString>
#include <QTime>

// Egyptian Arabic wording used across the app.
namespace ar {

QString time12(const QTime &time);       // QTime(20, 5) -> "8:05 م"
QString dayName(int qtDayOfWeek);        // 4 -> "الخميس"
QString dayShort(int qtDayOfWeek);       // 4 -> "خميس"
QString monthName(int month);            // 12 -> "ديسمبر"
QString dateTitle(const QDate &date);    // "الخميس 4 ديسمبر"
QString daysText(int dayMask);           // "كل يوم" / "السبت، الإثنين"
QString inDuration(qint64 seconds);      // 1500 -> "بعد 25 دقيقة"
QString partOfDay(const QTime &time);    // "الصبح" / "الضهر" / "بالليل"
QString daysCount(int days);             // 0 -> "أقل من يوم", 1 -> "يوم واحد", 2 -> "يومين", 5 -> "5 أيام"
QString amount(double value);            // 12 -> "12", 11.5 -> "11.5", 0.5 -> "نص"

// Egyptian week order, starting Saturday (Qt::DayOfWeek numbers).
QList<int> weekOrder();

} // namespace ar
