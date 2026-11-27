@echo off
setlocal
cd /d "%~dp0"

set "URL=http://127.0.0.1:9090"

powershell -NoProfile -Command "try { $c = New-Object System.Net.Sockets.TcpClient('127.0.0.1', 9090); $c.Close(); exit 0 } catch { exit 1 }"
if %errorlevel% neq 0 (
    where pythonw >nul 2>&1
    if %errorlevel% equ 0 (
        start "" pythonw -m tools.server_manager
    ) else (
        start "" /min python -m tools.server_manager
    )
    powershell -NoProfile -Command "for($i=0;$i -lt 30;$i++){ try{ $c=New-Object System.Net.Sockets.TcpClient('127.0.0.1',9090); $c.Close(); break } catch{ Start-Sleep -Milliseconds 150 } }"
)

if exist "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" (
    start "" "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" "--app=%URL%"
) else if exist "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" (
    start "" "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" "--app=%URL%"
) else (
    start "" "%URL%"
)
