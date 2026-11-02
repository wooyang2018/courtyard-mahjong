@echo off
setlocal
cd /d "%~dp0.."
C:\Users\24218\.venv\Scripts\python.exe Scripts\build-hand-training.py --check
if errorlevel 1 exit /b 1
call "D:\Software\Microsoft Visual Studio\2026\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /utf-8 /W4 /I Source\QuanDaJiaoTi Source\QuanDaJiaoTi\MahjongCore.cpp Tests\HandTrainingTests.cpp /Fe:Tests\bin\HandTrainingTests.exe /Fo:Tests\bin\ > Tests\bin\hand-training-compile.log 2>&1
if errorlevel 1 (type Tests\bin\hand-training-compile.log & exit /b 1)
Tests\bin\HandTrainingTests.exe
