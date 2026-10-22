$ErrorActionPreference = 'Stop'
$taskProject = Split-Path $PSScriptRoot -Parent
$taskCsv = Join-Path $taskProject 'Tests/Evidence/ai-holdout-v3.csv'
$taskRows = @(Import-Csv -LiteralPath $taskCsv)
$taskWorkers = @(Get-CimInstance Win32_Process -Filter "Name='AIBenchmark.exe'" | Where-Object { $_.CommandLine -like '*ai-holdout-v3.csv*' })
$taskGroups = @($taskRows | Group-Object seed | Where-Object { $_.Count -eq 3 -and (@($_.Group.seat | Sort-Object -Unique).Count -eq 3) })
$taskSearches = Get-Item -LiteralPath "$taskCsv.searches" -ErrorAction SilentlyContinue
[ordered]@{
    running=($taskWorkers.Count -eq 1); writers=$taskWorkers.Count;
    workerPid=@($taskWorkers.ProcessId); completedGames=$taskRows.Count; targetGames=6000;
    completeSeedGroups=$taskGroups.Count;
    fallbackDecisions=($taskRows | Measure-Object -Property fallbacks -Sum).Sum;
    lastGameWrite=(Get-Item -LiteralPath $taskCsv).LastWriteTime.ToString('o');
    lastSearchWrite=if ($taskSearches) { $taskSearches.LastWriteTime.ToString('o') } else { $null };
    finalReportExists=(Test-Path -LiteralPath "$taskCsv.report.json")
} | ConvertTo-Json
