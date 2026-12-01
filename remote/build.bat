@echo off
rem build.bat - build cabsh.exe, the remote command tool, for 32-bit Windows XP.
rem Run it on a Windows PC with the Visual Studio 2019 build tools (C++, x86).
rem If your Visual Studio is in a different place, change the "call" line.
rem The program uses no C runtime library, so that a new compiler can build it
rem for Windows XP: /NODEFAULTLIB, an own entry point, and /SUBSYSTEM:WINDOWS,5.01.
rem Before you build: set ALLOWED in cabsh.c to the address of your server PC.
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
cd /d %~dp0
cl /nologo /O1 /GS- /Oi- /Zl /W3 /D_WINSOCK_DEPRECATED_NO_WARNINGS cabsh.c /link /NODEFAULTLIB /ENTRY:entry /SUBSYSTEM:WINDOWS,5.01 /OUT:cabsh.exe kernel32.lib ws2_32.lib
del *.obj 2>nul
