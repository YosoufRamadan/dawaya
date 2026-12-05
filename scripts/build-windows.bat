@echo off
rem Builds the Windows version, runs the tests, and copies the Qt files next to the .exe.
setlocal
call "%~dp0env.bat"
call "%VS_VCVARS%" >nul || exit /b 1

set SRC=%~dp0..
set BUILD=%SRC%\build\windows
set PATH=%QT_DESKTOP%\bin;%PATH%

cmake -S "%SRC%" -B "%BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_DESKTOP%" || exit /b 1
cmake --build "%BUILD%" || exit /b 1
ctest --test-dir "%BUILD%" --output-on-failure || exit /b 1
windeployqt --qmldir "%SRC%\qml" --no-translations "%BUILD%\MedReminder.exe" >nul || exit /b 1

echo.
echo Built: %BUILD%\MedReminder.exe
