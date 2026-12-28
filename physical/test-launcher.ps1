# Exercise the official launcher on an isolated installation with a dummy game.
$ErrorActionPreference = 'Stop'
$work = Join-Path $env:RUNNER_TEMP ('launcher-' + [guid]::NewGuid().ToString())
$game = Join-Path $work 'Fake Game'
$env:DLVR_LAUNCHER_TEST_DOCS = Join-Path $work 'Documents'
$env:DLVR_LAUNCHER_TEST_DESKTOP = Join-Path $work 'Desktop'
$null = New-Item -ItemType Directory -Force -Path "$game\DW", $env:DLVR_LAUNCHER_TEST_DOCS, $env:DLVR_LAUNCHER_TEST_DESKTOP
Set-Content "$game\DyingLightGame.exe" 'inert fixture'
Set-Content "$game\DW\Data3.pak" 'fixture before installation'
Copy-Item -Recurse physical-build "$work\bundle"
$bundle = Join-Path $work 'bundle'
$release = Join-Path $bundle 'Launcher'
& "$bundle\Setup-1.2.7.ps1"
# Never trigger the runtime installer during this test.
Move-Item "$release\vc_redist.x64.exe" $work
$meta = Get-Content "$bundle\build.json" -Raw | ConvertFrom-Json
function Invoke-LauncherFixture([string]$action) {
    Write-Host "Launcher test $action"
    $p = Start-Process -FilePath "$release\DyingLightVR_Launcher.exe" -ArgumentList ('--auto "game=' + $game + ';release=' + $release + ';action=' + $action + '"') -Wait -PassThru
    if ($p.ExitCode -ne 0) {
        Get-ChildItem -Path $work,"$env:LOCALAPPDATA\DyingLightVR","$env:APPDATA\DyingLightVR" -Filter '*.log' -Recurse -ErrorAction SilentlyContinue | ForEach-Object { Get-Content $_.FullName -Tail 8 }
        throw "Launcher failed $action with exit code $($p.ExitCode)"
    }
}
function Confirm-Data3 {
    if ((Get-FileHash "$game\DW\Data3.pak" -Algorithm MD5).Hash -ne '082ae5090b13de122fafa2e5905dfad7') { throw 'Wrong co-op data' }
}
Invoke-LauncherFixture 'install'
Confirm-Data3
& "$bundle\PhysicalTurning.ps1" -GameDir $game
Confirm-Data3
$schema = (Get-FileHash "$game\dlvr\launcher_schema.json").Hash
$flatFiles = Get-ChildItem "$game\dlvr\flat_coop" -Recurse -File | Get-FileHash
if (!$flatFiles) { throw 'No flat co-op payload installed' }
Invoke-LauncherFixture 'flat'
Confirm-Data3
if (Test-Path "$game\LibOVRRT64_1.dll") { throw 'VR DLL active in flat mode' }
if ((Get-FileHash "$game\dlvr\flat_off\LibOVRRT64_1.dll").Hash -ne $meta.layer) { throw 'Build 02 did not park' }
Invoke-LauncherFixture 'vr'
Confirm-Data3
if ((Get-FileHash "$game\LibOVRRT64_1.dll").Hash -ne $meta.layer) { throw 'Build 02 did not return' }
if ((Get-FileHash "$game\dlvr\launcher_schema.json").Hash -ne $schema) { throw 'Schema changed' }
foreach ($entry in $flatFiles) {
    if ((Get-FileHash -LiteralPath $entry.Path).Hash -ne $entry.Hash) { throw 'Flat files changed' }
}
& "$bundle\PhysicalTurning.ps1" -GameDir $game -Restore
if ((Get-FileHash "$game\LibOVRRT64_1.dll" -Algorithm MD5).Hash -ne $meta.stock) { throw 'Stock DLL did not return' }
Write-Host 'Official 1.2.7 launcher install, Build 02, flat co-op, VR, Data3, flat files and restore passed.'
