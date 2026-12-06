#!/bin/bash
# Records دوايا running on an Android emulator (used by .github/workflows/demo.yml):
#   1. the app shows its screens by itself ("--tour"),
#   2. the real "5 minutes before" alarm rings for two medicines,
#   3. «أخدته» is pressed on the notification of one of them (مضاد حيوي),
#   3b. a shared list's link opens the app, which adds the list by itself,
#   4. 10 minutes later the "after" alarm must ring only for the other one (فيتامين سي).
# Saves screenshots, two videos, and results.txt (PASS/FAIL per check) in <output dir>.
#
# Usage: scripts/demo-android.sh <app.apk> <output dir>     (an emulator must be running)
set -u
APK=$1
OUT=$2
PKG=com.medreminder.app
mkdir -p "$OUT"

n=0
shot() {
    n=$((n + 1))
    adb exec-out screencap -p > "$OUT/android-$(printf %02d $n)-$1.png"
    echo "screenshot: $1"
}
result() { echo "$1" | tee -a "$OUT/results.txt"; }
notifications() { adb shell dumpsys notification --noredact 2>/dev/null; }

# Waits until a notification whose text contains $1 is showing (at most $2 seconds).
wait_for_notification() {
    local waited=0
    until notifications | grep -a -q -- "$1"; do
        sleep 3
        waited=$((waited + 3))
        [ $waited -ge "$2" ] && return 1
    done
    return 0
}

# Prints the screen position of the «أخدته» button inside the notification that mentions $1,
# or of that notification's expand arrow when its buttons are hidden ("expand x y").
find_taken_button() {
    adb shell uiautomator dump /sdcard/ui.xml > /dev/null 2>&1
    adb pull /sdcard/ui.xml "$OUT/ui-$n.xml" > /dev/null 2>&1
    python3 - "$OUT/ui-$n.xml" "$1" <<'EOF'
import re, sys, xml.etree.ElementTree as ET
root = ET.parse(sys.argv[1]).getroot()
parent = {c: p for p in root.iter() for c in p}
def center(node):
    x1, y1, x2, y2 = map(int, re.findall(r"\d+", node.get("bounds", "")))
    return (x1 + x2) // 2, (y1 + y2) // 2
def label(node):
    return (node.get("text") or "") + " " + (node.get("content-desc") or "")
for node in root.iter():
    if sys.argv[2] not in label(node):
        continue
    group = node
    while group in parent:                      # the smallest box that also holds buttons
        group = parent[group]
        buttons = [b for b in group.iter() if "أخدته" in label(b) and b.get("clickable") == "true"]
        if buttons:
            print("tap %d %d" % center(buttons[0]))
            sys.exit()
        arrows = [b for b in group.iter() if (b.get("resource-id") or "").endswith("expand_button")]
        if arrows:
            print("expand %d %d" % center(arrows[0]))
            sys.exit()
EOF
}

# Start the app with the tour. In its first minutes a new emulator still changes system settings
# (Google services, overlays); Android then rebuilds the app's screen, which makes Qt restart the
# app without the tour. So check the app stays the same process for 40 seconds, else start again.
start_tour() {
    local attempt pid t
    for attempt in 1 2 3 4; do
        adb shell am force-stop $PKG
        adb shell am start -n $PKG/.MainActivity --es applicationArguments "--tour" > /dev/null
        # Screenshots of the tour (30 seconds) while waiting.
        ( for i in $(seq -w 1 11); do adb exec-out screencap -p > "$OUT/android-00-tour-$i.png"; sleep 3; done ) &
        sleep 4
        pid=$(adb shell pidof $PKG | tr -d '\r')
        for t in 1 2 3 4 5 6 7 8; do
            sleep 5
            [ -n "$pid" ] && [ "$(adb shell pidof $PKG | tr -d '\r')" = "$pid" ] || break
            [ $t = 8 ] && return 0
        done
        echo "Android restarted the app while it was starting (try $attempt)"
    done
    return 1
}

until [ "$(adb shell getprop sys.boot_completed | tr -d '\r')" = 1 ]; do sleep 2; done
sleep 120   # let the new emulator finish its first-boot work

