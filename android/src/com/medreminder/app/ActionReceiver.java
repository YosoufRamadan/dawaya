package com.medreminder.app;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** The "أخدته" button on the notification: marks the dose taken so the "after" alarm stays quiet. */
public class ActionReceiver extends BroadcastReceiver {
    static final String ACTION_TAKEN = "com.medreminder.app.TAKEN";
    static final String ACTION_SNOOZE = "com.medreminder.app.SNOOZE";
    static final String EXTRA_DOSE_KEY = "doseKey";

    @Override
    public void onReceive(Context c, Intent intent) {
        String doseKey = intent.getStringExtra(EXTRA_DOSE_KEY);
        if (doseKey == null)
            return;
        Notifier.cancel(c, doseKey);
        if (ACTION_SNOOZE.equals(intent.getAction())) {
            AlarmScheduling.scheduleSnooze(c, intent.getStringExtra(AlarmScheduling.EXTRA_SLOT),
                    intent.getLongExtra(AlarmScheduling.EXTRA_DOSE_MILLIS, 0), doseKey);
            return;
        }
        AlarmStore.setTaken(c, doseKey, true);
    }
}
