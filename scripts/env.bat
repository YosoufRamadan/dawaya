@echo off
rem Where the build tools are on this PC. Change these lines if you move the tools.
set QT_ROOT=E:\dev\Qt
set QT_VERSION=6.12.1
set QT_DESKTOP=%QT_ROOT%\%QT_VERSION%\msvc2022_64
set QT_ANDROID=%QT_ROOT%\%QT_VERSION%\android_arm64_v8a
set JAVA_HOME=E:\dev\jdk\jdk-17.0.21.1+2
set ANDROID_SDK_ROOT=E:\dev\android-sdk
set ANDROID_NDK_ROOT=%ANDROID_SDK_ROOT%\ndk\30.0.16248370
set VS_VCVARS=D:\VSC\VC\Auxiliary\Build\vcvars64.bat
set PATH=%QT_ROOT%\Tools\CMake_64\bin;%QT_ROOT%\Tools\Ninja;%JAVA_HOME%\bin;%ANDROID_SDK_ROOT%\platform-tools;%PATH%
