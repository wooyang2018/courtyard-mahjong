@echo off
call "D:\Software\Microsoft Visual Studio\2026\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."
if not exist Tests\bin mkdir Tests\bin
cl /nologo /std:c++20 /EHsc /O2 /utf-8 /W4 /I Source\QuanDaJiaoTi Source\QuanDaJiaoTi\MahjongCore.cpp Source\QuanDaJiaoTi\MahjongAI.cpp Tests\ReplaySearch.cpp /Fe:Tests\bin\ReplaySearch.exe /Fo:Tests\bin\ > Tests\bin\replay-compile.log 2>&1
if errorlevel 1 (type Tests\bin\replay-compile.log & exit /b 1)
Tests\bin\ReplaySearch.exe %*
