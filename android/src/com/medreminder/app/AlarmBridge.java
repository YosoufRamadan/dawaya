package com.medreminder.app;

import android.Manifest;
import android.app.Activity;
import android.app.AlarmManager;
import android.app.NotificationManager;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.PowerManager;
import android.provider.Settings;
import android.util.Log;

import org.json.JSONArray;
import org.json.JSONException;

/** Called from C++ (src/platform/androidalarms.cpp) through JNI. */
public final class AlarmBridge {
    private static final String TAG = "MedReminder";
    private static final int NOTIFICATION_PERMISSION_REQUEST = 41;

    private AlarmBridge() {}

    /**
     * Replaces all alarms with the given slots (JSON array, see AlarmStore.slots)
     * and the refill reminders (see AlarmStore.refills).
     */
    public static void setSchedule(Context c, String slotsJson, String refillsJson) {
        JSONArray next;
        JSONArray refills;
        try {
            next = new JSONArray(slotsJson);
            refills = new JSONArray(refillsJson);
        } catch (JSONException e) {
            Log.e(TAG, "Bad schedule JSON", e);
            return;
        }
        Notifier.ensureChannel(c);
        AlarmScheduling.cancelAll(c, AlarmStore.slots(c));
        AlarmStore.saveSlots(c, next);
        AlarmScheduling.rescheduleAll(c);
        AlarmScheduling.setRefills(c, refills);
    }

    public static void setTaken(Context c, String doseKey, boolean taken) {
        AlarmStore.setTaken(c, doseKey, taken);
        if (taken)
            Notifier.cancel(c, doseKey);
    }

    /** Doses marked taken from notifications, as a JSON array of dose keys. */
    public static String takenKeys(Context c) {
        return new JSONArray(AlarmStore.taken(c)).toString();
    }

    /** Opens the share sheet (WhatsApp, Messenger, ...) with a medicine list. */
    public static void shareText(Context c, String text) {
        Intent send = new Intent(Intent.ACTION_SEND);
        send.setType("text/plain");
        send.putExtra(Intent.EXTRA_TEXT, text);
        start(c, Intent.createChooser(send, "شارك القايمة"));
    }

    /**
     * A list that came into the app, returned once; empty if none. Either text shared with
     * "Share -> دوايا", or a list's link: "dawaya://import?l=..." from the link page, or the
     * https link itself. The C++ side finds the list's code in whatever this returns.
     */
    public static String takeIncomingText(Context c) {
        if (!(c instanceof Activity))
            return "";
        Intent intent = ((Activity) c).getIntent();
        if (intent == null)
            return "";
        String text = null;
        if (Intent.ACTION_SEND.equals(intent.getAction())) {
            text = intent.getStringExtra(Intent.EXTRA_TEXT);
            intent.removeExtra(Intent.EXTRA_TEXT);
        } else if (Intent.ACTION_VIEW.equals(intent.getAction()) && intent.getData() != null) {
            Uri link = intent.getData();
            text = "dawaya".equals(link.getScheme()) ? link.getQueryParameter("l") : link.toString();
            intent.setData(null);
        } else {
            return "";
        }
        intent.setAction(Intent.ACTION_MAIN); // handled: don't import it twice
        return text == null ? "" : text;
    }

    public static void testAlarm(Context c, int seconds) {
        AlarmScheduling.scheduleTest(c, seconds);
    }

    public static boolean notificationsAllowed(Context c) {
        if (Build.VERSION.SDK_INT >= 33
                && c.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
            return false;
        return c.getSystemService(NotificationManager.class).areNotificationsEnabled();
    }

    /** Asks once with the system dialog; after that, opens the app's notification settings. */
    public static void requestNotificationPermission(Context c) {
        boolean canAsk = Build.VERSION.SDK_INT >= 33 && c instanceof Activity
                && c.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED;
        if (canAsk && (!AlarmStore.askedNotifications(c)
                || ((Activity) c).shouldShowRequestPermissionRationale(Manifest.permission.POST_NOTIFICATIONS))) {
            AlarmStore.setAskedNotifications(c);
            final Activity activity = (Activity) c;
            activity.runOnUiThread(() -> activity.requestPermissions(
                    new String[] {Manifest.permission.POST_NOTIFICATIONS}, NOTIFICATION_PERMISSION_REQUEST));
            return;
        }
        Intent intent = new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS);
        intent.putExtra(Settings.EXTRA_APP_PACKAGE, c.getPackageName());
        start(c, intent);
    }

    public static boolean exactAlarmsAllowed(Context c) {
        if (Build.VERSION.SDK_INT < 31)
            return true;
        return ((AlarmManager) c.getSystemService(Context.ALARM_SERVICE)).canScheduleExactAlarms();
    }

    public static void openExactAlarmSettings(Context c) {
        if (Build.VERSION.SDK_INT < 31)
            return;
        start(c, new Intent(Settings.ACTION_REQUEST_SCHEDULE_EXACT_ALARM, Uri.parse("package:" + c.getPackageName())));
    }

    public static boolean batteryUnrestricted(Context c) {
        PowerManager pm = (PowerManager) c.getSystemService(Context.POWER_SERVICE);
        return pm.isIgnoringBatteryOptimizations(c.getPackageName());
    }

    public static void openBatterySettings(Context c) {
        Intent details = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + c.getPackageName()));
        if (!start(c, new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS)))
            start(c, details);
    }

    private static boolean start(Context c, Intent intent) {
        if (!(c instanceof Activity))
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            c.startActivity(intent);
            return true;
        } catch (Exception e) {
            Log.w(TAG, "Could not open settings: " + intent.getAction(), e);
            return false;
        }
    }
}
