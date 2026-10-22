$ErrorActionPreference = 'Stop'
$taskProject = Split-Path $PSScriptRoot -Parent
$taskLaunchGuard = [System.Threading.Mutex]::new($false,'Local\QuanDaJiaoTi-AI-Acceptance-v3')
$taskOwnsGuard = $false
try {
try { $taskOwnsGuard = $taskLaunchGuard.WaitOne(0) }
catch [System.Threading.AbandonedMutexException] { $taskOwnsGuard = $true }
if (-not $taskOwnsGuard) { throw 'Another acceptance launcher is already checking this run.' }
$taskCsv = Join-Path $taskProject 'Tests/Evidence/ai-holdout-v3.csv'
$taskManifest = "$taskCsv.manifest.json"
if (-not (Test-Path -LiteralPath $taskManifest)) { throw 'Missing frozen acceptance manifest.' }
$taskPolicy = Get-Content -LiteralPath $taskManifest -Raw | ConvertFrom-Json
foreach ($taskSource in $taskPolicy.sources.PSObject.Properties) {
    $taskHash = (Get-FileHash -LiteralPath (Join-Path $taskProject $taskSource.Name) -Algorithm SHA256).Hash
    if ($taskHash -ne $taskSource.Value) { throw "Frozen source changed: $($taskSource.Name). Do not merge different algorithms." }
}
if ($taskPolicy.first_seed -ne 300000 -or $taskPolicy.seeds -ne 2000 -or $taskPolicy.min_simulations -ne 4096 -or $taskPolicy.max_simulations -ne 65536) { throw 'Unexpected acceptance configuration.' }
function Get-AcceptanceWorker {
    @(Get-CimInstance Win32_Process -Filter "Name='AIBenchmark.exe'" | Where-Object { $_.CommandLine -like '*ai-holdout-v3.csv*' })
}
$taskWorkers = @(Get-AcceptanceWorker)
if ($taskWorkers.Count -gt 1) { throw 'Multiple acceptance writers detected; inspect their command lines.' }
$taskRootPid = $null
$taskLaunchMethod = 'existing process; launch method unknown'
$taskStatusPath = Join-Path $taskProject 'Tests/Evidence/ai-worker-status.json'
if ($taskWorkers.Count -eq 1 -and (Test-Path -LiteralPath $taskStatusPath)) {
    $taskPrevious = Get-Content -LiteralPath $taskStatusPath -Raw | ConvertFrom-Json
    if ($taskPrevious.workerPid -eq $taskWorkers[0].ProcessId -and $taskPrevious.workerCreatedAt -eq $taskWorkers[0].CreationDate.ToString('o')) {
        $taskRootPid = $taskPrevious.launcherPid
        $taskLaunchMethod = $taskPrevious.launchMethod
    }
}
if ($taskWorkers.Count -eq 0) {
    $taskRows = @(Import-Csv -LiteralPath $taskCsv)
    if ($taskRows.Count -eq 6000) { Write-Output 'All 6,000 games already saved; run report-ai.py.'; exit 0 }
    # Launch through the local WMI process provider, outside the calling terminal's
    # kill-on-close job. A hidden Start-Process can still inherit that terminal job.
    # No service, scheduled task, login item or machine setting is created.
    $taskCommand = 'Scripts\benchmark-ai.cmd 300000 2000 12 Tests/Evidence/ai-holdout-v3.csv 4096 65536 >> ai-holdout-v3.log 2>&1'
    $taskStartup = New-CimInstance -ClassName Win32_ProcessStartup -ClientOnly -Property @{ ShowWindow=[uint16]0 }
    $taskLaunch = Invoke-CimMethod -ClassName Win32_Process -MethodName Create -Arguments @{
        CommandLine=('"' + $env:ComSpec + '" /d /c ' + $taskCommand);
        CurrentDirectory=$taskProject; ProcessStartupInformation=$taskStartup
    }
    if ($taskLaunch.ReturnValue -ne 0) { throw "Background creation failed: $($taskLaunch.ReturnValue)" }
    $taskRootPid = $taskLaunch.ProcessId
    $taskLaunchMethod = 'local WMI; hidden window'
    $taskDeadline = (Get-Date).AddSeconds(45)
    do {
        Start-Sleep -Milliseconds 500
        $taskWorkers = @(Get-AcceptanceWorker)
        if (-not (Get-Process -Id $taskRootPid -ErrorAction SilentlyContinue)) { throw 'Acceptance launcher exited; inspect ai-holdout-v3.log.' }
    } while ($taskWorkers.Count -eq 0 -and (Get-Date) -lt $taskDeadline)
    if ($taskWorkers.Count -ne 1) { throw 'Acceptance worker startup not confirmed; inspect log before retrying.' }
}
$taskWorker = $taskWorkers[0]
$taskStatus = [ordered]@{
    workerPid=$taskWorker.ProcessId; workerCreatedAt=$taskWorker.CreationDate.ToString('o');
    launcherPid=$taskRootPid; commandLine=$taskWorker.CommandLine; launchMethod=$taskLaunchMethod;
    completedGames=@(Import-Csv -LiteralPath $taskCsv).Count; targetGames=6000;
    progressFile=$taskCsv; logFile=(Join-Path $taskProject 'ai-holdout-v3.log');
    checkedAt=(Get-Date).ToString('o'); sourceFingerprintVerified=$true
}
$taskStatus | ConvertTo-Json | Set-Content -LiteralPath $taskStatusPath -Encoding utf8
$taskStatus | Format-List
} finally {
    if ($taskOwnsGuard) { $taskLaunchGuard.ReleaseMutex() }
    $taskLaunchGuard.Dispose()
}
