# Builds the Release DLL, runs the tests and makes the download zip: out\TauPatch-<version>.zip
#   dinput8.dll        the patch
#   README.md          what it does, install, uninstall
#   LICENSE.txt        GPL-2.0
#   licenses\          licenses of the libraries built into the DLL
# Stops at the first failure: no zip is made from a build that did not pass its tests.
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$build = Join-Path $root 'build'

$versionH = Get-Content (Join-Path $root 'src\version.h') -Raw
if ($versionH -notmatch 'TAUPATCH_VERSION_STRING "([0-9.]+)"') { throw 'Version not found in src\version.h' }
$version = $Matches[1]

if (-not (Test-Path (Join-Path $build 'CMakeCache.txt'))) {
    cmake -S $root -B $build -A Win32
    if ($LASTEXITCODE) { throw 'CMake configure failed' }
}
cmake --build $build --config Release
if ($LASTEXITCODE) { throw 'Release build failed' }
& (Join-Path $build 'Release\taupatch_tests.exe') | Where-Object { $_ -notmatch '^PASS' }
if ($LASTEXITCODE) { throw 'Tests failed' }

$dll = Join-Path $build 'Release\dinput8.dll'
$info = (Get-Item $dll).VersionInfo
if ($info.ProductName -ne 'TauPatch' -or $info.ProductVersion -ne $version) {
    throw "dinput8.dll says '$($info.ProductName) $($info.ProductVersion)', expected 'TauPatch $version'"
}

$name = "TauPatch-$version"
$stage = Join-Path $root "out\$name"
$zip = Join-Path $root "out\$name.zip"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $stage 'licenses') | Out-Null
Copy-Item $dll $stage
Copy-Item (Join-Path $root 'README.md') $stage
Copy-Item (Join-Path $root 'LICENSE') (Join-Path $stage 'LICENSE.txt')
Copy-Item (Join-Path $root 'licenses\*') (Join-Path $stage 'licenses')

if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash
Write-Host "Made $zip"
Write-Host "SHA256 $hash"
