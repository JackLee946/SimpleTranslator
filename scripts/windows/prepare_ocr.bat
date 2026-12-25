@echo off
setlocal
cd /d "%~dp0\..\.."
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts\windows\prepare_ocr.ps1
if errorlevel 1 exit /b 1
echo RapidOcrOnnx models are ready for offline use.
