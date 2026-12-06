#!/bin/bash
# Records دوايا running on the iPhone simulator (used by .github/workflows/demo.yml):
#   1. the app shows its screens by itself ("--tour"),
#   2. the real "5 minutes before" alarm shows for two medicines,
#   3. 45 seconds later مضاد حيوي is marked taken from today's list ("--take-in-app"),
#   3b. a shared list's link, opened in Safari, opens the app, which adds the list by itself,
#   4. 10 minutes later the "after" alarm must show only for فيتامين سي.
# Saves screenshots, three videos, and results.txt (PASS/FAIL per check) in <output dir>.
# Buttons the system shows ("Allow" notifications, "Open in دوايا?") are pressed by a small
# UI test in scripts/ios-demo-driver (needs Homebrew for xcodegen).
#
# Usage: scripts/demo-ios.sh <MedReminder.app built for the simulator> <output dir>
set -u
APP=$1
OUT=$(mkdir -p "$2" && cd "$2" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
BUNDLE=com.medreminder.app
DRIVER=$HERE/ios-demo-driver
DRIVER_BUILD=$(mktemp -d)

result() { echo "$1" | tee -a "$OUT/results.txt"; }

# Newest iOS (18 or later) iPhone simulator, preferring a "Pro" model.
UDID=$(xcrun simctl list devices available -j | python3 -c '
import json, re, sys
best = None
for runtime, devices in json.load(sys.stdin)["devices"].items():
    m = re.search(r"iOS-(\d+)-(\d+)", runtime)
    if not m or int(m[1]) < 18:
        continue
    for d in devices:
        if not d["name"].startswith("iPhone"):
            continue
        key = (int(m[1]), int(m[2]), "Pro" in d["name"] and "Max" not in d["name"])
        if best is None or key > best[0]:
            best = (key, d["udid"], d["name"], runtime)
if best:
    print(best[1])
    print(best[2], best[3], file=sys.stderr)
')
[ -n "$UDID" ] || { result "FAIL: no iPhone simulator with iOS 18 or later"; exit 1; }

xcrun simctl boot "$UDID"
xcrun simctl bootstatus "$UDID" -b > /dev/null
xcrun simctl install "$UDID" "$APP" || { result "FAIL: install"; exit 1; }

DRIVER_ARGS=(-project "$DRIVER/DemoDriver.xcodeproj" -scheme DemoDriver
              -destination "platform=iOS Simulator,id=$UDID" -derivedDataPath "$DRIVER_BUILD")
build_driver() {
    brew install xcodegen > /dev/null 2>&1 &&
    (cd "$DRIVER" && xcodegen generate --quiet) &&
    xcodebuild build-for-testing "${DRIVER_ARGS[@]}" > "$OUT/driver-build.log" 2>&1
}
drive() {   # $1: test to run; then NAME=value pairs for its environment
    local test=$1
    shift
    env "$@" xcodebuild test-without-building "${DRIVER_ARGS[@]}" \
        -only-testing:"DemoDriverUITests/DemoDriver/$test" >> "$OUT/driver.log" 2>&1
}

# Open the app once and answer "Allow" to the notification question.
if build_driver && drive testAllowNotifications; then
    echo "notifications allowed"
else
    result "NOTE: could not answer the notification question; it may cover the app (see driver*.log)"
fi

shot() { xcrun simctl io "$UDID" screenshot "$OUT/ios-$1.png" > /dev/null 2>&1; echo "screenshot: $1"; }
# The app and the UI test write lines starting with "dawaya:" to the simulator's log.
# (Read with "log show" each time: "log stream" into a file arrives in late chunks.)
LOG="$OUT/ios-alarms-log.txt"
START_TIME=$(date '+%Y-%m-%d %H:%M:%S')
read_log() {
    xcrun simctl spawn "$UDID" log show --style compact --start "$START_TIME" \
        --predicate 'eventMessage CONTAINS "dawaya:" AND NOT process IN {"log", "testmanagerd"}' \
        > "$LOG.new" 2> /dev/null && mv "$LOG.new" "$LOG"
}
wait_for_alarm() {   # $1 text, $2 seconds
    local end=$(( $(date +%s) + $2 ))
    until read_log; grep -q -- "$1" "$LOG"; do
        [ "$(date +%s)" -ge $end ] && return 1
        sleep 2
    done
}

# Part 1: the tour and the first alarm.
xcrun simctl io "$UDID" recordVideo --codec=h264 --force "$OUT/ios-video-1-screens-and-alarm.mp4" > /dev/null 2>&1 &
REC=$!
sleep 2
xcrun simctl launch "$UDID" "$BUNDLE" --tour --take-in-app
sleep 3
for i in $(seq -w 1 10); do shot "01-tour-$i"; sleep 2; done

if wait_for_alarm "ميعاد مضاد حيوي" 200; then
    shot "02-alarm-before"
    result "PASS: the 5-minutes-before alarm showed (مضاد حيوي)"
else
    result "FAIL: no 5-minutes-before alarm within 200 seconds"
fi
FIRST=$(date +%s)
sleep 2
shot "03-alarm-before-2"
read_log
grep -q "ميعاد فيتامين سي" "$LOG" && result "PASS: the 5-minutes-before alarm showed (فيتامين سي)"
sleep 50   # the app marks مضاد حيوي taken 45 seconds after its alarm
shot "04-today-after-taken"
sleep 3
kill -INT $REC
wait $REC

# Part 1b: a shared list's link, opened in Safari, opens the app, which adds the list by itself.
xcrun simctl io "$UDID" recordVideo --codec=h264 --force "$OUT/ios-video-2-shared-link.mp4" > /dev/null 2>&1 &
REC=$!
sleep 2
CODE=$(python3 "$HERE/demo_list_code.py")
drive testOpenSharedLink "TEST_RUNNER_DEMO_LINK=https://yosouframadan.github.io/dawaya/#$CODE" \
                         "TEST_RUNNER_DEMO_APP_LINK=dawaya://import?l=$CODE" &
DRIVE=$!
( for i in $(seq -w 1 25); do shot "04-link-step-$i" > /dev/null; sleep 4; done ) &
SHOTS=$!
wait_for_alarm "the link page shows the list" 120 && shot "04a-link-page-in-safari"
if wait_for_alarm "the link opened the app" 90; then
    if grep -q "button opened the app" "$LOG"; then
        result "PASS: «ضيفها في دوايا» on the link page in Safari opened دوايا"
    else
        result "NOTE: on the simulator, «ضيفها في دوايا» in Safari did nothing; its dawaya:// address opened دوايا"
    fi
    wait_for_alarm "list was added\|read the app" 25
    sleep 1
    shot "04b-link-opened-list-added"
    grep -q "list was added" "$LOG" && result "PASS: دوايا says the list was added"
else
    result "FAIL: the link in Safari didn't open دوايا (see driver.log and the video)"
fi
wait $DRIVE
kill $SHOTS 2> /dev/null
kill -INT $REC
wait $REC

# Part 2: the "after" alarm, 10 minutes after the first one. دوايا must be in front: it writes
# "dawaya: showing ..." only for alarms that show while it is open.
xcrun simctl launch "$UDID" "$BUNDLE" > /dev/null
sleep $(( FIRST + 570 - $(date +%s) > 0 ? FIRST + 570 - $(date +%s) : 0 ))
xcrun simctl io "$UDID" recordVideo --codec=h264 --force "$OUT/ios-video-3-after-alarm.mp4" > /dev/null 2>&1 &
REC=$!
if wait_for_alarm "أخدت فيتامين سي" 150; then
    shot "05-alarm-after"
    result "PASS: the 5-minutes-after alarm showed for فيتامين سي (not taken)"
else
    result "FAIL: no 5-minutes-after alarm for فيتامين سي"
fi
sleep 20
read_log
if grep -q "أخدت مضاد حيوي" "$LOG"; then
    result "FAIL: the after alarm showed for مضاد حيوي even though it was taken"
else
    result "PASS: no after alarm for مضاد حيوي (taken)"
fi
shot "06-end"
kill -INT $REC
wait $REC
read_log

echo
cat "$OUT/results.txt"
! grep -q FAIL "$OUT/results.txt"
