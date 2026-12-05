package com.medreminder.app;

import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.os.Build;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.Calendar;

/** Puts the alarms of every dose slot into AlarmManager, one "before" and one "after" alarm each. */
final class AlarmScheduling {
    static final int KIND_BEFORE = 0;
    static final int KIND_AFTER = 1;
    static final int KIND_TEST = 2;
    static final int KIND_SNOOZE = 3;
    static final int KIND_REFILL = 4;

    static final String ACTION_ALARM = "com.medreminder.app.ALARM";
    static final String EXTRA_SLOT = "slotId";
    static final String EXTRA_KIND = "kind";
    static final String EXTRA_DOSE_MILLIS = "doseMillis";
    static final String EXTRA_TITLE = "title";
    static final String EXTRA_BODY = "body";

    private static final int TEST_REQUEST_CODE = 7777;

    private AlarmScheduling() {}

    static void rescheduleAll(Context c) {
        JSONArray slots = AlarmStore.slots(c);
        long now = System.currentTimeMillis();
        for (int i = 0; i < slots.length(); i++) {
            JSONObject slot = slots.optJSONObject(i);
            if (slot == null)
                continue;
            scheduleNext(c, slot, KIND_BEFORE, now);
            scheduleNext(c, slot, KIND_AFTER, now);
        }
    }

    static void cancelAll(Context c, JSONArray slots) {
        AlarmManager am = (AlarmManager) c.getSystemService(Context.ALARM_SERVICE);
        for (int i = 0; i < slots.length(); i++) {
            JSONObject slot = slots.optJSONObject(i);
            if (slot == null)
                continue;
            for (int kind = KIND_BEFORE; kind <= KIND_AFTER; kind++) {
                PendingIntent pi = pendingIntent(c, slot.optString("id"), kind, 0, PendingIntent.FLAG_NO_CREATE);
                if (pi != null) {
                    am.cancel(pi);
                    pi.cancel();
                }
            }
        }
    }

    /** Schedules the next alarm of this kind that rings after afterMillis (on a selected day). */
    static void scheduleNext(Context c, JSONObject slot, int kind, long afterMillis) {
        long[] next = nextTrigger(slot.optInt("hour"), slot.optInt("minute"), slot.optInt("days", 0x7F),
                                  offsetMinutes(kind), afterMillis, slot.optLong("until", 0));
        if (next == null)
            return;
        PendingIntent pi = pendingIntent(c, slot.optString("id"), kind, next[1], PendingIntent.FLAG_UPDATE_CURRENT);
        setAlarm(c, next[0], pi);
    }

    static int offsetMinutes(int kind) {
        return kind == KIND_BEFORE ? -AlarmStore.BEFORE_MINUTES : AlarmStore.AFTER_MINUTES;
    }

    /**
     * Returns {triggerMillis, doseMillis}, or null if no day is selected.
     * days is a bit mask like the C++ side: bit (Qt day - 1), Monday = bit 0 ... Sunday = bit 6.
     */
    static long[] nextTrigger(int hour, int minute, int days, int offsetMinutes, long afterMillis, long untilMillis) {
        // Start from yesterday: an "after" alarm of a dose at 23:58 rings after midnight.
        for (int d = -1; d <= 8; d++) {
            Calendar dose = Calendar.getInstance();
            dose.setTimeInMillis(afterMillis);
            dose.add(Calendar.DAY_OF_MONTH, d);
            dose.set(Calendar.HOUR_OF_DAY, hour);
            dose.set(Calendar.MINUTE, minute);
            dose.set(Calendar.SECOND, 0);
            dose.set(Calendar.MILLISECOND, 0);
            if (untilMillis > 0 && dose.getTimeInMillis() > untilMillis)
                return null; // the course is over

            int javaDay = dose.get(Calendar.DAY_OF_WEEK); // Sunday = 1 ... Saturday = 7
            int qtDay = javaDay == Calendar.SUNDAY ? 7 : javaDay - 1; // Monday = 1 ... Sunday = 7
            if ((days & (1 << (qtDay - 1))) == 0)
                continue;

            long trigger = dose.getTimeInMillis() + offsetMinutes * 60_000L;
            if (trigger > afterMillis)
                return new long[] {trigger, dose.getTimeInMillis()};
        }
        return null;
    }

