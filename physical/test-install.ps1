$ErrorActionPreference = 'Stop'
$testDir = Join-Path $env:RUNNER_TEMP 'DLVR installer fixture'
$null = New-Item -ItemType Directory -Path "$testDir\dlvr" -Force
$bundle = (Resolve-Path 'physical-build').Path
$meta = Get-Content "$bundle\build.json" -Raw | ConvertFrom-Json
$raw = Get-Content "$bundle\build.json" -Raw
try {
    Set-Content "$testDir\DyingLightGame.exe" 'inert fixture'
    Set-Content "$testDir\LibOVRRT64_1.dll" 'inert stock layer'
    Set-Content "$testDir\dlvr\launcher_installed.txt" 'release=1.2.7'
    Set-Content "$testDir\dlvr\ovr2xr.txt" @('comfort_body_follows_head=0','mirror=1')
    Set-Content "$testDir\dlvr\binds.txt" @('_ACTION_ROTATE_LEFT a b','_ACTION_ROTATE_RIGHT a b','_ACTION_USE - -')
    $old = Get-FileHash "$testDir\dlvr\*.txt", "$testDir\LibOVRRT64_1.dll"
    $meta.stock = (Get-FileHash "$testDir\LibOVRRT64_1.dll" -Algorithm MD5).Hash
    $meta | ConvertTo-Json | Set-Content "$bundle\build.json" -Encoding ascii
    & "$bundle\PhysicalTurning.ps1" -GameDir $testDir
    $cfg = Get-Content "$testDir\dlvr\ovr2xr.txt"
    $binds = Get-Content "$testDir\dlvr\binds.txt"
    if ($cfg -notcontains 'comfort_body_follows_head=1' -or $cfg -notcontains 'mirror=1') { throw 'Config mismatch' }
    if ($binds -notcontains '_ACTION_USE - -' -or $binds -notcontains '_ACTION_ROTATE_LEFT - -' -or
        $binds -notcontains '_ACTION_ROTATE_RIGHT - -' -or @($binds -match 'ROTATE').Count -ne 2) { throw 'Bindings mismatch' }
    $schema = Get-Content "$testDir\dlvr\launcher_schema.json" -Raw | ConvertFrom-Json
    if (@($schema.settings | Where-Object key -like 'comfort_deadzone_*').Count -ne 4) { throw 'Sliders missing' }
    if ($schema.settings.key -contains 'comfort_turn_mode') { throw 'Old turn menu exposed' }
    & "$bundle\PhysicalTurning.ps1" -GameDir $testDir -Restore
    foreach ($entry in $old) {
        if ((Get-FileHash -LiteralPath $entry.Path).Hash -ne $entry.Hash) { throw "Restore mismatch $($entry.Path)" }
    }
    if (Test-Path "$testDir\dlvr\launcher_schema.json") { throw 'Schema rollback failed' }
} finally {
    [IO.File]::WriteAllText("$bundle\build.json", $raw)
}
