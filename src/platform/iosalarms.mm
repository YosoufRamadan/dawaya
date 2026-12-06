// iPhone alarms: local notifications through UNUserNotificationCenter.
//
// Builds with the cloud build in .github/workflows/ios.yml (or on a Mac with Xcode),
// but has NOT been tried on a real iPhone yet.
//
// How it differs from Android:
// - iOS keeps at most 64 pending notifications, so the app schedules the next 14 days
//   (up to 60 alarms) and refreshes them every time it is opened. Open the app once a week.
// - A notification plays the default sound once; iOS has no looping alarm for normal apps,
//   and a phone on silent stays silent.
// - "أخدته" and "أجّل" on the notification are handled by the delegate below, even with the app closed.

#include "alarmplatform.h"

#include "arabictext.h"
#include "schedule.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QPointer>
#include <QSet>

#include <algorithm>

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <UserNotifications/UserNotifications.h>

namespace {

NSString *const kTakenDefaultsKey = @"dawaya.taken";
NSString *const kCategoryId = @"DAWAYA_DOSE";
NSString *const kActionTaken = @"DAWAYA_TAKEN";
NSString *const kActionSnooze = @"DAWAYA_SNOOZE";
constexpr int kMaxPending = 60; // iOS limit is 64; keep a few for refill reminders and snoozes
constexpr int kScheduleDays = 14;

NSString *requestId(NSString *doseKey, NSString *kind)
{
    return [NSString stringWithFormat:@"dose|%@|%@", doseKey, kind];
}

// Doses marked taken from a notification; the app reads them back (takenFromSystem).
void storeTaken(NSString *doseKey, bool taken)
{
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    NSMutableOrderedSet *keys =
        [NSMutableOrderedSet orderedSetWithArray:[defaults stringArrayForKey:kTakenDefaultsKey] ?: @[]];
    if (taken)
        [keys addObject:doseKey];
    else
        [keys removeObject:doseKey];
    while (keys.count > 500)
        [keys removeObjectAtIndex:0];
    [defaults setObject:keys.array forKey:kTakenDefaultsKey];
}

NSDateComponents *componentsOf(const QDateTime &when)
{
    NSDateComponents *c = [[NSDateComponents alloc] init];
    c.year = when.date().year();
    c.month = when.date().month();
    c.day = when.date().day();
    c.hour = when.time().hour();
    c.minute = when.time().minute();
    c.second = 0;
    return c;
}

void addRequest(NSString *identifier, NSString *title, NSString *body, UNNotificationTrigger *trigger,
                NSDictionary *info, bool withActions)
{
    UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
    content.title = title;
    content.body = body;
    content.sound = UNNotificationSound.defaultSound;
    if (withActions)
        content.categoryIdentifier = kCategoryId;
    content.userInfo = info ?: @{};
    UNNotificationRequest *request = [UNNotificationRequest requestWithIdentifier:identifier
                                                                          content:content
                                                                          trigger:trigger];
    [UNUserNotificationCenter.currentNotificationCenter addNotificationRequest:request withCompletionHandler:nil];
}

UIViewController *topViewController()
{
    UIWindow *window = nil;
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:[UIWindowScene class]])
            continue;
        for (UIWindow *w in ((UIWindowScene *)scene).windows) {
            if (w.isKeyWindow) {
                window = w;
                break;
            }
        }
    }
    UIViewController *controller = window.rootViewController;
    while (controller.presentedViewController)
        controller = controller.presentedViewController;
    return controller;
}

} // namespace

@interface DawayaNotificationDelegate : NSObject <UNUserNotificationCenterDelegate>
@end

@implementation DawayaNotificationDelegate

// Show alarms with sound even while the app is open.
- (void)userNotificationCenter:(UNUserNotificationCenter *)center
       willPresentNotification:(UNNotification *)notification
         withCompletionHandler:(void (^)(UNNotificationPresentationOptions))completionHandler
{
    Q_UNUSED(center)
    // Read by scripts/demo-ios.sh to check which alarms rang.
    NSLog(@"dawaya: showing %@", notification.request.content.title);
    completionHandler(UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionList
                      | UNNotificationPresentationOptionSound);
}

