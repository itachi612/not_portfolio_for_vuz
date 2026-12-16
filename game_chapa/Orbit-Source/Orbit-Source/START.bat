@echo off
cd /d "%~dp0"
if exist "C:\msys64\ucrt64\bin" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
if exist "%~dp0build\server.exe" (
    start "ORBIT local server" "%~dp0build\server.exe" 127.0.0.1 42042
) else (
    start "ORBIT local server" "%~dp0server.exe" 127.0.0.1 42042
)
if exist "%~dp0build\client.exe" (
    start "" "%~dp0build\client.exe" 127.0.0.1 42042
) else (
    start "" "%~dp0client.exe" 127.0.0.1 42042
)
