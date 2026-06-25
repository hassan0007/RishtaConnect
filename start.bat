@echo off
echo =========================================
echo    RishtaConnect - Building Server...
echo =========================================

g++ server.cpp -o server.exe -lwinhttp -lws2_32 -std=c++17

if %errorlevel% neq 0 (
    echo.
    echo BUILD FAILED - Make sure MinGW g++ is installed
    echo Download from: https://www.mingw-w64.org/
    pause
    exit /b 1
)

echo.
echo Build successful! Starting server...
echo Open http://localhost:8080 in your browser
echo.
server.exe
pause
