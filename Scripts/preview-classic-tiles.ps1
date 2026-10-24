$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$taskRoot=Split-Path $PSScriptRoot -Parent
$taskImage=New-Object System.Drawing.Bitmap 1200,700
$taskCanvas=[System.Drawing.Graphics]::FromImage($taskImage)
$taskCanvas.Clear([System.Drawing.Color]::FromArgb(25,55,47))
$taskCanvas.InterpolationMode=[System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$taskTitle=New-Object System.Drawing.Font 'Microsoft YaHei',20
$taskLabel=New-Object System.Drawing.Font 'Microsoft YaHei',11
$taskCanvas.DrawString('经典麻将 · 牌型预览',$taskTitle,[System.Drawing.Brushes]::Ivory,28,18)
for($taskTile=0;$taskTile -lt 21;$taskTile++){
    if($taskTile -lt 18){$taskColumn=$taskTile%9;$taskRow=[int][math]::Floor($taskTile/9)}else{$taskColumn=$taskTile-15;$taskRow=2}
    $taskX=35+$taskColumn*128;$taskY=75+$taskRow*202
    $taskFace=[System.Drawing.Image]::FromFile((Join-Path $taskRoot ('SourceArt/Faces/Face{0:00}.png' -f $taskTile)))
    $taskCanvas.DrawImage($taskFace,$taskX,$taskY,104,143);$taskFace.Dispose()
    $taskName=if($taskTile -lt 9){'{0} 筒' -f ($taskTile+1)}elseif($taskTile -lt 18){'{0} 条' -f ($taskTile-8)}else{@('红中','發财','白板')[$taskTile-18]}
    $taskCanvas.DrawString($taskName,$taskLabel,[System.Drawing.Brushes]::Ivory,$taskX+27,$taskY+151)
}
$taskPath=Join-Path $taskRoot 'Tests/Evidence/ClassicFaces.png'
$taskImage.Save($taskPath,[System.Drawing.Imaging.ImageFormat]::Png)
$taskCanvas.Dispose();$taskImage.Dispose();$taskTitle.Dispose();$taskLabel.Dispose()
Write-Output $taskPath
