@echo off
call "D:\Software\Microsoft Visual Studio\2026\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."
"C:\Users\24218\.venv\Scripts\python.exe" Scripts\run-ai-benchmark.py %*
