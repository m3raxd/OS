@echo off
setlocal
cd /d "%~dp0"
where cl >nul 2>nul
if errorlevel 1 goto mingw
cl /nologo /EHsc /std:c++17 /utf-8 /W4 main.cpp solver.cpp add.cpp subtract.cpp divide.cpp multiply.cpp sqrt_worker.cpp /Fe:lab2.exe
exit /b %errorlevel%
:mingw
where g++ >nul 2>nul
if errorlevel 1 (
    echo Install Visual Studio C++ Build Tools or MinGW g++.
    exit /b 1
)
g++ -std=c++17 -Wall -Wextra main.cpp solver.cpp add.cpp subtract.cpp divide.cpp multiply.cpp sqrt_worker.cpp -o lab2.exe
exit /b %errorlevel%
