@echo off
setlocal
echo Building bloom...
gcc -O2 -std=c99 -Wall -Wextra -Wno-unused-parameter -mwindows ^
    src\main.c src\math3d.c src\renderer.c src\flowers.c src\garden.c ^
    -o bloom.exe -lgdi32 -luser32 -lwinmm -lm
if errorlevel 1 (
    echo Build failed!
    exit /b 1
)
echo Build succeeded: bloom.exe
