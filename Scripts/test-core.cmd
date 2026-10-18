@echo off
setlocal
call "D:\Software\Microsoft Visual Studio\2026\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0.."
if not exist Tests\bin mkdir Tests\bin
cl /nologo /std:c++20 /EHsc /O2 /utf-8 /W4 /I Source\QuanDaJiaoTi Source\QuanDaJiaoTi\MahjongCore.cpp Tests\CoreTests.cpp /Fe:Tests\bin\CoreTests.exe /Fo:Tests\bin\ > Tests\bin\compile.log 2>&1
if errorlevel 1 (type Tests\bin\compile.log & exit /b 1)
Tests\bin\CoreTests.exe %*
