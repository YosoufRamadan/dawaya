#include "sharelist.h"

#include "arabictext.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>

namespace med {

namespace {

constexpr int kMaxSharedMedications = 50;

int courseDaysOf(const Medication &m, const QDate &today)
{
    if (!m.endDate.isValid())
        return 0;
    const QDate start = m.startDate().isValid() ? m.startDate() : today;
    return std::max(1, int(start.daysTo(m.endDate)) + 1);
}

QString readableLine(const Medication &m, int courseDays)
{
    QString line = QStringLiteral("• ") + m.name;
    if (!m.dosage.isEmpty())
        line += QStringLiteral(" (%1)").arg(m.dosage);
    if (!m.notes.isEmpty())
        line += QStringLiteral("، ") + m.notes;

    QStringList times;
    for (const QTime &t : m.times)
        times.append(ar::time12(t));
    QString when = times.join(QStringLiteral(" و ")) + QStringLiteral("، ") + ar::daysText(m.days);
    if (courseDays > 0)
        when += QStringLiteral("، لمدة ") + ar::daysCount(courseDays);
    return line + QStringLiteral("\n   ") + when;
}

} // namespace

QString makeShareText(const QList<Medication> &medications, const QDate &today)
{
    QJsonArray list;
    QStringList lines;
    for (const Medication &m : medications) {
        if (m.deleted || m.times.isEmpty())
            continue;
        const int courseDays = courseDaysOf(m, today);
        QJsonArray times;
        for (const QTime &t : m.times)
            times.append(timeToString(t));
        QJsonObject item;
        item[QStringLiteral("n")] = m.name;
        if (!m.dosage.isEmpty())
            item[QStringLiteral("d")] = m.dosage;
        if (!m.notes.isEmpty())
            item[QStringLiteral("o")] = m.notes;
        item[QStringLiteral("t")] = times;
        item[QStringLiteral("w")] = m.days;
        if (m.perDose != 1)
            item[QStringLiteral("p")] = m.perDose;
        if (courseDays > 0)
            item[QStringLiteral("c")] = courseDays;
        list.append(item);
        lines.append(readableLine(m, courseDays));
    }

    QJsonObject root;
    root[QStringLiteral("v")] = 1;
    root[QStringLiteral("m")] = list;
    // Compressed, then plain Base64: no "_" or "~" that WhatsApp would turn into formatting.
    const QByteArray code = qCompress(QJsonDocument(root).toJson(QJsonDocument::Compact), 9).toBase64();

    return QStringLiteral("قايمة أدوية من تطبيق «دوايا»:\n\n")
         + lines.join(u'\n')
         + QStringLiteral("\n\nاضغط على اللينك عشان تضيفها في دوايا بمواعيدها:\n")
         + QLatin1String(kShareLinkBase) + u'#' + QLatin1String(kShareMarker) + QString::fromLatin1(code);
}

ShareImport parseShareText(const QString &text)
{
    ShareImport result;
    static const QRegularExpression codePattern(
        QRegularExpression::escape(QLatin1String(kShareMarker)) + QStringLiteral("\\s*([A-Za-z0-9+/=]+)"));
    QRegularExpressionMatch match = codePattern.match(text);
    if (!match.hasMatch()) // "DAWAYA1%3A..." when an app percent-encoded the link
        match = codePattern.match(QUrl::fromPercentEncoding(text.toUtf8()));
    if (!match.hasMatch()) {
        result.error = QStringLiteral("مفيش كود قايمة في الرسالة دي. انسخ الرسالة كلها لحد آخرها.");
        return result;
    }

    const auto decoded = QByteArray::fromBase64Encoding(match.captured(1).toLatin1(),
                                                        QByteArray::AbortOnBase64DecodingErrors);
    const QByteArray json = decoded ? qUncompress(*decoded) : QByteArray();
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    const QJsonObject root = doc.object();
    if (json.isEmpty() || parseError.error != QJsonParseError::NoError
        || root.value(QStringLiteral("v")).toInt() != 1) {
        result.error = QStringLiteral("كود القايمة ناقص أو اتغيّر. اطلب من اللي بعتها يبعتها تاني.");
        return result;
    }

    const QJsonArray list = root.value(QStringLiteral("m")).toArray();
    for (const QJsonValue &value : list) {
        if (result.medications.size() >= kMaxSharedMedications)
            break;
        const QJsonObject item = value.toObject();
        SharedMedication shared;
        Medication &m = shared.medication;
        m.name = item.value(QStringLiteral("n")).toString();
        m.dosage = item.value(QStringLiteral("d")).toString();
        m.notes = item.value(QStringLiteral("o")).toString();
        for (const QJsonValue &t : item.value(QStringLiteral("t")).toArray())
            m.times.append(timeFromString(t.toString()));
        m.days = item.value(QStringLiteral("w")).toInt(kEveryDay);
        m.perDose = item.value(QStringLiteral("p")).toDouble(1);
        m.normalize();
        shared.courseDays = std::clamp(item.value(QStringLiteral("c")).toInt(0), 0, 3650);
        if (m.name.isEmpty() || m.times.isEmpty() || m.days == 0)
            continue; // skip anything broken instead of failing the whole list
        result.medications.append(shared);
    }

    if (result.medications.isEmpty())
        result.error = QStringLiteral("القايمة دي فاضية.");
    return result;
}

} // namespace med
