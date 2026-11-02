param([string]$ArchiveDirectory='')
$ErrorActionPreference = 'Stop'
$taskProject = Split-Path $PSScriptRoot -Parent
if(!$ArchiveDirectory){$ArchiveDirectory=Join-Path $taskProject 'Builds/Current'}
$taskEditors = Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Where-Object { $_.CommandLine -like '*QuanDaJiaoTi.uproject*' }
if ($taskEditors) { throw 'Close this project editor before rebuilding its loaded module.' }
# UBT's Live Coding mutex is keyed by UnrealEditor.exe, shared by unrelated projects.
# This project's module is unloaded; disable IDE hot reload without touching other editors.
& 'D:/Software/UE_5.8/Engine/Build/BatchFiles/RunUAT.bat' BuildCookRun "-project=$taskProject/QuanDaJiaoTi.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -archive "-archivedirectory=$ArchiveDirectory" -utf8output -unattended '-ubtargs=-NoHotReloadFromIDE'
if ($LASTEXITCODE -ne 0) { throw 'Windows packaging failed' }
$taskRedist = 'D:/Software/Microsoft Visual Studio/2026/VC/Redist/MSVC/v145/vc_redist.x64.exe'
if (Test-Path -LiteralPath $taskRedist) {
    $taskPrereqs = Join-Path $ArchiveDirectory 'Windows/Prerequisites'
    New-Item -ItemType Directory -Path $taskPrereqs -Force | Out-Null
    Copy-Item -LiteralPath $taskRedist -Destination (Join-Path $taskPrereqs 'VC_redist.x64.exe') -Force
}
