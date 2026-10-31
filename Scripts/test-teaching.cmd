@echo off
call "D:\Software\Microsoft Visual Studio\2026\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."
if not exist Tests\bin mkdir Tests\bin
cl /nologo /std:c++20 /EHsc /O2 /utf-8 /W4 /I Source\QuanDaJiaoTi Source\QuanDaJiaoTi\MahjongCore.cpp Source\QuanDaJiaoTi\MahjongAI.cpp Source\QuanDaJiaoTi\MahjongTeaching.cpp Tests\TeachingTests.cpp /Fe:Tests\bin\TeachingTests.exe /Fo:Tests\bin\ > Tests\bin\teaching-compile.log 2>&1
if errorlevel 1 (type Tests\bin\teaching-compile.log & exit /b 1)
Tests\bin\TeachingTests.exe
