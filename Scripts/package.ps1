$ErrorActionPreference = 'Stop'
$taskProject = Split-Path $PSScriptRoot -Parent
& 'D:/Software/UE_5.8/Engine/Build/BatchFiles/RunUAT.bat' BuildCookRun "-project=$taskProject/QuanDaJiaoTi.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -archive "-archivedirectory=$taskProject/Builds" -utf8output -unattended
if ($LASTEXITCODE -ne 0) { throw 'Windows packaging failed' }
$taskRedist = 'D:/Software/Microsoft Visual Studio/2026/VC/Redist/MSVC/v145/vc_redist.x64.exe'
if (Test-Path -LiteralPath $taskRedist) {
    $taskPrereqs = Join-Path $taskProject 'Builds/Windows/Prerequisites'
    New-Item -ItemType Directory -Path $taskPrereqs -Force | Out-Null
    Copy-Item -LiteralPath $taskRedist -Destination (Join-Path $taskPrereqs 'VC_redist.x64.exe') -Force
}
