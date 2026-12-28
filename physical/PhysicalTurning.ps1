param([string]$GameDir, [switch]$Restore)
$ErrorActionPreference = 'Stop'
if (!$GameDir) {
    $GameDir = Read-Host 'Paste the Dying Light game folder (the one containing DyingLightGame.exe)'
}
$root = (Get-Item -LiteralPath $GameDir.Trim().Trim('"')).FullName
if (!(Test-Path -LiteralPath (Join-Path $root 'DyingLightGame.exe') -PathType Leaf)) {
    throw 'Choose the Dying Light game directory.'
}
if (Get-Process -Name DyingLightGame,DyingLightVR_Launcher -ErrorAction SilentlyContinue) {
    throw 'Close Dying Light and the VR launcher first.'
}
$dir = Join-Path $root 'dlvr'
$backup = Join-Path $dir 'PhysicalTurning-127-backup'
$files = @('LibOVRRT64_1.dll','dlvr\launcher_schema.json','dlvr\ovr2xr.txt','dlvr\binds.txt')
$layer = Join-Path $root $files[0]
$meta = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'build.json') -Raw | ConvertFrom-Json
function Read-ConfigText([string]$file) {
    $p = Join-Path $root $file
    if (Test-Path -LiteralPath $p) { return [IO.File]::ReadAllText($p) }
    return ''
}
function Restore-OriginalFiles {
    foreach ($item in $files) {
        $target = Join-Path $root $item
        $from = Join-Path $backup (Split-Path $item -Leaf)
        if (Test-Path -LiteralPath $from) {
            Copy-Item -LiteralPath $from -Destination $target -Force
        } elseif (Test-Path -LiteralPath ($from + '.absent')) {
            if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target }
        } else { throw "Incomplete backup for $item." }
    }
}
$record = Read-ConfigText 'dlvr\launcher_installed.txt'
if ($record -notmatch '(?m)^release=1\.2\.7\s*$' -or !(Test-Path -LiteralPath $layer)) {
    throw 'Install stock 1.2.7 and switch the launcher to VR mode first.'
}
if ($Restore) {
    if (!(Test-Path -LiteralPath (Join-Path $backup 'ready'))) { throw 'No complete physical-turning backup found.' }
    if ((Get-FileHash -LiteralPath $layer).Hash -ne $meta.layer) { throw 'The installed DLL has changed. Original backup left intact.' }
    Restore-OriginalFiles
    $saved = 'PhysicalTurning-restored-' + [DateTime]::Now.ToString('yyyyMMdd-HHmmss-fff')
    Rename-Item -LiteralPath $backup -NewName $saved
    Write-Host "Restored pre-install files and settings. Original copies retained in dlvr\$saved."
    return
}
if (Test-Path -LiteralPath $backup) { throw 'Backup already exists. Restore the previous build first.' }
if ((Get-FileHash -LiteralPath $layer -Algorithm MD5).Hash -ne $meta.stock) {
    throw 'Expected the original 1.2.7 VR layer. No files changed.'
}
$newLayer = Join-Path $PSScriptRoot 'LibOVRRT64_1.dll'
$newSchema = Join-Path $PSScriptRoot 'launcher_schema.json'
if ((Get-FileHash -LiteralPath $newLayer).Hash -ne $meta.layer -or
    (Get-FileHash -LiteralPath $newSchema).Hash -ne $meta.schema) {
    throw 'Build files are incomplete or changed. Extract the archive again.'
}
$cfg = Read-ConfigText $files[2]
$binds = Read-ConfigText $files[3]
$cfg = $cfg -replace '(?im)^[ \t]*(?:comfort_body_follows_head|comfort_turn_mode|comfort_snap_angle|comfort_snap_repeat_ms|vr_turn)[ \t]*=[^\r\n]*(?:\r?\n|$)', ''
$cfg = $cfg.TrimEnd() + [Environment]::NewLine + 'comfort_body_follows_head=1' + [Environment]::NewLine
$binds = $binds -replace '(?im)^[ \t]*_ACTION_ROTATE_(LEFT|RIGHT)\b[^\r\n]*(?:\r?\n|$)', ''
$binds = $binds.TrimEnd() + [Environment]::NewLine + '_ACTION_ROTATE_LEFT - -' + [Environment]::NewLine + '_ACTION_ROTATE_RIGHT - -' + [Environment]::NewLine
$null = New-Item -ItemType Directory -Path $backup
foreach ($item in $files) {
    $p = Join-Path $root $item
    $copy = Join-Path $backup (Split-Path $item -Leaf)
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $copy }
    else { [IO.File]::WriteAllText($copy + '.absent','') }
}
[IO.File]::WriteAllText((Join-Path $backup 'ready'), $meta.layer)
try {
    $utf8 = [Text.UTF8Encoding]::new($false)
    [IO.File]::WriteAllText((Join-Path $root $files[2]), $cfg, $utf8)
    [IO.File]::WriteAllText((Join-Path $root $files[3]), $binds, $utf8)
    Copy-Item -LiteralPath $newSchema -Destination (Join-Path $root $files[1]) -Force
    Copy-Item -LiteralPath $newLayer -Destination $layer -Force
    if ((Get-FileHash -LiteralPath $layer).Hash -ne $meta.layer) { throw 'File verification failed.' }
} catch {
    Restore-OriginalFiles
    throw
}
Write-Host 'Installed. Launch in VR and open VR Comfort. The launcher may offer Repair because the layer is customized.'
