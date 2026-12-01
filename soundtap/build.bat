@echo off
rem Build dsound.dll for the cab (Windows XP, 32-bit) with the Visual Studio 2019 Build Tools.
rem Run this file in the soundtap folder on the server PC.
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >NUL
cl /nologo /O1 /GS- /Oi- /Zl /W3 /LD dsound.c /Fedsound.dll /link /NODEFAULTLIB /ENTRY:DllMain /SUBSYSTEM:WINDOWS,5.01 /DEF:dsound.def kernel32.lib user32.lib ws2_32.lib
