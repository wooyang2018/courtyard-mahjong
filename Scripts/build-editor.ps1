$ErrorActionPreference = 'Stop'
$taskProject = Split-Path $PSScriptRoot -Parent
& 'D:/Software/UE_5.8/Engine/Build/BatchFiles/Build.bat' QuanDaJiaoTiEditor Win64 Development "-Project=$taskProject/QuanDaJiaoTi.uproject" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw 'Editor build failed' }
