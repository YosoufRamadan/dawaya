package com.medreminder.app;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

import org.json.JSONObject;

/** AlarmManager calls this at the alarm time, even when the app is closed. */
public class AlarmReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context c, Intent intent) {
        int kind = intent.getIntExtra(AlarmScheduling.EXTRA_KIND, AlarmScheduling.KIND_BEFORE);
        if (kind == AlarmScheduling.KIND_TEST) {
            Notifier.showTest(c);
            return;
        }
        if (kind == AlarmScheduling.KIND_REFILL) {
            Notifier.showRefill(c, intent.getStringExtra(AlarmScheduling.EXTRA_TITLE),
                    intent.getStringExtra(AlarmScheduling.EXTRA_BODY));
            return;
        }

        String slotId = intent.getStringExtra(AlarmScheduling.EXTRA_SLOT);
        long doseMillis = intent.getLongExtra(AlarmScheduling.EXTRA_DOSE_MILLIS, 0);
        if (slotId == null)
            return;

        JSONObject slot = AlarmStore.findSlot(c, slotId);
        if (slot == null)
            return; // the medicine was deleted, paused, or its time changed

        String doseKey = AlarmStore.doseKey(slot.optString("medId"), doseMillis);
        boolean alreadyTaken = AlarmStore.isTaken(c, doseKey); // e.g. taken early from the app
        if (!alreadyTaken)
            Notifier.showDose(c, slot, kind, doseKey, doseMillis);
        if (kind == AlarmScheduling.KIND_SNOOZE)
            return; // one time only

        // Same alarm on the next selected day.
        long thisTrigger = doseMillis + AlarmScheduling.offsetMinutes(kind) * 60_000L;
        AlarmScheduling.scheduleNext(c, slot, kind, Math.max(System.currentTimeMillis(), thisTrigger) + 1000);
    }
}
