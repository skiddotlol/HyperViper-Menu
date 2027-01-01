@echo off
setlocal
title HyperViper Menu build
cd /d "%~dp0"
set "LIB=libhyperviper-menu.so"
set "ZIP=%USERPROFILE%\Downloads\HyperViper-Menu.zip"
set "NDK=%ANDROID_NDK_HOME%"
if not defined NDK set "NDK=%USERPROFILE%\android-ndk-r29"
set "NDK=%NDK:\=/%"

if not exist "%NDK%/build/cmake/android.toolchain.cmake" (
    echo Android NDK not found in %NDK%
    goto stopped
)
where cmake >nul 2>nul || (echo CMake isn't installed or isn't on PATH. & goto stopped)
where ninja >nul 2>nul || (echo Ninja isn't installed or isn't on PATH. & goto stopped)

if exist "build\%LIB%" del "build\%LIB%"
if exist "%ZIP%" del "%ZIP%"
if exist "%ZIP%" (echo Can't replace %ZIP%. Close any program that has it open. & goto stopped)

echo Building...
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=%NDK%/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-29 -DANDROID_STL=c++_static >build-setup.log 2>&1
if errorlevel 1 (type build-setup.log & goto failed)
del build-setup.log
cmake --build build --target hyperviper-menu
if errorlevel 1 goto failed

"%SystemRoot%\System32\tar.exe" -a -c -f "%ZIP%" -C build "%LIB%" -C ../scripts/headset run.sh update.sh load.js -C ../.. LICENSE CMakeLists.txt src
if errorlevel 1 goto failed

echo.
echo DONE: %ZIP%
echo.
choice /c YN /m "Upload it to Gofile? Anyone with the link can download it"
if errorlevel 2 goto finished
echo Uploading...
"%SystemRoot%\System32\curl.exe" -sS --max-time 120 -F "file=@%ZIP%" https://upload.gofile.io/uploadfile -o build\upload.json
if errorlevel 1 (echo Upload failed. The zip is still there, so you can upload it yourself. & goto finished)
powershell -NoProfile -Command "$r = Get-Content build\upload.json -Raw | ConvertFrom-Json; if ($r.status -eq 'ok') { Set-Clipboard $r.data.downloadPage; 'Link (copied): ' + $r.data.downloadPage } else { 'Upload failed: ' + $r.status }"

:finished
echo.
pause
exit /b 0

:failed
echo.
echo BUILD FAILED. Look for the first line above that says "error:". It shows the file and line.
:stopped
echo.
pause
exit /b 1
