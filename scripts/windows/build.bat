@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvarsall.bat" x64 || exit /b 1
set QTDIR=C:\devkits\Qt\5.15.2\msvc2019_64
set PATH=%QTDIR%\bin;%PATH%
set MSVC_ROOT=C:\Program Files (x86)\Microsoft Visual Studio\2019\Professional\VC\Tools\MSVC\14.29.30133
set SDK_ROOT=C:\Program Files (x86)\Windows Kits\10
set PATH=%SDK_ROOT%\bin\10.0.26100.0\x64;%PATH%
set INCLUDE=%MSVC_ROOT%\include;%MSVC_ROOT%\atlmfc\include;%SDK_ROOT%\Include\10.0.26100.0\ucrt;%SDK_ROOT%\Include\10.0.26100.0\um;%SDK_ROOT%\Include\10.0.26100.0\shared;%INCLUDE%
set LIB=%MSVC_ROOT%\lib\x64;%MSVC_ROOT%\atlmfc\lib\x64;%SDK_ROOT%\Lib\10.0.26100.0\ucrt\x64;%SDK_ROOT%\Lib\10.0.26100.0\um\x64;%LIB%
set PROJECT_ROOT=%~dp0..\..
if not defined CTRANSLATE2_ROOT set "CTRANSLATE2_ROOT=%PROJECT_ROOT%\deps\ctranslate2"
if not defined SENTENCEPIECE_ROOT set "SENTENCEPIECE_ROOT=%PROJECT_ROOT%\deps\sentencepiece"
cd /d "%PROJECT_ROOT%"
if not exist build mkdir build
if not exist build\scripts\windows mkdir build\scripts\windows
copy /y scripts\windows\ocr.ps1 build\scripts\windows\ocr.ps1 >nul
cd build
qmake ..\SimpleTranslator.pro -spec win32-msvc "CONFIG+=release" || exit /b 1
nmake || exit /b 1
echo BUILD_OK
