@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "CXX="
where g++ >nul 2>nul && set "CXX=g++"

if not defined CXX if exist "C:\Program Files\RedPanda-Cpp\mingw64153\bin\g++.exe" (
    set "CXX=C:\Program Files\RedPanda-Cpp\mingw64153\bin\g++.exe"
)
if not defined CXX if exist "C:\Program Files\RedPanda-Cpp\mingw32153\bin\g++.exe" (
    set "CXX=C:\Program Files\RedPanda-Cpp\mingw32153\bin\g++.exe"
)

if not defined CXX (
    echo [ERROR] g++ was not found.
    echo Install MinGW-w64 with EGE, or add its bin directory to PATH.
    pause
    exit /b 1
)

echo [1/3] Preparing icon resource...
set "RESOURCE="
set "RC="
if not exist "sudoku.ico" goto no_icon

where windres >nul 2>nul && set "RC=windres"
if defined RC goto have_rc
for %%I in ("%CXX%") do if exist "%%~dpIwindres.exe" set "RC=%%~dpIwindres.exe"

:have_rc
if not defined RC goto no_icon
"%RC%" -i sudoku.rc -o sudoku_res.o --input-format=rc --output-format=coff
if errorlevel 1 (
    echo [ERROR] Failed to compile sudoku.rc.
    pause
    exit /b 1
)
set "RESOURCE=sudoku_res.o"

:no_icon
echo [2/3] Compiling Sudoku.cpp...
"%CXX%" -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -mwindows ^
    Sudoku.cpp %RESOURCE% -o Sudoku.exe ^
    -lgraphics -luuid -lmsimg32 -lgdi32 -limm32 -lole32 -loleaut32 ^
    -lwinmm -lgdiplus -static -s

if errorlevel 1 (
    echo.
    echo [ERROR] Build failed.
    pause
    exit /b 1
)

del /q sudoku_res.o >nul 2>nul

echo [3/3] Done. Output: Sudoku.exe
if "%~1"=="" pause
exit /b 0
