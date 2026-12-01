@echo off
setlocal EnableExtensions
title Cuzzi Box Vocal Era Install
cd /d "%~dp0."

set "NAME=Cuzzi Box Vocal Era"
set "SRC=%~dp0%NAME%.vst3"
set "SYSDEST=C:\Program Files\Common Files\VST3"
set "USERDEST=%LOCALAPPDATA%\Programs\Common\VST3"

if not exist "%SRC%" (
  echo Could not find "%NAME%.vst3" next to this installer.
  echo Unzip the folder first, then double-click the installer inside it.
  pause
  exit /b 1
)

REM Already elevated? Install to the standard VST3 folder.
net session >nul 2>&1
if "%errorlevel%"=="0" goto SYSINSTALL

REM Ask for Administrator permission (UAC). On cancel, install for this user only.
echo Requesting permission to install for all apps...
powershell -NoProfile -Command "Start-Process -LiteralPath '%~f0' -Verb RunAs -Wait"
if not errorlevel 1 (
  exit /b 0
)

echo.
echo Permission was declined. Installing for this user only.
echo Some DAWs only look in the system VST3 folder; if the plug-in does not appear,
echo add this folder in your DAW's VST settings:
echo   %USERDEST%
echo.
goto USERINSTALL

:SYSINSTALL
set "DEST=%SYSDEST%"
goto DOCOPY

:USERINSTALL
set "DEST=%USERDEST%"
goto DOCOPY

:DOCOPY
set "TARGET=%DEST%\%NAME%.vst3"
echo Installing to:
echo   %TARGET%
if not exist "%DEST%" mkdir "%DEST%"
if exist "%TARGET%" rd /s /q "%TARGET%"
xcopy /E /I /Y /Q "%SRC%" "%TARGET%" >nul
if errorlevel 1 (
  echo Copy failed. Close your DAW and try again.
  pause
  exit /b 1
)

echo.
echo Done, now rescan plugins in your DAW.
pause
exit /b 0
