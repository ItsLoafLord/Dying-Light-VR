# Prepare a local stock release for the launcher, outside the game folder.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$release = Join-Path $PSScriptRoot 'Launcher'
$meta = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'build.json') -Raw | ConvertFrom-Json
foreach ($asset in $meta.upstream.PSObject.Properties) {
    $name = $asset.Name
    if ($name -notmatch '^[a-zA-Z0-9_][a-zA-Z0-9_.-]*$') { throw 'Invalid release asset name.' }
    $file = Join-Path $release $name
    if (Test-Path -LiteralPath $file) {
        if ((Get-FileHash -LiteralPath $file).Hash -ne $asset.Value) { throw "Unexpected $name. Use a clean extracted Build 02 folder." }
        continue
    }
    $temp = $file + '.' + [guid]::NewGuid().ToString() + '.part'
    try {
        Write-Host "Getting official 1.2.7 file $name"
        Invoke-WebRequest -UseBasicParsing -Uri ("https://github.com/bymodify-ux/Dying-Light-VR/releases/download/1.2.7/" + $name) -OutFile $temp
        if ((Get-FileHash -LiteralPath $temp).Hash -ne $asset.Value) { throw "1.2.7 verification failed for $name." }
        Move-Item -LiteralPath $temp -Destination $file
    } finally {
        if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp }
    }
}
Write-Host 'Verified Dying Light VR 1.2.7. Use Install for a fresh copy. Close the launcher before applying Build 02.'
