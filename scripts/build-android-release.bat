@echo off
rem Optimized APK for most Android phones: 64-bit (arm64-v8a) and older 32-bit (armeabi-v7a), Android 9+.
rem Signed with this PC's standard Android test key (~/.android/debug.keystore, public password "android"):
rem fine for installing and sending to people. Google Play needs your own key instead.
setlocal
call "%~dp0env.bat"

set SRC=%~dp0..
set BUILD=%SRC%\build\android-release

set QT_ANDROID_KEYSTORE_PATH=%USERPROFILE%\.android\debug.keystore
set QT_ANDROID_KEYSTORE_ALIAS=androiddebugkey
set QT_ANDROID_KEYSTORE_STORE_PASS=android
set QT_ANDROID_KEYSTORE_KEY_PASS=android

cmake -S "%SRC%" -B "%BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_TOOLCHAIN_FILE="%QT_ANDROID%\lib\cmake\Qt6\qt.toolchain.cmake" ^
    -DQT_HOST_PATH="%QT_DESKTOP%" ^
    -DANDROID_SDK_ROOT="%ANDROID_SDK_ROOT%" ^
    -DANDROID_NDK_ROOT="%ANDROID_NDK_ROOT%" ^
    -DQT_ANDROID_ABIS="armeabi-v7a;arm64-v8a" ^
    -DQT_PATH_ANDROID_ABI_armeabi-v7a="%QT_ROOT%\%QT_VERSION%\android_armv7" ^
    -DQT_PATH_ANDROID_ABI_arm64-v8a="%QT_ANDROID%" ^
    -DQT_ANDROID_SIGN_APK=ON || exit /b 1
cmake --build "%BUILD%" --target apk || exit /b 1

set APK=
for /r "%BUILD%" %%f in (*release-signed.apk) do set APK=%%f
if "%APK%"=="" (
    echo No signed APK found in %BUILD%
    exit /b 1
)
copy /y "%APK%" "%SRC%\build\Dawaya.apk" >nul
echo.
echo Built: %SRC%\build\Dawaya.apk