adb install -r -g "$APK" || { result "FAIL: install"; exit 1; }   # -g: notification permission
adb shell dumpsys deviceidle whitelist +$PKG > /dev/null             # like "battery: no restrictions"
adb shell settings put global heads_up_notifications_enabled 1

# Part 1: the tour and the first alarm (one video, at most 3 minutes).
adb shell screenrecord --bit-rate 6000000 --time-limit 180 /sdcard/part1.mp4 &
REC1=$!
sleep 1
start_tour || result "FAIL: Android kept restarting the app while it was starting"

if wait_for_notification "ميعاد مضاد حيوي" 200; then
    result "PASS: the 5-minutes-before alarm rang (مضاد حيوي)"
    FIRST=$(date +%s)
else
    result "FAIL: no 5-minutes-before alarm within 200 seconds"
    FIRST=$(date +%s)
fi
wait_for_notification "ميعاد فيتامين سي" 20 && result "PASS: the 5-minutes-before alarm rang (فيتامين سي)"
sleep 2
shot "alarm-before-popup"
adb shell cmd statusbar expand-notifications
sleep 3
shot "alarm-before-list"

TAPPED=no
for attempt in 1 2 3; do
    read -r what x y <<< "$(find_taken_button "مضاد حيوي")"
    if [ "${what:-}" = tap ]; then
        adb shell input tap "$x" "$y"
        TAPPED=yes
        break
    elif [ "${what:-}" = expand ]; then
        adb shell input tap "$x" "$y"
        sleep 2
    else
        sleep 2
    fi
done
sleep 3
shot "after-pressing-taken"
if [ $TAPPED = yes ] && ! notifications | grep -a -q "ميعاد مضاد حيوي"; then
    result "PASS: «أخدته» on the notification closed it"
else
    result "FAIL: could not press «أخدته» on the مضاد حيوي notification"
fi
adb shell cmd statusbar collapse
sleep 1
adb shell am start -n $PKG/.MainActivity > /dev/null
sleep 4
shot "today-after-taken"
wait $REC1

# Part 1b: a shared list's link opens the app, which adds the list by itself.
adb shell screenrecord --bit-rate 6000000 --time-limit 25 /sdcard/part1b.mp4 &
REC1B=$!
sleep 1
CODE=$(python3 "$(dirname "$0")/demo_list_code.py")
adb shell "am start -a android.intent.action.VIEW -d 'dawaya://import?l=$CODE'" > /dev/null
sleep 5
shot "link-opened-list-added"
wait $REC1B

# Part 2: the "after" alarm, 10 minutes after the first one.
sleep $(( FIRST + 570 - $(date +%s) > 0 ? FIRST + 570 - $(date +%s) : 0 ))
adb shell screenrecord --bit-rate 6000000 --time-limit 100 /sdcard/part2.mp4 &
REC2=$!
if wait_for_notification "أخدت فيتامين سي" 150; then
    result "PASS: the 5-minutes-after alarm rang for فيتامين سي (not taken)"
else
    result "FAIL: no 5-minutes-after alarm for فيتامين سي"
fi
sleep 20   # give مضاد حيوي's "after" alarm the chance to (wrongly) ring too
if notifications | grep -a -q "أخدت مضاد حيوي"; then
    result "FAIL: the after alarm rang for مضاد حيوي even though it was taken"
else
    result "PASS: no after alarm for مضاد حيوي (taken)"
fi
shot "alarm-after-popup"
adb shell cmd statusbar expand-notifications
sleep 3
shot "alarm-after-list"
adb shell cmd statusbar collapse
wait $REC2

adb pull /sdcard/part1.mp4 "$OUT/android-video-1-screens-and-alarm.mp4"
adb pull /sdcard/part1b.mp4 "$OUT/android-video-2-shared-link.mp4"
adb pull /sdcard/part2.mp4 "$OUT/android-video-3-after-alarm.mp4"
adb logcat -d > "$OUT/logcat.txt"
rm -f "$OUT"/ui-*.xml
echo
cat "$OUT/results.txt"
! grep -q FAIL "$OUT/results.txt"
