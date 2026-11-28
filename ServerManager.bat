@echo off
setlocal
cd /d "%~dp0"

set "URL=http://127.0.0.1:9090"

set "PYEXE=python"
set "PYWEXE=pythonw"
if exist "C:\Program Files\Python315\python.exe" (
    set "PYEXE=C:\Program Files\Python315\python.exe"
    set "PYWEXE=C:\Program Files\Python315\pythonw.exe"
)

if /I "%~1"=="--restart" goto :do_restart

"%PYEXE%" -c "import json, urllib.request, sys; from tools.server_manager.server import MANAGER_BUILD; d = json.loads(urllib.request.urlopen('http://127.0.0.1:9090/api/status', timeout=1.5).read()); sys.exit(0 if d.get('manager_build') == MANAGER_BUILD else 2)" >nul 2>&1
if errorlevel 2 goto :do_restart
if errorlevel 1 goto :do_start
goto :open_ui

:do_restart
powershell -NoProfile -Command "Get-CimInstance Win32_Process | Where-Object { $_.Name -like 'python*' -and $_.CommandLine -like '*tools.server_manager*' } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }" >nul 2>&1
timeout /t 1 /nobreak >nul

:do_start
start "" "%PYWEXE%" -m tools.server_manager
powershell -NoProfile -Command "for($i=0;$i -lt 40;$i++){$t=New-Object Net.Sockets.TcpClient;try{$t.Connect('127.0.0.1',9090);$t.Close();exit 0}catch{Start-Sleep -Milliseconds 150}};exit 1" >nul 2>&1

:open_ui
if exist "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" (
    start "" "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" --app=%URL% --window-size=1280,840
) else if exist "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" (
    start "" "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" --app=%URL% --window-size=1280,840
) else (
    start "" "%URL%"
)
