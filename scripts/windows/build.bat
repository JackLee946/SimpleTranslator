@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvarsall.bat" x64 || exit /b 1
set QTDIR=D:\Qt\Qt5.14.2\5.14.2\msvc2017_64
set PATH=%QTDIR%\bin;%PATH%
set PROJECT_ROOT=%~dp0..\..
cd /d "%PROJECT_ROOT%"
if not exist build mkdir build
cd build
qmake ..\SimpleTranslator.pro -spec win32-msvc "CONFIG+=release" || exit /b 1
D:\Qt\Tools\QtCreator\bin\jom\jom.exe || exit /b 1
echo BUILD_OK
