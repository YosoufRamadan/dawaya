#include "appcontroller.h"
#include "alarmplatform.h"
#include "schedule.h"
#include "sharelist.h"

#include <QCommandLineParser>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <functional>

namespace {

// Development helper: "--shots <dir>" saves a screenshot of every screen, then quits.
void takeScreenshots(QQuickWindow *window, const QString &dir)
{
    QDir().mkpath(dir);
    struct Step { QString name; std::function<void()> action; };
    auto call = [window](const char *method, QVariant arg = {}) {
        if (arg.isValid())
            QMetaObject::invokeMethod(window, method, Q_ARG(QVariant, arg));
        else
            QMetaObject::invokeMethod(window, method);
    };
    auto *steps = new QList<Step>{
        {QStringLiteral("1-today"), [=] {
             QMetaObject::invokeMethod(window, "setLook", Q_ARG(QVariant, 1), Q_ARG(QVariant, 1.2));
             call("showTab", 0);
         }},
        {QStringLiteral("2-calendar"), [=] { call("showTab", 1); }},
        {QStringLiteral("2b-medicines"), [=] { call("showTab", 2); }},
        {QStringLiteral("3-editor"), [=] { call("openEditor", QStringLiteral("demo1")); }},
        {QStringLiteral("3b-editor-box"), [=] { call("scrollEditorToEnd"); }},
        {QStringLiteral("4-new-medicine"), [=] { call("closeEditor"); call("openEditor", QString()); }},
        {QStringLiteral("4b-share"), [=] { call("closeEditor"); call("showTab", 2); call("openShare"); }},
        {QStringLiteral("4c-import"), [=] {
             QMetaObject::invokeMethod(window, "closeShareForShots");
             call("openImport", AppController::instance->shareTextFor({QStringLiteral("demo1"), QStringLiteral("demo2")}));
         }},
        {QStringLiteral("4d-link-added"), [=] {
             // A list arriving through its link: one new medicine, one already there.
             med::Medication cough;
             cough.name = QStringLiteral("شراب كحة");
             cough.dosage = QStringLiteral("معلقة كبيرة");
             cough.times = {QTime(9, 0), QTime(21, 0)};
             med::Medication panadol = cough;
             panadol.name = QStringLiteral("بنادول");
             call("addSharedList", med::makeShareText({cough, panadol}, QDate::currentDate()));
         }},
        {QStringLiteral("5-settings"), [=] {
             QMetaObject::invokeMethod(window, "closeDialogsForShots");
             AppController::instance->undoLastImport();
             call("closeEditor");
             call("showTab", 3);
         }},
        {QStringLiteral("7-evening-today"), [=] {
             QMetaObject::invokeMethod(window, "setLook", Q_ARG(QVariant, 2), Q_ARG(QVariant, 1.2));
             call("showTab", 0);
         }},
        {QStringLiteral("8-evening-calendar"), [=] { call("showTab", 1); }},
        {QStringLiteral("9-evening-settings"), [=] { call("showTab", 3); }},
        {QStringLiteral("10-morning-biggest-text"), [=] {
             QMetaObject::invokeMethod(window, "setLook", Q_ARG(QVariant, 1), Q_ARG(QVariant, 1.4));
             call("showTab", 0);
         }},
        {QStringLiteral("6-alarm"), [=] {
             call("showTab", 0);
             emit AppController::instance->alarmRaised(QStringLiteral("ميعاد بنادول كمان 5 دقايق"),
                                                       QStringLiteral("قرص واحد - الساعة 8:00 م\nبعد الأكل"),
                                                       QStringLiteral("demo1|2026-01-01|20:00"));
         }},
    };

    auto *index = new int(0);
    auto *timer = new QTimer(window);
    timer->setInterval(900);
    QObject::connect(timer, &QTimer::timeout, window, [=] {
        // Grab the screen prepared by the previous tick, then prepare the next one.
        if (*index > 0)
            window->grabWindow().save(dir + u'/' + steps->at(*index - 1).name + QStringLiteral(".png"));
        if (*index == steps->size()) {
            timer->stop();
            QCoreApplication::quit();
            return;
        }
        steps->at(*index).action();
        ++*index;
    });
    timer->start();
}

// "--tour": the app shows its screens one by one, like a person using it, then stays on
// today's list. Used to record the app running on the Android emulator and iPhone simulator
// (scripts/demo-android.sh, scripts/demo-ios.sh). The demo data adds two medicines due
// 7 minutes after launch, so the real alarms ring during the recording.
// "--take-in-app": also mark the "مضاد حيوي" dose taken from inside the app 45 seconds after
// its "before" alarm, as if the user tapped it on today's list (the iPhone simulator can't
// tap notification buttons). Its "after" alarm must then stay quiet; "فيتامين سي" still rings.
void runTour(QQuickWindow *window, AppController *controller, const QDateTime &doseAt, bool takeInApp)
{
    auto call = [window](const char *method, QVariant arg = {}) {
        if (arg.isValid())
            QMetaObject::invokeMethod(window, method, Q_ARG(QVariant, arg));
        else
            QMetaObject::invokeMethod(window, method);
    };
    auto look = [window](int mode) {
        QMetaObject::invokeMethod(window, "setLook", Q_ARG(QVariant, mode), Q_ARG(QVariant, 1.2));
    };
    auto *steps = new QList<std::function<void()>>{
        [=] { look(1); call("showTab", 0); },                     // today (morning look)
        [=] { call("showTab", 1); },                              // calendar
        [=] { call("showTab", 2); },                              // my medicines
        [=] { call("openEditor", QStringLiteral("demo1")); },     // edit Panadol
        [=] { call("scrollEditorToEnd"); },                       // ...its duration and pill box
        [=] { call("closeEditor"); call("openShare"); },          // share a list
        [=] { QMetaObject::invokeMethod(window, "closeShareForShots"); call("showTab", 3); }, // settings
        [=] { look(2); call("showTab", 0); },                     // evening look
        [=] { call("showTab", 1); },
        [=] { look(1); call("showTab", 0); },                     // back to today, and stay
    };
    auto *index = new int(0);
    auto *timer = new QTimer(window);
    timer->setInterval(3000);
    QObject::connect(timer, &QTimer::timeout, window, [=] {
        if (*index == steps->size()) {
            timer->stop();
            return;
        }
        steps->at((*index)++)();
    });
    QTimer::singleShot(1500, window, [=] {
        steps->at((*index)++)();
        timer->start();
    });

    if (takeInApp && doseAt.isValid()) {
        const QDateTime takeAt = doseAt.addSecs(-med::kBeforeMinutes * 60 + 45);
        const qint64 wait = std::max<qint64>(QDateTime::currentDateTime().msecsTo(takeAt), 0);
        qInfo("tour: alarms at %s, marking the first dose taken in %lld s",
              qPrintable(doseAt.addSecs(-med::kBeforeMinutes * 60).toString(u"HH:mm:ss")), wait / 1000);
        QTimer::singleShot(wait, window, [=] {
            const QString key = med::doseKey(QStringLiteral("tour1"), doseAt.date(), doseAt.time());
            qInfo("tour: marking %s taken", qPrintable(key));
            call("showTab", 0);
            controller->setTaken(key, true);
        });
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("MedReminder"));
    QGuiApplication::setApplicationName(QStringLiteral("MedReminder"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("دوايا"));
    QGuiApplication::setLayoutDirection(Qt::RightToLeft);
    QQuickStyle::setStyle(QStringLiteral("Material"));

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption demoOption(QStringLiteral("demo"),
                                        QStringLiteral("Use a separate data file filled with sample medicines."));
    const QCommandLineOption shotsOption(QStringLiteral("shots"),
                                         QStringLiteral("Save screenshots of every screen to <dir> and quit."),
                                         QStringLiteral("dir"));
    const QCommandLineOption tourOption(QStringLiteral("tour"),
                                        QStringLiteral("Sample data with alarms in 1-2 minutes; walk through every screen."));
    const QCommandLineOption takeInAppOption(QStringLiteral("take-in-app"),
                                             QStringLiteral("With --tour: mark the first alarm's dose taken from the app."));
    parser.addOption(demoOption);
    parser.addOption(shotsOption);
    parser.addOption(tourOption);
    parser.addOption(takeInAppOption);
    parser.process(app);

    const bool tour = parser.isSet(tourOption);
    const bool demo = parser.isSet(demoOption) || parser.isSet(shotsOption) || tour;
    if (demo)
        QStandardPaths::setTestModeEnabled(true); // keeps sample data away from the real file

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    AppController *controller = nullptr; // lives until main() returns
    auto alarms = createAlarmPlatform([&controller](const QString &key) {
        return controller && controller->isDoseTaken(key);
    });
    controller = new AppController(dataDir + QStringLiteral("/data.json"), std::move(alarms), &app);
    AppController::instance = controller;
    QDateTime tourDoseAt;
    if (demo)
        tourDoseAt = controller->loadDemoData(tour);

#ifdef Q_OS_IOS
    // A shared list's link page opens "dawaya://import?l=..." (scheme in ios/Info.plist.in).
    // Android gets it through the activity's intent instead (AlarmBridge.takeIncomingText).
    QDesktopServices::setUrlHandler(QStringLiteral("dawaya"), controller, "openUrl");
#endif

    // Back from the notification settings or from a notification: refresh what changed.
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, controller, [controller](Qt::ApplicationState s) {
        if (s == Qt::ApplicationActive)
            controller->refresh();
    });

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.loadFromModule("MedReminder", "Main");

    // Android 13+: alarms need the notification permission, so ask on first launch.
    if (controller->isMobile() && !controller->notificationsAllowed())
        controller->requestNotificationPermission();

    if (parser.isSet(shotsOption) && !engine.rootObjects().isEmpty()) {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
            takeScreenshots(window, parser.value(shotsOption));
    } else if (tour && !engine.rootObjects().isEmpty()) {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
            runTour(window, controller, tourDoseAt, parser.isSet(takeInAppOption));
    }

    return app.exec();
}
