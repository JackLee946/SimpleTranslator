@echo off
setlocal
set PROJECT_ROOT=%~dp0..\..
cd /d "%PROJECT_ROOT%"
python -m pip install -r server\requirements-nllb.txt
python server\nllb_server.py
pause
