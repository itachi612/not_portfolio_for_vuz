@echo off
cd /d "%~dp0"
echo Trusted LAN only. TCP and UDP port 42042.
start "ORBIT LAN server" "%~dp0server.exe" 0.0.0.0 42042
start "" "%~dp0client.exe" 127.0.0.1 42042
