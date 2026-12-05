package com.medreminder.app;

import android.content.Intent;

import org.qtproject.qt.android.bindings.QtActivity;

/**
 * The app's screen. Only adds one thing to Qt's activity: when a list is shared into the
 * app while it is already open, keep the new intent so AlarmBridge.takeIncomingText sees it.
 */
public class MainActivity extends QtActivity {
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
    }
}
