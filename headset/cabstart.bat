@echo off
rem cabstart.bat - runs at each start of the jubeat cab's Windows XP.
rem It does 2 things:
rem   1. If the switch file D:\cabfix\remote-on.txt is there, it starts the
rem      remote command tool (see remote\cabsh.c in the repository).
rem   2. If the Sony INZONE headset dongle is plugged in, it makes the headset
rem      the default sound device for this run of Windows. The game plays on
rem      the default device. With no dongle, nothing changes and the cab
rem      plays on its own sound chip.
rem
rem Why a script: a write filter resets C: and the registry at each power off,
rem so the default device must be set again at each start.
rem The script starts from the registry entry "cabstart" under
rem HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Run.
rem
rem RULE: do not play a sound or open the headset device in this script.
rem The game was silent each time a test program did that before the game
rem started. Set the registry values only.
rem
rem To use a different headset: change the USB ID in the "reg query" line and
rem in the :mark part, and change the Playback name. Find both with
rem cabdiag.bat. The Playback name must be equal to the name that
rem Windows shows for the device, letter for letter.

if exist D:\cabfix\remote-on.txt if exist C:\WINDOWS\cabsh.exe start "" C:\WINDOWS\cabsh.exe

rem Look for the dongle's game sound function each 10 seconds, for 2 minutes.
rem Windows needs 20 to 90 seconds after start to set up the dongle.
set tries=0
:wait
ping -n 10 127.0.0.1 >nul
set /a tries+=1
reg query "HKLM\SYSTEM\CurrentControlSet\Enum\USB\Vid_054c&Pid_0e53&MI_04" >nul 2>&1
if not errorlevel 1 goto found
if %tries% lss 12 goto wait
goto :eof

:found
rem Give Windows 10 more seconds to complete the device.
ping -n 10 127.0.0.1 >nul
rem Way 1: Windows prefers the sound device with the highest "setup count".
rem Give the dongle's game function the count 9 (the cab user has 1).
for %%c in ({6994AD04-93EF-11D0-A3CC-00A0C9223196} {65E8773E-8F56-11D0-A3B9-00A0C9223196}) do for /f "delims=" %%k in ('reg query "HKLM\SYSTEM\CurrentControlSet\Control\DeviceClasses\%%c"') do call :mark "%%k"
rem Way 2: name the device as the default of the cab user.
reg add "HKCU\Software\Microsoft\Multimedia\Sound Mapper" /v Playback /t REG_SZ /d "INZONE H9 / INZONE H7 - Game" /f >nul
goto :eof

:mark
rem %1 is one registry key of a sound device. Act only on the dongle's game function.
set "k=%~1"
if "%k:Pid_0e53&MI_04=%"=="%k%" goto :eof
reg add "%k%\#GLOBAL\Device Parameters" /v SetupPreferredAudioDevicesCount /t REG_DWORD /d 9 /f >nul
goto :eof
