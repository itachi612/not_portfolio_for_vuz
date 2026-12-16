@echo off
cd /d "%~dp0"
start "ORBIT local server" "%~dp0server.exe" 127.0.0.1 42042
start "" "%~dp0client.exe" 127.0.0.1 42042
