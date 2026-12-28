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
    $keys = @('comfort_walk_follow_ms','comfort_sprint_follow_ms','comfort_straight_deg','comfort_stabilize_pct',
              'comfort_bob_pct','comfort_sway_pct','comfort_forced_rotation','comfort_stairs')
    foreach ($key in $keys) {
        $row = @($schema.settings | Where-Object key -eq $key)
        if ($row.Count -ne 1 -or $row[0].tab -ne 'comfort' -or $row[0].locked -or $row[0].restart) {
            throw "Bad VR Comfort row $key"
        }
    }
    # Turn the temporary profile into a simulated Build 01 with a custom angle.
    Set-Content "$testDir\LibOVRRT64_1.dll" 'inert build 01'
    $meta.build01 = (Get-FileHash "$testDir\LibOVRRT64_1.dll").Hash
    $meta | ConvertTo-Json | Set-Content "$bundle\build.json" -Encoding ascii
    $refused = $false
    try { & "$bundle\PhysicalTurning.ps1" -GameDir $testDir } catch { $refused = $_.Exception.Message -like 'Backup does not match*' }
    if (!$refused) { throw 'Expected a mismatch refusal' }
    [IO.File]::WriteAllText("$testDir\dlvr\PhysicalTurning-127-backup\ready", $meta.build01)
    Add-Content "$testDir\dlvr\ovr2xr.txt" 'comfort_deadzone_sprint_deg=4'
    & "$bundle\PhysicalTurning.ps1" -GameDir $testDir
    if ((Get-Content "$testDir\dlvr\ovr2xr.txt") -notcontains 'comfort_deadzone_sprint_deg=4') { throw 'Lost custom sprint angle' }
    if ((Get-FileHash "$testDir\dlvr\PhysicalTurning-01-*\LibOVRRT64_1.dll").Hash -ne $meta.build01) { throw 'Missing 01 snapshot' }
    & "$bundle\PhysicalTurning.ps1" -GameDir $testDir -Restore
    foreach ($entry in $old) {
        if ((Get-FileHash -LiteralPath $entry.Path).Hash -ne $entry.Hash) { throw "Restore mismatch $($entry.Path)" }
    }
    if (Test-Path "$testDir\dlvr\launcher_schema.json") { throw 'Schema rollback failed' }
} finally {
    [IO.File]::WriteAllText("$bundle\build.json", $raw)
}
