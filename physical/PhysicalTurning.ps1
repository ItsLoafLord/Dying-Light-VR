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
function Restore-OriginalFiles([string]$source) {
    foreach ($item in $files) {
        $target = Join-Path $root $item
        $from = Join-Path $source (Split-Path $item -Leaf)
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
$current = (Get-FileHash -LiteralPath $layer).Hash
$ready = Join-Path $backup 'ready'
if (Test-Path -LiteralPath $backup) {
    if (!(Test-Path -LiteralPath $ready) -or
        [IO.File]::ReadAllText($ready).Trim() -ne $current -or
        (Get-FileHash -LiteralPath (Join-Path $backup $files[0]) -Algorithm MD5).Hash -ne $meta.stock) {
        throw 'Backup does not match this installation. No files changed.'
    }
    foreach ($item in $files) {
        $from = Join-Path $backup (Split-Path $item -Leaf)
        if (!(Test-Path -LiteralPath $from) -and !(Test-Path -LiteralPath ($from + '.absent'))) {
            throw "Incomplete original backup for $item. No files changed."
        }
    }
}
if ($Restore) {
    if (!(Test-Path -LiteralPath (Join-Path $backup 'ready'))) { throw 'No complete physical-turning backup found.' }
    if ((Get-FileHash -LiteralPath $layer).Hash -ne $meta.layer) { throw 'The installed DLL has changed. Original backup left intact.' }
    Restore-OriginalFiles $backup
    $saved = 'PhysicalTurning-restored-' + [DateTime]::Now.ToString('yyyyMMdd-HHmmss-fff')
    Rename-Item -LiteralPath $backup -NewName $saved
    Write-Host "Restored pre-install files and settings. Original copies retained in dlvr\$saved."
    return
}
$upgrade = $current -eq $meta.build01 -and (Test-Path -LiteralPath $ready)
if (!$upgrade) {
    if (Test-Path -LiteralPath $backup) { throw 'Backup already exists. If Build 02 is installed, just use the launcher.' }
    if ((Get-FileHash -LiteralPath $layer -Algorithm MD5).Hash -ne $meta.stock) {
        throw 'Expected original 1.2.7 or Build 01 with its backup. No files changed.'
    }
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
$snapshot = $backup
if ($upgrade) {
    $snapshot = Join-Path $dir ('PhysicalTurning-01-' + [DateTime]::Now.ToString('yyyyMMdd-HHmmss-fff'))
}
$null = New-Item -ItemType Directory -Path $snapshot
foreach ($item in $files) {
    $p = Join-Path $root $item
    $copy = Join-Path $snapshot (Split-Path $item -Leaf)
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $copy }
    else { [IO.File]::WriteAllText($copy + '.absent','') }
}
if ($upgrade) { [IO.File]::WriteAllText((Join-Path $snapshot 'ready'), $current) }
try {
    $utf8 = [Text.UTF8Encoding]::new($false)
    [IO.File]::WriteAllText((Join-Path $root $files[2]), $cfg, $utf8)
    [IO.File]::WriteAllText((Join-Path $root $files[3]), $binds, $utf8)
    Copy-Item -LiteralPath $newSchema -Destination (Join-Path $root $files[1]) -Force
    Copy-Item -LiteralPath $newLayer -Destination $layer -Force
    if ((Get-FileHash -LiteralPath $layer).Hash -ne $meta.layer) { throw 'File verification failed.' }
    [IO.File]::WriteAllText($ready, $meta.layer)
} catch {
    Restore-OriginalFiles $snapshot
    if ($upgrade) { [IO.File]::WriteAllText($ready, $current) }
    else { Rename-Item -LiteralPath $backup -NewName ('PhysicalTurning-failed-' + [guid]::NewGuid().ToString()) }
    throw
}
Write-Host 'Build 02 installed. Launch in VR and open VR Comfort. Skip Repair and Update to keep this custom layer.'
