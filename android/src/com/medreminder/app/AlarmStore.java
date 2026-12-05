package com.medreminder.app;

import android.content.Context;
import android.content.SharedPreferences;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.text.SimpleDateFormat;
import java.util.Calendar;
import java.util.Collections;
import java.util.Date;
import java.util.HashSet;
import java.util.Iterator;
import java.util.Locale;
import java.util.Set;

/**
 * What the Android side remembers between alarms: the dose slots sent by the C++ app,
 * and the doses marked "taken" from a notification.
 */
final class AlarmStore {
    // Same numbers as kBeforeMinutes / kAfterMinutes in src/core/schedule.h.
    static final int BEFORE_MINUTES = 5;
    static final int AFTER_MINUTES = 5;
    static final int SNOOZE_MINUTES = 10; // kSnoozeMinutes
    static final int KEEP_TAKEN_DAYS = 14;

    private static final String PREFS = "med_alarms";
    private static final String KEY_SLOTS = "slots";
    private static final String KEY_TAKEN = "taken";
    private static final String KEY_REFILLS = "refills";
    private static final String KEY_ASKED_NOTIFICATIONS = "askedNotifications";

    private AlarmStore() {}

    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    /** Slots: [{id, medId, name, dosage, notes, hour, minute, days}], one per medicine time. */
    static JSONArray slots(Context c) {
        try {
            return new JSONArray(prefs(c).getString(KEY_SLOTS, "[]"));
        } catch (JSONException e) {
            return new JSONArray();
        }
    }

    static void saveSlots(Context c, JSONArray slots) {
        prefs(c).edit().putString(KEY_SLOTS, slots.toString()).commit();
    }

    /** Refill reminders: [{medId, title, body, at}] with "at" in milliseconds. */
    static JSONArray refills(Context c) {
        try {
            return new JSONArray(prefs(c).getString(KEY_REFILLS, "[]"));
        } catch (JSONException e) {
            return new JSONArray();
        }
    }

    static void saveRefills(Context c, JSONArray refills) {
        prefs(c).edit().putString(KEY_REFILLS, refills.toString()).commit();
    }

    static JSONObject findSlot(Context c, String slotId) {
        JSONArray all = slots(c);
        for (int i = 0; i < all.length(); i++) {
            JSONObject slot = all.optJSONObject(i);
            if (slot != null && slotId.equals(slot.optString("id")))
                return slot;
        }
        return null;
    }

    static Set<String> taken(Context c) {
        return new HashSet<>(prefs(c).getStringSet(KEY_TAKEN, Collections.<String>emptySet()));
    }

    static boolean isTaken(Context c, String doseKey) {
        return taken(c).contains(doseKey);
    }

    static void setTaken(Context c, String doseKey, boolean taken) {
        Set<String> set = taken(c);
        if (taken)
            set.add(doseKey);
        else
            set.remove(doseKey);
        pruneOld(set);
        prefs(c).edit().putStringSet(KEY_TAKEN, set).commit();
    }

    static boolean askedNotifications(Context c) {
        return prefs(c).getBoolean(KEY_ASKED_NOTIFICATIONS, false);
    }

    static void setAskedNotifications(Context c) {
        prefs(c).edit().putBoolean(KEY_ASKED_NOTIFICATIONS, true).apply();
    }

    private static void pruneOld(Set<String> keys) {
        Calendar oldest = Calendar.getInstance();
        oldest.add(Calendar.DAY_OF_MONTH, -KEEP_TAKEN_DAYS);
        String oldestDate = dateText(oldest.getTimeInMillis());
        Iterator<String> it = keys.iterator();
        while (it.hasNext()) {
            String[] parts = it.next().split("\\|");
            if (parts.length < 3 || parts[1].compareTo(oldestDate) < 0)
                it.remove();
        }
    }

    static String dateText(long millis) {
        return new SimpleDateFormat("yyyy-MM-dd", Locale.US).format(new Date(millis));
    }

    static String timeText(long millis) {
        return new SimpleDateFormat("HH:mm", Locale.US).format(new Date(millis));
    }

    /** "medId|yyyy-MM-dd|HH:mm", the same as doseKey() in src/core/schedule.cpp. */
    static String doseKey(String medId, long doseMillis) {
        return medId + "|" + dateText(doseMillis) + "|" + timeText(doseMillis);
    }

    /** 20:05 -> "8:05 م", the same as ar::time12(). */
    static String time12(long millis) {
        Calendar cal = Calendar.getInstance();
        cal.setTimeInMillis(millis);
        int hour = cal.get(Calendar.HOUR_OF_DAY);
        int minute = cal.get(Calendar.MINUTE);
        int hour12 = hour % 12 == 0 ? 12 : hour % 12;
        return String.format(Locale.US, "%d:%02d %s", hour12, minute, hour < 12 ? "ص" : "م");
    }
}
