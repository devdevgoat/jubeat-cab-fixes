@echo off
rem cabdiag.bat - save the cab's driver and sound records to D:\cabfix\diag.
rem Run it on demand, not at start. Use it when a new USB device does not work:
rem   python cab.py --put cabdiag.bat C:\WINDOWS\Temp\cabdiag.bat
rem   python cab.py "C:\WINDOWS\Temp\cabdiag.bat"
rem   python cabget.py D:\cabfix\diag\setupapi.log setupapi.log
rem Why: the write filter erases C:\WINDOWS\setupapi.log at power off.
rem What the files tell you:
rem   setupapi.log  which setup file Windows used for each device, and errors
rem   usb.txt       each USB device and function with its ID (VID, PID, MI)
rem   sound.txt     the default sound device of the cab user, and each sound
rem                 device with its name
rem The cab's Windows is Japanese: read the files as code page 932.
if not exist D:\cabfix\diag mkdir D:\cabfix\diag
copy /y C:\WINDOWS\setupapi.log D:\cabfix\diag\setupapi.log >nul
reg query "HKLM\SYSTEM\CurrentControlSet\Enum\USB" /s > D:\cabfix\diag\usb.txt 2>&1
reg query "HKCU\Software\Microsoft\Multimedia\Sound Mapper" > D:\cabfix\diag\sound.txt 2>&1
reg query "HKLM\SYSTEM\CurrentControlSet\Control\DeviceClasses\{6994AD04-93EF-11D0-A3CC-00A0C9223196}" /s >> D:\cabfix\diag\sound.txt 2>&1
reg query "HKLM\SYSTEM\CurrentControlSet\Control\Class\{4D36E96C-E325-11CE-BFC1-08002BE10318}" /s >> D:\cabfix\diag\sound.txt 2>&1
echo saved to D:\cabfix\diag
