package com.medreminder.app;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.graphics.drawable.Icon;
import android.media.AudioAttributes;
import android.media.RingtoneManager;
import android.net.Uri;

import org.json.JSONObject;

/** Builds the alarm notification: alarm sound, vibration, and a "أخدته" button. */
final class Notifier {
    // A channel's sound can't change after it's created; bump the id to change it.
    static final String CHANNEL_ID = "dose_alarms_v1";
    static final String REFILL_CHANNEL_ID = "refill_v1";
    private static final int COLOR = 0xFF127A4A;
    private static final int TEST_NOTIFICATION_ID = 7777;
    private static final int REFILL_NOTIFICATION_BASE = 9000;

    private Notifier() {}

    static void ensureChannel(Context c) {
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        if (nm.getNotificationChannel(CHANNEL_ID) != null)
            return;

        NotificationChannel channel = new NotificationChannel(CHANNEL_ID, "منبهات الدوا",
                NotificationManager.IMPORTANCE_HIGH);
        channel.setDescription("بترن قبل ميعاد الدوا وبعده");
        Uri sound = RingtoneManager.getDefaultUri(RingtoneManager.TYPE_ALARM);
        if (sound == null)
            sound = RingtoneManager.getDefaultUri(RingtoneManager.TYPE_NOTIFICATION);
        channel.setSound(sound, new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_ALARM)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build());
        channel.enableVibration(true);
        channel.setVibrationPattern(new long[] {0, 700, 400, 700, 400, 700});
        channel.setLockscreenVisibility(Notification.VISIBILITY_PUBLIC);
        nm.createNotificationChannel(channel);

        // Refill reminders: a normal notification, not an alarm.
        NotificationChannel refill = new NotificationChannel(REFILL_CHANNEL_ID, "تذكير العلبة",
                NotificationManager.IMPORTANCE_DEFAULT);
        refill.setDescription("لما الدوا يقرّب يخلص من العلبة");
        nm.createNotificationChannel(refill);
    }

    static PendingIntent openAppIntent(Context c) {
        Intent launch = c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());
        if (launch == null)
            launch = new Intent();
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        return PendingIntent.getActivity(c, 1, launch,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    static int notificationId(String doseKey) {
        return doseKey.hashCode();
    }

    static void showDose(Context c, JSONObject slot, int kind, String doseKey, long doseMillis) {
        String name = slot.optString("name");
        String dosage = slot.optString("dosage");
        String notes = slot.optString("notes");
        String time = AlarmStore.time12(doseMillis);

        // Same wording as alarmTitle()/alarmBody() in src/core/schedule.cpp.
        String title;
        String body;
        if (kind == AlarmScheduling.KIND_BEFORE) {
            title = "ميعاد " + name + " كمان " + AlarmStore.BEFORE_MINUTES + " دقايق";
            body = (dosage.isEmpty() ? "" : dosage + " - ") + "الساعة " + time;
        } else if (kind == AlarmScheduling.KIND_SNOOZE) {
            title = "تذكير: " + name;
            body = "ميعاده كان الساعة " + time + ". دوس «أخدته» لما تاخده.";
        } else {
            title = "أخدت " + name + "؟";
            body = "ميعاده كان الساعة " + time + ". لو أخدته دوس «أخدته».";
        }
        if (!notes.isEmpty())
            body += "\n" + notes;

        Intent take = new Intent(c, ActionReceiver.class);
        take.setAction(ActionReceiver.ACTION_TAKEN);
        take.putExtra(ActionReceiver.EXTRA_DOSE_KEY, doseKey);
        PendingIntent takePi = PendingIntent.getBroadcast(c, notificationId(doseKey), take,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        Intent snooze = new Intent(c, ActionReceiver.class);
        snooze.setAction(ActionReceiver.ACTION_SNOOZE);
        snooze.putExtra(ActionReceiver.EXTRA_DOSE_KEY, doseKey);
        snooze.putExtra(AlarmScheduling.EXTRA_SLOT, slot.optString("id"));
        snooze.putExtra(AlarmScheduling.EXTRA_DOSE_MILLIS, doseMillis);
        PendingIntent snoozePi = PendingIntent.getBroadcast(c, notificationId(doseKey) + 1, snooze,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        Icon icon = Icon.createWithResource(c, smallIcon(c));
        Notification notification = builder(c, title, body)
                .addAction(new Notification.Action.Builder(icon, "أخدته", takePi).build())
                .addAction(new Notification.Action.Builder(icon,
                        "أجّل " + AlarmStore.SNOOZE_MINUTES + " دقايق", snoozePi).build())
                .build();
        // Keep ringing until the user touches the notification, like an alarm clock.
        notification.flags |= Notification.FLAG_INSISTENT;

        // Same id for the "before" and "after" alarm of a dose: the second replaces the first.
        c.getSystemService(NotificationManager.class).notify(notificationId(doseKey), notification);
    }

    static void showTest(Context c) {
        Notification notification = builder(c, "تجربة المنبه",
                "لو سامع الصوت وشايف الرسالة دي يبقى المنبه شغال.").build();
        notification.flags |= Notification.FLAG_INSISTENT;
        c.getSystemService(NotificationManager.class).notify(TEST_NOTIFICATION_ID, notification);
    }

    static void showRefill(Context c, String title, String body) {
        ensureChannel(c);
        Notification notification = new Notification.Builder(c, REFILL_CHANNEL_ID)
                .setSmallIcon(smallIcon(c))
                .setColor(COLOR)
                .setContentTitle(title)
                .setContentText(body)
                .setStyle(new Notification.BigTextStyle().bigText(body))
                .setAutoCancel(true)
                .setContentIntent(openAppIntent(c))
                .build();
        c.getSystemService(NotificationManager.class)
                .notify(REFILL_NOTIFICATION_BASE + (title == null ? 0 : (title.hashCode() & 0xFFF)), notification);
    }

    static void cancel(Context c, String doseKey) {
        c.getSystemService(NotificationManager.class).cancel(notificationId(doseKey));
    }

    private static Notification.Builder builder(Context c, String title, String body) {
        ensureChannel(c);
        return new Notification.Builder(c, CHANNEL_ID)
                .setSmallIcon(smallIcon(c))
                .setColor(COLOR)
                .setContentTitle(title)
                .setContentText(body)
                .setStyle(new Notification.BigTextStyle().bigText(body))
                .setCategory(Notification.CATEGORY_ALARM)
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .setShowWhen(true)
                .setAutoCancel(true)
                .setContentIntent(openAppIntent(c));
    }

    private static int smallIcon(Context c) {
        int id = c.getResources().getIdentifier("ic_stat_pill", "drawable", c.getPackageName());
        return id != 0 ? id : android.R.drawable.ic_lock_idle_alarm;
    }
}
