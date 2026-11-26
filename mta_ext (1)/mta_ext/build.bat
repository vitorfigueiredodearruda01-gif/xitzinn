@echo off
rem MSVC: run from "x64 Native Tools Command Prompt for VS"
where cl >nul 2>&1 || (echo cl.exe not found - open the VS Native Tools prompt first & exit /b 1)
cl /nologo /O2 /EHsc /std:c++17 /W3 /DUNICODE /D_UNICODE /DNOMINMAX /Fe:mta_ext.exe src\main.cpp ^
   /link /SUBSYSTEM:WINDOWS gdiplus.lib user32.lib gdi32.lib shell32.lib
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo OK -^> mta_ext.exe
