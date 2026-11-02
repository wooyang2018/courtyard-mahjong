param([switch]$Apply)
$ErrorActionPreference = 'Stop'
$taskRoot = [IO.Path]::GetFullPath((Split-Path $PSScriptRoot -Parent))
$taskPrefix = $taskRoot + [IO.Path]::DirectorySeparatorChar
$taskTracked = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
git -C $taskRoot ls-files | ForEach-Object { [void]$taskTracked.Add($_) }
$taskTargets = [Collections.Generic.List[string]]::new()
Get-ChildItem -LiteralPath $taskRoot -File -Filter '*.log' | ForEach-Object { $taskTargets.Add($_.FullName) }
$taskEvidence = Join-Path $taskRoot 'Tests/Evidence'
Get-ChildItem -LiteralPath $taskEvidence -File -Recurse | ForEach-Object {
    $taskRelative = $_.FullName.Substring($taskPrefix.Length).Replace('\','/')
    if ($_.Extension -eq '.log' -or $_.Name -like '*-build.txt' -or $_.Name -in @('core-compile.txt','salon-import.txt') -or
        (!$taskTracked.Contains($taskRelative) -and $_.Extension -in @('.png','.json','.csv','.searches','.txt','.tmp'))) {
        $taskTargets.Add($_.FullName)
    }
}
foreach ($taskRelative in @('Tests/bin','Tests/__pycache__','Scripts/__pycache__')) {
    $taskPath = Join-Path $taskRoot $taskRelative
    if (Test-Path -LiteralPath $taskPath) { $taskTargets.Add($taskPath) }
}
$taskProcesses = Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -like "$taskRoot\Builds\*" }
Get-ChildItem -LiteralPath (Join-Path $taskRoot 'Builds') -Directory | Where-Object Name -ne 'Current' | ForEach-Object {
    $taskBuildPrefix = $_.FullName + '\'
    if ($taskProcesses | Where-Object { $_.ExecutablePath.StartsWith($taskBuildPrefix,[StringComparison]::OrdinalIgnoreCase) }) {
        Write-Host "Retaining running build: $($_.Name)"
    } else { $taskTargets.Add($_.FullName) }
}
$taskBytes = 0L
foreach ($taskTarget in $taskTargets) {
    $taskResolved = [IO.Path]::GetFullPath($taskTarget)
    if (!$taskResolved.StartsWith($taskPrefix,[StringComparison]::OrdinalIgnoreCase)) { throw "Target outside project: $taskResolved" }
    $taskItem = Get-Item -LiteralPath $taskResolved
    if ($taskItem.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Refusing reparse point: $taskResolved" }
    $taskBytes += if ($taskItem.PSIsContainer) { (Get-ChildItem -LiteralPath $taskResolved -File -Recurse | Measure-Object Length -Sum).Sum } else { $taskItem.Length }
    if ($Apply) { Remove-Item -LiteralPath $taskResolved -Recurse -Force }
}
# Remove only empty evidence directories left by generated captures.
if ($Apply) {
    Get-ChildItem -LiteralPath $taskEvidence -Directory -Recurse | Sort-Object FullName -Descending | ForEach-Object {
        if (!(Get-ChildItem -LiteralPath $_.FullName -Force)) { Remove-Item -LiteralPath $_.FullName }
    }
}
[pscustomobject]@{ Applied=[bool]$Apply; Targets=$taskTargets.Count; ReclaimedGB=[math]::Round($taskBytes/1GB,3) }
