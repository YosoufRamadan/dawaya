#include "appcontroller.h"
#include "alarmplatform.h"

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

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
        {QStringLiteral("5-settings"), [=] { call("closeEditor"); call("showTab", 3); }},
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
    parser.addOption(demoOption);
    parser.addOption(shotsOption);
    parser.process(app);

    const bool demo = parser.isSet(demoOption) || parser.isSet(shotsOption);
    if (demo)
        QStandardPaths::setTestModeEnabled(true); // keeps sample data away from the real file

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    AppController *controller = nullptr; // lives until main() returns
    auto alarms = createAlarmPlatform([&controller](const QString &key) {
        return controller && controller->isDoseTaken(key);
    });
    controller = new AppController(dataDir + QStringLiteral("/data.json"), std::move(alarms), &app);
    AppController::instance = controller;
    if (demo)
        controller->loadDemoData();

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
    }

    return app.exec();
}
