@echo off
rem MinGW-w64 (g++ 9+ in PATH)
g++ -O2 -std=c++17 -municode -mwindows -DUNICODE -D_UNICODE -DNOMINMAX src\main.cpp -o mta_ext.exe ^
    -lgdiplus -lgdi32 -luser32 -lshell32 -static
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo OK -^> mta_ext.exe
