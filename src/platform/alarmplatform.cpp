#include "alarmplatform.h"

#include <QClipboard>
#include <QGuiApplication>

bool AlarmPlatform::shareText(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
    return false;
}
