@echo off
rem build.bat - build cabaudio2.exe (sound test) and cabps.exe (program list) for 32-bit Windows XP.
rem Run it on a Windows PC with the Visual Studio 2019 build tools (C++, x86).
rem If your Visual Studio is in a different place, change the "call" line.
rem The programs use no C runtime library, so that a new compiler can build
rem them for Windows XP: /NODEFAULTLIB, an own entry point, and /SUBSYSTEM:CONSOLE,5.01.
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
cd /d %~dp0
set OPT=/nologo /O1 /GS- /Oi- /Zl /W3
cl %OPT% cabaudio2.c /link /NODEFAULTLIB /ENTRY:entry /SUBSYSTEM:CONSOLE,5.01 /OUT:cabaudio2.exe kernel32.lib user32.lib winmm.lib dsound.lib dxguid.lib ole32.lib
cl %OPT% cabps.c /link /NODEFAULTLIB /ENTRY:entry /SUBSYSTEM:CONSOLE,5.01 /OUT:cabps.exe kernel32.lib user32.lib
del *.obj 2>nul
