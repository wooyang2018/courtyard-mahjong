param([int]$Width=1920,[int]$Height=1080,[switch]$Editor,[switch]$LayoutOnly,[string]$PackageRoot='')
$ErrorActionPreference = 'Stop'
$taskProject = Split-Path $PSScriptRoot -Parent
$taskEvidence = Join-Path $taskProject "Tests/Evidence/${Width}x${Height}"
New-Item -ItemType Directory -Path $taskEvidence -Force | Out-Null
$taskLog = Join-Path $taskEvidence 'runtime.log'
$taskArgs = @('-windowed','-ForceRes',"-ResX=$Width","-ResY=$Height",'-RenderOffscreen','-unattended','-nosplash','-MjSmoke','-MjSeed=42',"-abslog=$taskLog",'-SaveToUserDir')
if ($LayoutOnly) { $taskArgs += '-MjSmokeLayout' }
if ($Editor) {
    $taskExe = 'D:/Software/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
    $taskArgs = @("$taskProject/QuanDaJiaoTi.uproject",'/Game/Maps/Table','-game') + $taskArgs
} else {
    if(!$PackageRoot){$PackageRoot=Join-Path $taskProject 'Builds/Current/Windows'}
    $taskExe = Join-Path $PackageRoot 'QuanDaJiaoTi/Binaries/Win64/QuanDaJiaoTi.exe'
    $taskEditors = Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Where-Object { $_.CommandLine -like '*QuanDaJiaoTi.uproject*' }
    if ($taskEditors) { throw 'Close this project editor before standalone package acceptance.' }
}
$taskScreens = Join-Path $env:LOCALAPPDATA 'QuanDaJiaoTi/Saved/Screenshots'
$taskStartedAt = Get-Date
$taskProc = Start-Process -FilePath $taskExe -ArgumentList $taskArgs -WindowStyle Hidden -PassThru
$taskDeadline = (Get-Date).AddSeconds(7350)
$taskConnections = @()
$taskUdpObservations = 0
while (-not $taskProc.HasExited) {
    if ((Get-Date) -gt $taskDeadline) { throw "Acceptance timeout: $($taskProc.Id); process left intact for inspection." }
    $taskConnections += @(Get-NetTCPConnection -OwningProcess $taskProc.Id -ErrorAction SilentlyContinue | Where-Object { $_.RemoteAddress -notin @('0.0.0.0','::','127.0.0.1','::1') })
    $taskUdpObservations += @(Get-NetUDPEndpoint -OwningProcess $taskProc.Id -ErrorAction SilentlyContinue).Count
    Start-Sleep -Milliseconds 500
    $taskProc.Refresh()
}
$taskProc.WaitForExit()
if ($taskProc.ExitCode -ne 0) { throw "Game exit code: $($taskProc.ExitCode)" }
$taskOutput = Get-Content -LiteralPath $taskLog -Raw
if ($taskOutput -notmatch 'MJ_SMOKE_CANCEL_PASSED' -or $taskOutput -notmatch 'MJ_SMOKE_STALE_PASSED' -or $taskOutput -match 'MJ_SMOKE_.*FAILED|MJ_SMOKE_TIMEOUT|Fatal error') { throw 'Runtime acceptance failed; inspect runtime.log.' }
if ($LayoutOnly) {
    if ($taskOutput -notmatch 'MJ_LAYOUT_COMPLETE') { throw 'Layout acceptance failed' }
} elseif ($taskOutput -notmatch 'MJ_SMOKE_COMPLETE' -or $taskOutput -notmatch 'MJ_SMOKE_NEXT_PASSED' -or $taskOutput -notmatch 'MJ_SMOKE_RESULT_PASSED') { throw 'Full-match acceptance failed' }
$taskFiles = @(Get-ChildItem -LiteralPath $taskScreens -Recurse -Filter '*.png' -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $taskStartedAt })
$taskNames = @('Menu.png','Settings.png','Table.png','Midgame.png','Thinking.png')
if (-not $LayoutOnly) { $taskNames += 'Result.png' }
foreach ($taskName in $taskNames) {
    $taskImage = $taskFiles | Where-Object Name -eq $taskName | Select-Object -First 1
    if (-not $taskImage) { throw "Missing screenshot: $taskName" }
    Add-Type -AssemblyName System.Drawing
    $taskBitmap = [System.Drawing.Image]::FromFile($taskImage.FullName)
    $taskActualWidth = $taskBitmap.Width; $taskActualHeight = $taskBitmap.Height; $taskBitmap.Dispose()
    if ($taskActualWidth -ne $Width -or $taskActualHeight -ne $Height) { throw "Wrong screenshot dimensions: $taskName ${taskActualWidth}x${taskActualHeight}" }
    Copy-Item -LiteralPath $taskImage.FullName -Destination (Join-Path $taskEvidence $taskName) -Force
}
$taskSummary = @{
    width=$Width; height=$Height; executable=$taskExe; standalone=(-not $Editor);
    completed=$true; fullMatch=(-not $LayoutOnly); nextHand=(-not $LayoutOnly); resultDismissedAndReopened=(-not $LayoutOnly); cancelledSearch=$true; staleSearchDiscarded=$true; observedExternalTcpConnections=$taskConnections.Count;
    observedUdpEndpoints=$taskUdpObservations;
    networkTest='Sampled process TCP connections; system network adapter was not disabled.';
    performance=($taskOutput -split "`n" | Where-Object { $_ -match 'MJ_PERF' } | Select-Object -Last 1)
}
$taskSummary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $taskEvidence 'result.json') -Encoding utf8
$taskSummary | Format-List
