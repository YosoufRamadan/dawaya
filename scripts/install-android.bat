@echo off
rem Installs the app on the phone connected by USB (USB debugging must be on).
setlocal
call "%~dp0env.bat"
adb devices
adb install -r "%~dp0..\build\Dawaya.apk" || exit /b 1
adb shell monkey -p com.medreminder.app -c android.intent.category.LAUNCHER 1 >nul
echo Installed and started.
