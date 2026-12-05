@echo off
rem Builds the Android app (.apk) for arm64 phones.
rem The first build downloads Gradle and its libraries, so it takes a few minutes.
setlocal
call "%~dp0env.bat"

set SRC=%~dp0..
set BUILD=%SRC%\build\android

rem Debug build: signed with Android's test key, so it installs on your phone directly.
cmake -S "%SRC%" -B "%BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Debug ^
    -DCMAKE_TOOLCHAIN_FILE="%QT_ANDROID%\lib\cmake\Qt6\qt.toolchain.cmake" ^
    -DQT_HOST_PATH="%QT_DESKTOP%" ^
    -DANDROID_SDK_ROOT="%ANDROID_SDK_ROOT%" ^
    -DANDROID_NDK_ROOT="%ANDROID_NDK_ROOT%" || exit /b 1
cmake --build "%BUILD%" --target apk || exit /b 1

for /r "%BUILD%" %%f in (*.apk) do set APK=%%f
copy /y "%APK%" "%SRC%\build\Dawaya.apk" >nul
echo.
echo Built: %SRC%\build\Dawaya.apk
