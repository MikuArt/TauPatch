# Copies the built dinput8.dll into the game folder.
# Refuses to overwrite a dinput8.dll that is not TauPatch (rename that one to dinput8_chain.dll).
param(
    [Parameter(Mandatory = $true)][string]$GameDir,
    [ValidateSet('Debug', 'Release')][string]$Config = 'Debug'
)
$ErrorActionPreference = 'Stop'
$src = Join-Path $PSScriptRoot "..\build\$Config\dinput8.dll"
if (-not (Test-Path $src)) { throw "Build output not found: $src" }
if (-not (Test-Path (Join-Path $GameDir 'deadspace3.exe'))) { throw "deadspace3.exe not found in $GameDir" }
$dst = Join-Path $GameDir 'dinput8.dll'
if (Test-Path $dst) {
    $product = (Get-Item $dst).VersionInfo.ProductName
    if ($product -ne 'TauPatch') {
        throw "$dst exists and is not TauPatch ('$product'). Rename it to dinput8_chain.dll, then run again."
    }
}
Copy-Item $src $dst -Force
Write-Host "Deployed $Config dinput8.dll to $GameDir"
