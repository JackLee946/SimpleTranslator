@echo off
setlocal
cd /d "%~dp0"
python -m pip install -r requirements-nllb.txt
python nllb_server.py
pause