// "أخدته" / "أجّل" buttons. iOS wakes the app for this even when it was closed.
- (void)userNotificationCenter:(UNUserNotificationCenter *)center
didReceiveNotificationResponse:(UNNotificationResponse *)response
         withCompletionHandler:(void (^)(void))completionHandler
{
    NSDictionary *info = response.notification.request.content.userInfo;
    NSString *doseKey = info[@"doseKey"];
    if (doseKey.length > 0) {
        if ([response.actionIdentifier isEqualToString:kActionTaken]) {
            storeTaken(doseKey, true);
            [center removePendingNotificationRequestsWithIdentifiers:@[
                requestId(doseKey, @"after"), requestId(doseKey, @"snooze")
            ]];
        } else if ([response.actionIdentifier isEqualToString:kActionSnooze]) {
            UNMutableNotificationContent *content = [response.notification.request.content mutableCopy];
            content.title = [NSString stringWithFormat:@"تذكير: %@", info[@"name"] ?: @""];
            content.body = [NSString stringWithFormat:@"ميعاده كان الساعة %@. دوس «أخدته» لما تاخده.",
                                                      info[@"time"] ?: @""];
            UNTimeIntervalNotificationTrigger *trigger =
                [UNTimeIntervalNotificationTrigger triggerWithTimeInterval:med::kSnoozeMinutes * 60 repeats:NO];
            [center addNotificationRequest:[UNNotificationRequest requestWithIdentifier:requestId(doseKey, @"snooze")
                                                                                content:content
                                                                                trigger:trigger]
                     withCompletionHandler:nil];
        }
    }
    completionHandler();
}

@end

namespace {

class IosAlarms final : public AlarmPlatform
{
public:
    explicit IosAlarms(IsTaken isTaken)
        : m_isTaken(std::move(isTaken))
    {
        static DawayaNotificationDelegate *delegate = [[DawayaNotificationDelegate alloc] init];
        UNUserNotificationCenter *center = UNUserNotificationCenter.currentNotificationCenter;
        center.delegate = delegate;

        UNNotificationAction *taken = [UNNotificationAction actionWithIdentifier:kActionTaken
                                                                           title:@"أخدته"
                                                                         options:UNNotificationActionOptionNone];
        UNNotificationAction *snooze = [UNNotificationAction
            actionWithIdentifier:kActionSnooze
                           title:[NSString stringWithFormat:@"أجّل %d دقايق", med::kSnoozeMinutes]
                         options:UNNotificationActionOptionNone];
        UNNotificationCategory *category = [UNNotificationCategory categoryWithIdentifier:kCategoryId
                                                                                  actions:@[taken, snooze]
                                                                        intentIdentifiers:@[]
                                                                                  options:UNNotificationCategoryOptionNone];
        [center setNotificationCategories:[NSSet setWithObject:category]];

        // Shows the system question the first time; afterwards just reports the answer.
        QPointer<IosAlarms> guard(this);
        [center requestAuthorizationWithOptions:(UNAuthorizationOptionAlert | UNAuthorizationOptionSound
                                                 | UNAuthorizationOptionBadge)
                              completionHandler:^(BOOL granted, NSError *error) {
                                  Q_UNUSED(granted)
                                  Q_UNUSED(error)
                                  QMetaObject::invokeMethod(qApp, [guard] {
                                      if (guard)
                                          guard->updateAuthorization();
                                  }, Qt::QueuedConnection);
                              }];
    }

    void setSchedule(const QList<med::Medication> &medications) override
    {
        m_medications = medications;
        UNUserNotificationCenter *center = UNUserNotificationCenter.currentNotificationCenter;
        [center removeAllPendingNotificationRequests];

        const QDateTime now = QDateTime::currentDateTime();
        const QSet<QString> takenOnPhone = takenFromSystem();
        int count = 0;
        for (const med::Alarm &alarm : med::alarmsBetween(medications, now, now.addDays(kScheduleDays))) {
            if (count >= kMaxPending)
                break;
            if (takenOnPhone.contains(alarm.dose.key) || m_isTaken(alarm.dose.key))
                continue;
            NSString *key = alarm.dose.key.toNSString();
            NSDictionary *info = @{
                @"doseKey": key,
                @"name": alarm.dose.name.toNSString(),
                @"time": ar::time12(alarm.dose.when.time()).toNSString(),
            };
            UNCalendarNotificationTrigger *trigger =
                [UNCalendarNotificationTrigger triggerWithDateMatchingComponents:componentsOf(alarm.trigger) repeats:NO];
            addRequest(requestId(key, alarm.kind == med::AlarmKind::Before ? @"before" : @"after"),
                       med::alarmTitle(alarm).toNSString(), med::alarmBody(alarm).toNSString(), trigger, info, true);
            ++count;
        }

        // "The box is running low", at 10:00 on the day it gets low.
        for (const med::Medication &m : medications) {
            const med::Supply supply = med::supplyOf(m, now.date());
            if (!supply.lowOn.isValid())
                continue;
            QDateTime at(supply.lowOn, QTime(med::kRefillAlertHour, 0));
            if (at <= now)
                at = QDateTime(now.time() < QTime(med::kRefillAlertHour, 0) ? now.date() : now.date().addDays(1),
                               QTime(med::kRefillAlertHour, 0));
            med::Medication projected = m;
            projected.stock = std::max(0.0, m.stock - supply.perDay * now.date().daysTo(at.date()));
            UNCalendarNotificationTrigger *trigger =
                [UNCalendarNotificationTrigger triggerWithDateMatchingComponents:componentsOf(at) repeats:NO];
            addRequest([NSString stringWithFormat:@"refill|%@", m.id.toNSString()],
                       med::refillTitle(projected).toNSString(),
                       med::refillBody(projected, med::supplyOf(projected, at.date())).toNSString(), trigger, nil, false);
        }
    }

