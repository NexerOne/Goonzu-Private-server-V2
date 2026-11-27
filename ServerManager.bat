@echo off
setlocal
cd /d "%~dp0"

set "URL=http://127.0.0.1:9090"

powershell -NoProfile -Command "$t=New-Object Net.Sockets.TcpClient; try{$t.Connect('127.0.0.1',9090);$t.Close();exit 0}catch{exit 1}" >nul 2>&1
if errorlevel 1 (
    if exist "C:\Program Files\Python315\pythonw.exe" (
        start "" "C:\Program Files\Python315\pythonw.exe" -m tools.server_manager
    ) else (
        start "" pythonw -m tools.server_manager
    )
    powershell -NoProfile -Command "for($i=0;$i -lt 30;$i++){$t=New-Object Net.Sockets.TcpClient;try{$t.Connect('127.0.0.1',9090);$t.Close();exit 0}catch{Start-Sleep -Milliseconds 150}};exit 1" >nul 2>&1
)

if exist "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" (
    start "" "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" --app=%URL% --window-size=1280,840
) else if exist "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" (
    start "" "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" --app=%URL% --window-size=1280,840
) else (
    start "" "%URL%"
)