    static PendingIntent pendingIntent(Context c, String slotId, int kind, long doseMillis, int flags) {
        Intent intent = new Intent(c, AlarmReceiver.class);
        intent.setAction(ACTION_ALARM);
        intent.putExtra(EXTRA_SLOT, slotId);
        intent.putExtra(EXTRA_KIND, kind);
        intent.putExtra(EXTRA_DOSE_MILLIS, doseMillis);
        return PendingIntent.getBroadcast(c, requestCode(slotId, kind), intent, flags | PendingIntent.FLAG_IMMUTABLE);
    }

    private static int requestCode(String slotId, int kind) {
        return (slotId + "#" + kind).hashCode();
    }

    static void setAlarm(Context c, long triggerMillis, PendingIntent pi) {
        AlarmManager am = (AlarmManager) c.getSystemService(Context.ALARM_SERVICE);
        if (Build.VERSION.SDK_INT >= 31 && !am.canScheduleExactAlarms()) {
            // Without exact-alarm access Android may ring a few minutes late.
            am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, triggerMillis, pi);
            return;
        }
        // Alarm-clock alarms ring on time even with battery saver on.
        am.setAlarmClock(new AlarmManager.AlarmClockInfo(triggerMillis, Notifier.openAppIntent(c)), pi);
    }

    /** "أجّل": ring this dose again in SNOOZE_MINUTES (skipped if it gets taken meanwhile). */
    static void scheduleSnooze(Context c, String slotId, long doseMillis, String doseKey) {
        Intent intent = new Intent(c, AlarmReceiver.class);
        intent.setAction(ACTION_ALARM);
        intent.putExtra(EXTRA_KIND, KIND_SNOOZE);
        intent.putExtra(EXTRA_SLOT, slotId);
        intent.putExtra(EXTRA_DOSE_MILLIS, doseMillis);
        PendingIntent pi = PendingIntent.getBroadcast(c, (doseKey + "#snooze").hashCode(), intent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        setAlarm(c, System.currentTimeMillis() + AlarmStore.SNOOZE_MINUTES * 60_000L, pi);
    }

    private static PendingIntent refillIntent(Context c, JSONObject refill, int flags) {
        Intent intent = new Intent(c, AlarmReceiver.class);
        intent.setAction(ACTION_ALARM);
        intent.putExtra(EXTRA_KIND, KIND_REFILL);
        intent.putExtra(EXTRA_TITLE, refill.optString("title"));
        intent.putExtra(EXTRA_BODY, refill.optString("body"));
        return PendingIntent.getBroadcast(c, (refill.optString("medId") + "#refill").hashCode(), intent,
                flags | PendingIntent.FLAG_IMMUTABLE);
    }

    /** Replaces the "the box is running low" reminders. */
    static void setRefills(Context c, JSONArray next) {
        AlarmManager am = (AlarmManager) c.getSystemService(Context.ALARM_SERVICE);
        JSONArray old = AlarmStore.refills(c);
        for (int i = 0; i < old.length(); i++) {
            JSONObject refill = old.optJSONObject(i);
            if (refill == null)
                continue;
            PendingIntent pi = refillIntent(c, refill, PendingIntent.FLAG_NO_CREATE);
            if (pi != null) {
                am.cancel(pi);
                pi.cancel();
            }
        }
        AlarmStore.saveRefills(c, next);
        rescheduleRefills(c);
    }

    static void rescheduleRefills(Context c) {
        AlarmManager am = (AlarmManager) c.getSystemService(Context.ALARM_SERVICE);
        JSONArray refills = AlarmStore.refills(c);
        long now = System.currentTimeMillis();
        for (int i = 0; i < refills.length(); i++) {
            JSONObject refill = refills.optJSONObject(i);
            if (refill == null || refill.optLong("at") <= now)
                continue;
            // Not urgent to the minute, so a normal alarm is enough.
            am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, refill.optLong("at"),
                    refillIntent(c, refill, PendingIntent.FLAG_UPDATE_CURRENT));
        }
    }

    static void scheduleTest(Context c, int seconds) {
        Intent intent = new Intent(c, AlarmReceiver.class);
        intent.setAction(ACTION_ALARM);
        intent.putExtra(EXTRA_KIND, KIND_TEST);
        PendingIntent pi = PendingIntent.getBroadcast(c, TEST_REQUEST_CODE, intent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        setAlarm(c, System.currentTimeMillis() + seconds * 1000L, pi);
    }
}