    void setTaken(const QString &doseKey, bool taken) override
    {
        NSString *key = doseKey.toNSString();
        storeTaken(key, taken);
        if (taken) {
            [UNUserNotificationCenter.currentNotificationCenter removePendingNotificationRequestsWithIdentifiers:@[
                requestId(key, @"before"), requestId(key, @"after"), requestId(key, @"snooze")
            ]];
        } else {
            setSchedule(m_medications); // bring its alarms back
        }
    }

    QSet<QString> takenFromSystem() const override
    {
        QSet<QString> keys;
        for (NSString *key in [NSUserDefaults.standardUserDefaults stringArrayForKey:kTakenDefaultsKey] ?: @[])
            keys.insert(QString::fromNSString(key));
        return keys;
    }

    void testAlarm(int seconds) override
    {
        UNTimeIntervalNotificationTrigger *trigger =
            [UNTimeIntervalNotificationTrigger triggerWithTimeInterval:std::max(1, seconds) repeats:NO];
        addRequest(@"test", @"تجربة المنبه", @"لو سامع الصوت وشايف الرسالة دي يبقى المنبه شغال.", trigger, nil, false);
    }

    bool shareText(const QString &text) override
    {
        UIViewController *top = topViewController();
        if (!top)
            return AlarmPlatform::shareText(text);
        UIActivityViewController *sheet = [[UIActivityViewController alloc] initWithActivityItems:@[text.toNSString()]
                                                                            applicationActivities:nil];
        if (sheet.popoverPresentationController) { // iPad
            sheet.popoverPresentationController.sourceView = top.view;
            sheet.popoverPresentationController.sourceRect =
                CGRectMake(CGRectGetMidX(top.view.bounds), CGRectGetMidY(top.view.bounds), 0, 0);
        }
        [top presentViewController:sheet animated:YES completion:nil];
        return true;
    }

    bool isMobile() const override { return true; }
    bool notificationsAllowed() const override { return m_allowed || !m_statusKnown; }

    void requestNotificationPermission() override
    {
        if (!m_statusKnown)
            return; // still asking at startup
        NSURL *settings = [NSURL URLWithString:UIApplicationOpenSettingsURLString];
        [UIApplication.sharedApplication openURL:settings options:@{} completionHandler:nil];
    }

private:
    void updateAuthorization()
    {
        QPointer<IosAlarms> guard(this);
        [UNUserNotificationCenter.currentNotificationCenter
            getNotificationSettingsWithCompletionHandler:^(UNNotificationSettings *settings) {
                const bool allowed = settings.authorizationStatus == UNAuthorizationStatusAuthorized
                                  || settings.authorizationStatus == UNAuthorizationStatusProvisional;
                QMetaObject::invokeMethod(qApp, [guard, allowed] {
                    if (!guard)
                        return;
                    guard->m_allowed = allowed;
                    guard->m_statusKnown = true;
                    emit guard->statusChanged();
                }, Qt::QueuedConnection);
            }];
    }

    IsTaken m_isTaken;
    QList<med::Medication> m_medications;
    bool m_allowed = false;
    bool m_statusKnown = false;
};

} // namespace

std::unique_ptr<AlarmPlatform> createAlarmPlatform(AlarmPlatform::IsTaken isTaken)
{
    return std::make_unique<IosAlarms>(std::move(isTaken));
}
