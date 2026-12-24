@echo off
setlocal
cd /d "%~dp0\..\.."
python -m pip install -r scripts\requirements-nllb.txt
if errorlevel 1 exit /b %errorlevel%
python scripts\prepare_nllb_model.py
if errorlevel 1 (
    pause
    exit /b 1
)
pause
